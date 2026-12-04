/* gc.c - Nova's garbage collector: a precise mark-and-sweep collector.
 *
 * Marking starts from the root set described in gc.h and sweeps the VM's
 * object list, freeing everything that was not reached. The collector is
 * exact rather than conservative, so a freed object is really unreachable;
 * the cost is that every value the program can still see has to be held by
 * one of the roots.
 *
 * When to collect is decided by the number of bytes the runtime has handed
 * out since the last collection (see nova_alloc_total in core.c). That
 * counter is exact and cheap, unlike a per-object size field, and it also
 * counts the buffers an array or a dictionary grows into.
 */
#include "gc.h"
#include "vm.h"
#include "chunk.h"
#include "compiler.h"

/* Collect once this much has been allocated while the heap is still small,
 * and scale the budget with the live set afterwards. */
#define GC_MIN_THRESHOLD (256 * 1024)

/* ---- Marking ---- */

/* The mark worklist lives in the VM so it does not have to be allocated on
 * every collection. */
static void mark_push(NovaVM *vm, Obj *o) {
    if (vm->gc_mark_count >= vm->gc_mark_cap) {
        int nc = vm->gc_mark_cap ? vm->gc_mark_cap * 2 : 256;
        Obj **ni = (Obj **)nova_realloc(vm->gc_mark_stack,
                                        (size_t)vm->gc_mark_cap * sizeof(Obj *),
                                        (size_t)nc * sizeof(Obj *));
        vm->gc_mark_stack = ni;
        vm->gc_mark_cap = nc;
    }
    vm->gc_mark_stack[vm->gc_mark_count++] = o;
}

static void mark_value(NovaVM *vm, NovaVal v) {
    if (!IS_OBJ(v)) return;
    Obj *o = AS_OBJ(v);
    if (!o || o->marked) return;
    o->marked = 1;
    mark_push(vm, o);
}

/* Mark an object without draining the worklist. */
static void mark_object(NovaVM *vm, Obj *o) {
    if (!o || o->marked) return;
    o->marked = 1;
    mark_push(vm, o);
}

/* Mark the children of an object that is already marked. */
static void mark_children(NovaVM *vm, Obj *o) {
    switch (o->obj_type) {
        case NOVA_OBJ_ARRAY: {
            ObjArray *a = (ObjArray *)o;
            for (size_t i = 0; i < a->items.count; i++)
                mark_value(vm, a->items.data[i]);
            break;
        }
        case NOVA_OBJ_DICT: {
            ObjDict *d = (ObjDict *)o;
            for (size_t i = 0; i < d->capacity; i++) {
                DictEntry *e = &d->entries[i];
                if (e->key == NULL || e->key == DICT_TOMBSTONE) continue;
                mark_object(vm, (Obj *)e->key);
                mark_value(vm, e->value);
            }
            break;
        }
        case NOVA_OBJ_FUNCTION: {
            ObjFunction *f = (ObjFunction *)o;
            if (f->chunk) {
                for (size_t i = 0; i < f->chunk->constants.count; i++)
                    mark_value(vm, f->chunk->constants.data[i]);
            }
            break;
        }
        default:
            /* Strings and natives have no object children. */
            break;
    }
}

static void drain_mark_stack(NovaVM *vm) {
    while (vm->gc_mark_count > 0) {
        Obj *cur = vm->gc_mark_stack[--vm->gc_mark_count];
        mark_children(vm, cur);
    }
}

void gc_mark_obj(NovaVM *vm, Obj *o) {
    mark_object(vm, o);
    drain_mark_stack(vm);
}

/* ---- Roots ---- */

static void mark_roots(NovaVM *vm) {
    /* The stack. A handler can point above the stack pointer while an
     * error is being unwound, so the highest live slot wins. */
    NovaVal *top = vm->sp;
    for (int i = 0; i < vm->handler_count; i++) {
        if (vm->handlers[i].sp > top) top = vm->handlers[i].sp;
    }
    for (NovaVal *p = vm->stack; p < top; p++) mark_value(vm, *p);

    /* The globals: the names are objects too (they are the dictionary
     * keys of the global index). */
    for (int i = 0; i < vm->global_count; i++) {
        mark_object(vm, (Obj *)vm->global_names[i]);
        mark_value(vm, vm->global_vals[i]);
    }

    /* The shared one-character strings. */
    for (int i = 0; i < 256; i++) mark_object(vm, (Obj *)vm->char_cache[i]);

    /* The VM's own dictionaries. */
    mark_object(vm, (Obj *)vm->global_index);
    mark_object(vm, (Obj *)vm->imported);

    /* The call frames: a frame keeps its function alive, and through the
     * function its constant pool. */
    for (int i = 0; i < vm->frame_count; i++)
        mark_object(vm, (Obj *)vm->frames[i].fn);

    /* Objects a C local still holds. */
    for (int i = 0; i < vm->gc_root_count; i++)
        mark_object(vm, vm->gc_roots[i]);

    /* The functions the compiler is still building. */
    compiler_gc_mark(vm);
}

/* ---- Sizes and freeing ---- */

static size_t object_size(Obj *o) {
    switch (o->obj_type) {
        case NOVA_OBJ_STRING: {
            ObjString *s = (ObjString *)o;
            return sizeof(ObjString) + s->length + 1;
        }
        case NOVA_OBJ_ARRAY: {
            ObjArray *a = (ObjArray *)o;
            return sizeof(ObjArray) + a->items.capacity * sizeof(NovaVal);
        }
        case NOVA_OBJ_DICT: {
            ObjDict *d = (ObjDict *)o;
            return sizeof(ObjDict) + d->capacity * sizeof(DictEntry);
        }
        case NOVA_OBJ_FUNCTION: {
            ObjFunction *f = (ObjFunction *)o;
            size_t n = sizeof(ObjFunction);
            if (f->name) n += strlen(f->name) + 1;
            if (f->chunk) {
                n += sizeof(Chunk);
                n += f->chunk->capacity;                        /* code */
                n += f->chunk->capacity * sizeof(int);           /* lines */
                n += f->chunk->constants.capacity * sizeof(NovaVal);
            }
            return n;
        }
        case NOVA_OBJ_NATIVE: {
            ObjNative *n = (ObjNative *)o;
            return sizeof(ObjNative) + (n->name ? strlen(n->name) + 1 : 0);
        }
        default: return sizeof(Obj);
    }
}

/* Free an object and everything it owns. The constant pool of a function's
 * chunk is freed too; the objects in it are separate heap objects and are
 * freed on their own turn. */
static void free_object(Obj *o) {
    switch (o->obj_type) {
        case NOVA_OBJ_STRING:
            free(o);
            break;
        case NOVA_OBJ_ARRAY: {
            ObjArray *a = (ObjArray *)o;
            val_array_free(&a->items);
            free(o);
            break;
        }
        case NOVA_OBJ_DICT: {
            ObjDict *d = (ObjDict *)o;
            if (d->entries) free(d->entries);
            free(o);
            break;
        }
        case NOVA_OBJ_FUNCTION: {
            ObjFunction *f = (ObjFunction *)o;
            if (f->chunk) { chunk_free(f->chunk); free(f->chunk); }
            if (f->name) free(f->name);
            free(o);
            break;
        }
        case NOVA_OBJ_NATIVE: {
            ObjNative *n = (ObjNative *)o;
            if (n->name) free(n->name);
            free(o);
            break;
        }
        default:
            free(o);
            break;
    }
}

/* ---- Collection ---- */

size_t gc_collect(NovaVM *vm) {
    if (!vm->gc_enabled) return 0;
    vm->gc_collections++;

    /* Mark. */
    for (Obj *o = vm->objs; o; o = o->next) o->marked = 0;
    mark_roots(vm);
    drain_mark_stack(vm);

    /* Sweep. */
    size_t live = 0, freed = 0;
    Obj *prev = NULL;
    Obj *o = vm->objs;
    while (o) {
        Obj *next = o->next;
        if (o->marked) {
            live += object_size(o);
            prev = o;
        } else {
            freed += object_size(o);
            free_object(o);
            if (prev) prev->next = next;
            else vm->objs = next;
        }
        o = next;
    }

    vm->gc_live_bytes = live;
    vm->gc_freed_bytes += freed;
    vm->gc_alloc_mark = nova_alloc_total();

    /* Collect again after about twice the live size has been allocated, so
     * the amortised cost of a collection stays constant. */
    size_t threshold = live * 2;
    if (threshold < GC_MIN_THRESHOLD) threshold = GC_MIN_THRESHOLD;
    vm->gc_threshold = threshold;
    return freed;
}

void gc_maybe_collect(NovaVM *vm) {
    if (!vm->gc_enabled) return;
    if (vm->gc_stress) { gc_collect(vm); return; }
    if (nova_alloc_total() - vm->gc_alloc_mark >= vm->gc_threshold)
        gc_collect(vm);
}

/* ---- Temporary roots ---- */

void gc_root_push(NovaVM *vm, Obj *o) {
    if (!o) return;
    if (vm->gc_root_count >= vm->gc_root_cap) {
        int nc = vm->gc_root_cap ? vm->gc_root_cap * 2 : 16;
        Obj **nr = (Obj **)nova_realloc(vm->gc_roots,
                                        (size_t)vm->gc_root_cap * sizeof(Obj *),
                                        (size_t)nc * sizeof(Obj *));
        vm->gc_roots = nr;
        vm->gc_root_cap = nc;
    }
    vm->gc_roots[vm->gc_root_count++] = o;
}

void gc_root_pop(NovaVM *vm) {
    if (vm->gc_root_count > 0) vm->gc_root_count--;
}

size_t gc_live_bytes(NovaVM *vm) {
    return vm->gc_live_bytes;
}

/* ---- Shutdown ---- */

void gc_free_all(NovaVM *vm) {
    Obj *o = vm->objs;
    while (o) {
        Obj *next = o->next;
        free_object(o);
        o = next;
    }
    vm->objs = NULL;
    if (vm->gc_roots) {
        free(vm->gc_roots);
        vm->gc_roots = NULL;
        vm->gc_root_count = 0;
        vm->gc_root_cap = 0;
    }
    if (vm->gc_mark_stack) {
        free(vm->gc_mark_stack);
        vm->gc_mark_stack = NULL;
        vm->gc_mark_count = 0;
        vm->gc_mark_cap = 0;
    }
    vm->gc_live_bytes = 0;
}
