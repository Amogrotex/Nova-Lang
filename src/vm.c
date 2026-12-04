/* vm.c - The Nova bytecode virtual machine. */
#include "vm.h"
#include "builtin.h"
#include "compiler.h"
#include "diag.h"
#include <setjmp.h>
#include <math.h>

/* A little setjmp buffer for "throwing" runtime errors back to run(). */
static jmp_buf error_jmp;

void vm_init(NovaVM *vm) {
    vm->sp = vm->stack;
    vm->frame_count = 0;
    vm->global_count = 0;
    vm->objs = NULL;
    vm->import_dir[0] = '\0';
    vm->exit_code = 0;
    vm->trace = false;
    vm->handler_count = 0;
    vm->cur_source = NULL;
    vm->cur_file = NULL;
    memset(vm->global_names, 0, sizeof(vm->global_names));
    memset(vm->char_cache, 0, sizeof(vm->char_cache));
    /* Garbage collector. The threshold is only a starting point; after the
     * first collection it scales with the live set. */
    vm->gc_roots = NULL;
    vm->gc_root_count = 0;
    vm->gc_root_cap = 0;
    vm->gc_mark_stack = NULL;
    vm->gc_mark_count = 0;
    vm->gc_mark_cap = 0;
    vm->gc_alloc_mark = nova_alloc_total();
    vm->gc_threshold = 256 * 1024;
    vm->gc_live_bytes = 0;
    vm->gc_freed_bytes = 0;
    vm->gc_collections = 0;
    vm->gc_enabled = 1;
    vm->gc_stress = 0;
    vm->global_index = nova_new_dict();
    vm_track(vm, (Obj *)vm->global_index);
    vm->imported = nova_new_dict();
    vm_track(vm, (Obj *)vm->imported);
    nova_register_builtins(vm);
}

void vm_free(NovaVM *vm) {
    gc_free_all(vm);
}

void vm_push(NovaVM *vm, NovaVal v) {
    if (vm->sp - vm->stack >= STACK_MAX) {
        vm_runtime_error(vm, "stack overflow");
        return;
    }
    *vm->sp++ = v;
}

NovaVal vm_pop(NovaVM *vm) {
    if (vm->sp == vm->stack) return nova_nil();
    return *--vm->sp;
}

NovaVal vm_peek(NovaVM *vm, int dist) {
    return vm->sp[-1 - dist];
}

/* ---- Globals ---- */

int vm_find_global(NovaVM *vm, ObjString *name) {
    /* A name can outlive a run or be used with another VM. Validate the
     * cached slot against this VM rather than caching a VM pointer. Globals
     * never change slots, but a different VM may assign a different slot. */
    int cached = name->global_slot;
    if (cached >= 0 && cached < vm->global_count) {
        ObjString *actual = vm->global_names[cached];
        if (actual == name ||
            (actual->hash == name->hash && actual->length == name->length &&
             memcmp(actual->chars, name->chars, name->length) == 0)) {
            return cached;
        }
    }
    NovaVal slot;
    if (dict_get(vm->global_index, name, &slot)) {
        name->global_slot = (int)AS_NUM(slot);
        return name->global_slot;
    }
    /* Never cache misses: a later declaration can introduce the name. */
    name->global_slot = -1;
    return -1;
}

int vm_add_global(NovaVM *vm, ObjString *name, NovaVal val) {
    int existing = vm_find_global(vm, name);
    if (existing >= 0) { vm_set_global(vm, existing, val); return existing; }
    if (vm->global_count >= GLOBALS_MAX) {
        vm_runtime_error(vm, "too many globals"); return -1;
    }
    int i = vm->global_count++;
    vm->global_names[i] = name;
    vm->global_vals[i] = val;
    dict_set(vm->global_index, name, nova_num((double)i));
    /* Caller must have already tracked 'name' via vm_make_string. */
    return i;
}

void vm_set_global(NovaVM *vm, int idx, NovaVal val) {
    vm->global_vals[idx] = val;
}
NovaVal vm_get_global(NovaVM *vm, int idx) {
    return vm->global_vals[idx];
}

/* ---- Object tracking ---- */

void vm_track(NovaVM *vm, Obj *o) {
    /* O(1): every object is linked exactly once, right after allocation.
     * (This used to walk the whole list to detect a double link, which made
     * every allocation O(n) and the VM quadratic.) */
    o->next = vm->objs;
    o->marked = 0;
    vm->objs = o;
}

ObjString *vm_make_string(NovaVM *vm, const char *s, size_t len) {
    ObjString *os = nova_take_string(s, len);
    vm_track(vm, (Obj *)os);
    return os;
}

ObjString *vm_char_string(NovaVM *vm, unsigned char c) {
    ObjString *os = vm->char_cache[c];
    if (os == NULL) {
        char ch = (char)c;
        os = vm_make_string(vm, &ch, 1);
        vm->char_cache[c] = os;
    }
    return os;
}
ObjArray *vm_make_array(NovaVM *vm) {
    ObjArray *a = nova_new_array();
    vm_track(vm, (Obj *)a);
    return a;
}
ObjDict *vm_make_dict(NovaVM *vm) {
    ObjDict *d = nova_new_dict();
    vm_track(vm, (Obj *)d);
    return d;
}
ObjArray *vm_dict_keys(NovaVM *vm, ObjDict *d) {
    ObjArray *a = vm_make_array(vm);
    for (size_t i = 0; i < d->capacity; i++) {
        DictEntry *e = &d->entries[i];
        if (e->key && e->key != DICT_TOMBSTONE)
            val_array_push(&a->items, nova_obj_val((Obj *)e->key));
    }
    return a;
}
ObjFunction *vm_make_function(NovaVM *vm, const char *name, int arity) {
    ObjFunction *f = nova_new_function(name, arity);
    vm_track(vm, (Obj *)f);
    return f;
}
ObjNative *vm_make_native(NovaVM *vm, const char *name, NativeFn fn, int arity) {
    ObjNative *n = nova_new_native(name, fn, arity);
    vm_track(vm, (Obj *)n);
    return n;
}

/* ---- Runtime error ---- */

void vm_runtime_error(NovaVM *vm, const char *fmt, ...) {
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);

    /* Build error string for both caught and uncaught paths. */
    ObjString *err = vm_make_string(vm, msg, strlen(msg));
    NovaVal err_val = nova_obj_val((Obj*)err);

    /* If there's a try/catch handler, unwind to it. We use longjmp to escape
     * from whatever call/native/operator is currently executing, then the
     * run loop will detect the caught flag and jump to the handler. */
    if (vm->handler_count > 0) {
        ExceptionHandler h = vm->handlers[--vm->handler_count];
        /* Store the error and handler on the VM so run() can find it after longjmp. */
        vm->sp = h.sp;
        vm_push(vm, err_val);
        vm->frame_count = h.frame_idx + 1;
        vm->frames[h.frame_idx].ip = h.ip;
        vm->exit_code = 0;
        longjmp(error_jmp, 2); /* 2 = caught */
    }

    if (vm->frame_count == 0) {
        fprintf(stderr, "%sRuntime Error:%s %s\n", C_RED, C_RESET, msg);
        vm->exit_code = 70;
        longjmp(error_jmp, 1);
    }

    CallFrame *top = &vm->frames[vm->frame_count - 1];
    int fline = top->fn->chunk->lines[top->ip - top->fn->chunk->code - 1];

    diag_show_source(vm->cur_file, fline, 0, vm->cur_source,
                     -1, 0, "Runtime Error", C_RED, msg);

    /* Stack trace. */
    for (int i = vm->frame_count - 1; i >= 1; i--) {
        CallFrame *f = &vm->frames[i];
        size_t off2 = f->ip - f->fn->chunk->code - 1;
        int fl2 = f->fn->chunk->lines[off2];
        fprintf(stderr, "  %sin%s %s%s()%s at line %s%d%s\n",
                C_DIM, C_RESET, C_CYAN,
                f->fn->name ? f->fn->name : "?", C_RESET,
                C_BLUE, fl2, C_RESET);
    }
    vm->exit_code = 70;
    longjmp(error_jmp, 1);
}

/* Built-in 'error(msg)' — throw a user-initiated error catchable by try/catch. */
NovaVal bi_error(NovaVM *vm, int argc, NovaVal *args) {
    char buf[256];
    const char *s = IS_STRING(args[0]) ? AS_CSTRING(args[0])
                                       : nova_val_to_cstr(args[0], buf, sizeof buf);
    vm_runtime_error(vm, "%s", s);
    return nova_nil(); /* unreachable */
}

/* ---- Calls ---- */

static bool call_value(NovaVM *vm, NovaVal callee, int argc) {
    if (IS_OBJ(callee)) {
        switch (OBJ_TYPE(callee)) {
            case NOVA_OBJ_FUNCTION: {
                ObjFunction *f = AS_FN(callee);
                if (argc != f->arity) {
                    vm_runtime_error(vm, "expected %d args, got %d",
                                     f->arity, argc);
                    return false;
                }
                if (vm->frame_count >= FRAMES_MAX) {
                    vm_runtime_error(vm, "call stack overflow"); return false;
                }
                CallFrame *frame = &vm->frames[vm->frame_count++];
                frame->fn = f;
                frame->ip = f->chunk->code;
                frame->slots = vm->sp - argc - 1;
                return true;
            }
            case NOVA_OBJ_NATIVE: {
                ObjNative *n = AS_NATIVE(callee);
                if (n->arity != -1 && argc != n->arity) {
                    vm_runtime_error(vm, "native %s expects %d args, got %d",
                                     n->name, n->arity, argc);
                    return false;
                }
                NovaVal result = n->fn(vm, argc, vm->sp - argc);
                vm->sp -= argc + 1;
                vm_push(vm, result);
                return true;
            }
            default: break;
        }
    }
    vm_runtime_error(vm, "can only call functions");
    return false;
}

/* ---- Binary ops (values) ---- */

#define READ_U8()  (*frame->ip++)
#define READ_U16() (frame->ip += 2, (uint16_t)(frame->ip[-2] | (frame->ip[-1] << 8)))
#define READ_CONST() (frame->fn->chunk->constants.data[READ_U16()])

static bool is_num(NovaVal v) { return IS_NUM(v); }
static bool is_str(NovaVal v) { return IS_STRING(v); }

static NovaVal concat_strings(NovaVM *vm, NovaVal a, NovaVal b) {
    char bufa[64], bufb[64];
    const char *sa2, *sb2;
    size_t la, lb;
    /* Strings carry their own length, so embedded NUL bytes survive. */
    if (is_str(a)) { sa2 = AS_CSTRING(a); la = AS_STRING(a)->length; }
    else { sa2 = nova_val_to_cstr(a, bufa, sizeof bufa); la = strlen(sa2); }
    if (is_str(b)) { sb2 = AS_CSTRING(b); lb = AS_STRING(b)->length; }
    else { sb2 = nova_val_to_cstr(b, bufb, sizeof bufb); lb = strlen(sb2); }
    char *out = (char *)nova_alloc(la + lb + 1);
    memcpy(out, sa2, la); memcpy(out + la, sb2, lb); out[la+lb] = '\0';
    ObjString *s = vm_make_string(vm, out, la + lb);
    free(out);
    return nova_obj_val((Obj *)s);
}

/* ---- Import ---- */

static char *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = (char *)nova_alloc(len + 1);
    size_t n = fread(buf, 1, len, f);
    buf[n] = '\0';
    fclose(f);
    if (out_len) *out_len = n;
    return buf;
}

/* Compile a module source and return the function; returns NULL and longjmps
 * on compile error. Used by OP_IMPORT. */
ObjFunction *vm_import_compile(NovaVM *vm, ObjString *module) {
    char path[1024];
    char *src = NULL;
    if (vm->import_dir[0]) {
        snprintf(path, sizeof path, "%s/%s.nv", vm->import_dir, module->chars);
        src = read_file(path, NULL);
    }
    if (!src) {
        snprintf(path, sizeof path, "%s.nv", module->chars);
        src = read_file(path, NULL);
    }
    if (!src) {
        snprintf(path, sizeof path, "./nova_pkg/%s/%s.nv", module->chars, module->chars);
        src = read_file(path, NULL);
    }
    if (!src) {
        vm_runtime_error(vm, "could not import module '%s'", module->chars);
        return NULL;
    }
    ObjFunction *fn = nova_compile(vm, path, src);
    free(src);
    if (!fn) longjmp(error_jmp, 1);
    /* The function stays rooted until the caller puts it on the VM stack
     * (see OP_IMPORT). */
    return fn;
}

/* ---- Main run loop ---- */

static InterpretResult run(NovaVM *vm) {
    CallFrame *frame = &vm->frames[vm->frame_count - 1];
    int jmp_rv;
    if ((jmp_rv = setjmp(error_jmp)) != 0) {
        if (jmp_rv == 2) {
            /* Caught error: vm->sp has the error on top, frame->ip already
             * points to the catch block. Just refresh frame and continue. */
            frame = &vm->frames[vm->frame_count - 1];
        } else {
            /* Uncaught error: abort. */
            vm->frame_count = 0;
            vm->sp = vm->stack;
            return INTERP_RUNTIME_ERROR;
        }
    }

#define BINARY_NUM(op) do { \
    NovaVal b = vm_pop(vm); NovaVal a = vm_pop(vm); \
    if (!is_num(a) || !is_num(b)) { vm_runtime_error(vm, "operands must be numbers"); } \
    vm_push(vm, nova_num(AS_NUM(a) op AS_NUM(b))); \
} while(0)

#define BINARY_CMP(op) do { \
    NovaVal b = vm_pop(vm); NovaVal a = vm_pop(vm); \
    if (is_num(a) && is_num(b)) vm_push(vm, nova_bool(AS_NUM(a) op AS_NUM(b))); \
    else if (is_str(a) && is_str(b)) vm_push(vm, nova_bool(strcmp(AS_CSTRING(a), AS_CSTRING(b)) op 0)); \
    else { vm_runtime_error(vm, "cannot compare these values"); } \
} while(0)

    for (;;) {
        /* Safe point for the garbage collector: at the top of the dispatch
         * loop every live object is reachable from the VM's roots (the
         * stack, the globals, the frames), so nothing can be freed that the
         * program can still see. */
        gc_maybe_collect(vm);

        if (vm->trace) chunk_disassemble_instr(frame->fn->chunk,
            (int)(frame->ip - frame->fn->chunk->code));

        uint8_t instr = READ_U8();
        switch (instr) {
            case OP_NIL:    vm_push(vm, nova_nil()); break;
            case OP_TRUE:   vm_push(vm, nova_bool(true)); break;
            case OP_FALSE:  vm_push(vm, nova_bool(false)); break;
            case OP_CONSTANT: {
                NovaVal v = READ_CONST();
                vm_push(vm, v);
                break;
            }
            case OP_POP: vm_pop(vm); break;
            case OP_DUP: vm_push(vm, vm_peek(vm, 0)); break;
            case OP_GET_LOCAL: {
                uint8_t slot = READ_U8();
                vm_push(vm, frame->slots[slot]);
                break;
            }
            case OP_SET_LOCAL: {
                uint8_t slot = READ_U8();
                frame->slots[slot] = vm_peek(vm, 0);
                break;
            }
            case OP_DEF_GLOBAL: {
                uint16_t idx = READ_U16();
                ObjString *name = AS_STRING(frame->fn->chunk->constants.data[idx]);
                NovaVal val = vm_peek(vm, 0);
                /* The name constant was tracked when the compiler created it. */
                vm_add_global(vm, name, val);
                vm_pop(vm);
                break;
            }
            case OP_GET_GLOBAL: {
                uint16_t idx = READ_U16();
                ObjString *name = AS_STRING(frame->fn->chunk->constants.data[idx]);
                int gi = vm_find_global(vm, name);
                if (gi < 0) {
                    vm_runtime_error(vm, "undefined variable '%s'", name->chars);
                }
                vm_push(vm, vm_get_global(vm, gi));
                break;
            }
            case OP_SET_GLOBAL: {
                uint16_t idx = READ_U16();
                ObjString *name = AS_STRING(frame->fn->chunk->constants.data[idx]);
                int gi = vm_find_global(vm, name);
                if (gi < 0) {
                    vm_runtime_error(vm, "undefined variable '%s'", name->chars);
                }
                vm_set_global(vm, gi, vm_peek(vm, 0));
                break;
            }
            case OP_ADD: {
                NovaVal b = vm_peek(vm, 0), a = vm_peek(vm, 1);
                if (is_num(a) && is_num(b)) {
                    vm_pop(vm); vm_pop(vm);
                    vm_push(vm, nova_num(AS_NUM(a) + AS_NUM(b)));
                } else if (IS_ARRAY(a) && IS_ARRAY(b)) {
                    /* Array concatenation */
                    ObjArray *aa = AS_ARRAY(a);
                    ObjArray *ab = AS_ARRAY(b);
                    ObjArray *out = vm_make_array(vm);
                    for (size_t i = 0; i < aa->items.count; i++) {
                        val_array_push(&out->items, aa->items.data[i]);
                    }
                    for (size_t i = 0; i < ab->items.count; i++) {
                        val_array_push(&out->items, ab->items.data[i]);
                    }
                    vm_pop(vm); vm_pop(vm);
                    vm_push(vm, nova_obj_val((Obj *)out));
                } else {
                    NovaVal r = concat_strings(vm, a, b);
                    vm_pop(vm); vm_pop(vm);
                    vm_push(vm, r);
                }
                break;
            }
            case OP_SUB: BINARY_NUM(-); break;
            case OP_MUL: {
                NovaVal b = vm_pop(vm), a = vm_pop(vm);
                if (is_num(a) && is_num(b)) vm_push(vm, nova_num(AS_NUM(a)*AS_NUM(b)));
                else if (is_num(a) && is_str(b)) {
                    /* number * string -> repeat */
                    long n = (long)AS_NUM(a);
                    const char *s = AS_CSTRING(b);
                    size_t sl = strlen(s);
                    char *out = (char*)nova_alloc(n*(long)sl+1);
                    for (long i=0;i<n;i++) memcpy(out+i*(long)sl, s, sl);
                    out[n*(long)sl]='\0';
                    ObjString *r = vm_make_string(vm, out, n*(long)sl);
                    free(out);
                    vm_push(vm, nova_obj_val((Obj*)r));
                } else vm_runtime_error(vm, "operands to * must be numbers or num*string");
                break;
            }
            case OP_DIV: BINARY_NUM(/); break;
            case OP_MOD: { NovaVal b=vm_pop(vm); NovaVal a=vm_pop(vm);
                if (!is_num(a)||!is_num(b)) vm_runtime_error(vm,"operands must be numbers");
                vm_push(vm, nova_num(fmod(AS_NUM(a),AS_NUM(b)))); break; }
            case OP_NEGATE: {
                if (!is_num(vm_peek(vm,0))) vm_runtime_error(vm, "operand to unary - must be a number");
                NovaVal v = vm_pop(vm);
                vm_push(vm, nova_num(-AS_NUM(v)));
                break;
            }
            case OP_NOT: {
                NovaVal v = vm_pop(vm);
                vm_push(vm, nova_bool(!nova_is_truthy(v)));
                break;
            }
            case OP_EQ: { NovaVal b=vm_pop(vm),a=vm_pop(vm); vm_push(vm,nova_bool(nova_val_equal(a,b))); break; }
            case OP_NEQ:{ NovaVal b=vm_pop(vm),a=vm_pop(vm); vm_push(vm,nova_bool(!nova_val_equal(a,b))); break; }
            case OP_LT: BINARY_CMP(<); break;
            case OP_GT: BINARY_CMP(>); break;
            case OP_LTE: BINARY_CMP(<=); break;
            case OP_GTE: BINARY_CMP(>=); break;
            case OP_JUMP: { uint16_t off=READ_U16(); frame->ip += off; break; }
            case OP_JUMP_IF_FALSE: {
                uint16_t off = READ_U16();
                if (!nova_is_truthy(vm_peek(vm,0))) frame->ip += off;
                break;
            }
            case OP_JUMP_IF_TRUE: {
                uint16_t off = READ_U16();
                if (nova_is_truthy(vm_peek(vm,0))) frame->ip += off;
                break;
            }
            case OP_LOOP: { uint16_t off=READ_U16(); frame->ip -= off; break; }
            case OP_CALL: {
                uint8_t argc = READ_U8();
                NovaVal callee = vm_peek(vm, argc);
                if (!call_value(vm, callee, argc)) return INTERP_RUNTIME_ERROR;
                frame = &vm->frames[vm->frame_count - 1];
                break;
            }
            case OP_RETURN_0:
            case OP_RETURN_1: {
                NovaVal ret = (instr == OP_RETURN_1) ? vm_pop(vm) : nova_nil();
                if (vm->frame_count == 1) {
                    /* Top-level script: pop script function itself, stop. */
                    vm->sp = frame->slots; /* reset to script frame base */
                    return INTERP_OK;
                }
                /* Drop the exception handlers that belong to the frame we are
                 * leaving, so a later error cannot be caught by a try block
                 * that has already returned. */
                while (vm->handler_count > 0 &&
                       vm->handlers[vm->handler_count - 1].frame_idx >= vm->frame_count - 1) {
                    vm->handler_count--;
                }
                /* Returning from a call: pop this frame, then set sp to
                 * where the callee was (this frame's slots[0]), push ret.
                 * That replaces callee+args with ret on the caller's stack. */
                NovaVal *callee_slot = frame->slots;
                vm->frame_count--;
                /* The frame we leave must not keep a pointer to a function
                 * the collector may free later. */
                vm->frames[vm->frame_count].fn = NULL;
                frame = &vm->frames[vm->frame_count - 1];
                vm->sp = callee_slot;
                vm_push(vm, ret);
                break;
            }
            case OP_ARRAY_NEW: {
                uint8_t count = READ_U8();
                ObjArray *a = vm_make_array(vm);
                NovaVal *base = vm->sp - count;
                for (int i = 0; i < count; i++) {
                    val_array_push(&a->items, base[i]);
                }
                vm->sp -= count;
                vm_push(vm, nova_obj_val((Obj *)a));
                break;
            }
            case OP_ARRAY_GET: {
                NovaVal idx = vm_pop(vm);
                NovaVal arr = vm_pop(vm);
                if (IS_ARRAY(arr) && IS_NUM(idx)) {
                    vm_push(vm, array_get(AS_ARRAY(arr), AS_NUM(idx)));
                } else if (IS_STRING(arr) && IS_NUM(idx)) {
                    long i = (long)AS_NUM(idx);
                    ObjString *s = AS_STRING(arr);
                    if (i < 0 || (size_t)i >= s->length) vm_push(vm, nova_nil());
                    else {
                        ObjString *cs = vm_char_string(vm, (unsigned char)s->chars[i]);
                        vm_push(vm, nova_obj_val((Obj *)cs));
                    }
                } else if (IS_DICT(arr) && IS_STRING(idx)) {
                    NovaVal out;
                    if (dict_get(AS_DICT(arr), AS_STRING(idx), &out)) {
                        vm_push(vm, out);
                    } else {
                        vm_push(vm, nova_nil());
                    }
                } else vm_runtime_error(vm, "index type mismatch (use int for arrays/strings, string key for dicts)");
                break;
            }
            case OP_ARRAY_SET: {
                NovaVal val = vm_pop(vm);
                NovaVal idx = vm_pop(vm);
                NovaVal arr = vm_pop(vm);
                if (IS_ARRAY(arr) && IS_NUM(idx)) {
                    array_set(AS_ARRAY(arr), AS_NUM(idx), val);
                    vm_push(vm, val);
                } else if (IS_DICT(arr) && IS_STRING(idx)) {
                    dict_set(AS_DICT(arr), AS_STRING(idx), val);
                    vm_push(vm, val);
                } else vm_runtime_error(vm, "invalid index assignment target");
                break;
            }
            case OP_ARRAY_PUSH: {
                NovaVal val = vm_pop(vm);
                NovaVal arr = vm_pop(vm);
                if (!IS_ARRAY(arr)) vm_runtime_error(vm, "push() on non-array");
                array_push_val(AS_ARRAY(arr), val);
                vm_push(vm, arr);
                break;
            }
            case OP_LEN: {
                NovaVal v = vm_pop(vm);
                if (IS_STRING(v)) vm_push(vm, nova_num((double)AS_STRING(v)->length));
                else if (IS_ARRAY(v)) vm_push(vm, nova_num((double)AS_ARRAY(v)->items.count));
                else if (IS_DICT(v))  vm_push(vm, nova_num((double)AS_DICT(v)->count));
                else vm_runtime_error(vm, "len() needs a string, array, or dict");
                break;
            }
            case OP_DICT_NEW: {
                ObjDict *d = vm_make_dict(vm);
                vm_push(vm, nova_obj_val((Obj *)d));
                break;
            }
            case OP_DICT_SET: {
                NovaVal val = vm_pop(vm);
                NovaVal key = vm_pop(vm);
                NovaVal dval = vm_pop(vm);
                if (!IS_DICT(dval)) vm_runtime_error(vm, "dict set on non-dict");
                if (!IS_STRING(key)) vm_runtime_error(vm, "dict keys must be strings");
                dict_set(AS_DICT(dval), AS_STRING(key), val);
                vm_push(vm, dval);
                break;
            }
            case OP_DICT_GET: {
                NovaVal key = vm_pop(vm);
                NovaVal dval = vm_pop(vm);
                if (!IS_DICT(dval)) vm_runtime_error(vm, "dict get on non-dict");
                if (!IS_STRING(key)) vm_runtime_error(vm, "dict keys must be strings");
                NovaVal out;
                if (dict_get(AS_DICT(dval), AS_STRING(key), &out)) {
                    vm_push(vm, out);
                } else {
                    vm_push(vm, nova_nil());
                }
                break;
            }
            case OP_DICT_HAS: {
                NovaVal key = vm_pop(vm);
                NovaVal dval = vm_pop(vm);
                if (!IS_DICT(dval)) vm_runtime_error(vm, "dict has on non-dict");
                if (!IS_STRING(key)) vm_runtime_error(vm, "dict keys must be strings");
                NovaVal out;
                vm_push(vm, nova_bool(dict_get(AS_DICT(dval), AS_STRING(key), &out)));
                break;
            }
            case OP_PUSH_HANDLER: {
                uint16_t off = READ_U16();
                if (vm->handler_count >= HANDLER_MAX)
                    vm_runtime_error(vm, "too many nested try blocks");
                ExceptionHandler *h = &vm->handlers[vm->handler_count++];
                h->frame_idx = vm->frame_count - 1;
                h->sp = vm->sp;
                h->ip = frame->ip + off;  /* absolute IP of catch block */
                break;
            }
            case OP_POP_HANDLER: {
                if (vm->handler_count > 0) vm->handler_count--;
                break;
            }
            case OP_IMPORT: {
                uint16_t idx = READ_U16();
                ObjString *mod = AS_STRING(frame->fn->chunk->constants.data[idx]);
                NovaVal seen;
                if (dict_get(vm->imported, mod, &seen)) {
                    /* Already loaded in this run: a module is executed once. */
                    vm_push(vm, nova_nil());
                    break;
                }
                /* Mark before running so an import cycle terminates. */
                dict_set(vm->imported, mod, nova_bool(true));
                ObjFunction *modfn = vm_import_compile(vm, mod);
                if (!modfn) return INTERP_RUNTIME_ERROR;
                /* Push module function as the callee (0 args). */
                vm_push(vm, nova_obj_val((Obj *)modfn));
                /* Set up a new call frame, exactly like call_value does.
                 * The function is on the stack now, so it is rooted. */
                if (vm->frame_count >= FRAMES_MAX) {
                    vm_runtime_error(vm, "call stack overflow");
                    return INTERP_RUNTIME_ERROR;
                }
                CallFrame *new_frame = &vm->frames[vm->frame_count];
                new_frame->fn = modfn;
                new_frame->ip = modfn->chunk->code;
                new_frame->slots = vm->sp - 1; /* callee is at sp-1, 0 args */
                vm->frame_count++;
                /* nova_compile left the module function rooted; it is on the
                 * stack and in the frame now, so the root can go. */
                gc_root_pop(vm);
                /* Refresh local frame pointer so the loop dispatches in the
                 * module frame on the next iteration. */
                frame = &vm->frames[vm->frame_count - 1];
                break;
            }
            case OP_SLICE: {
                NovaVal end = vm_pop(vm);
                NovaVal start = vm_pop(vm);
                NovaVal obj = vm_pop(vm);
                if (!IS_STRING(obj) && !IS_ARRAY(obj))
                    vm_runtime_error(vm, "slice needs a string or array");
                if ((!IS_NIL(start) && !IS_NUM(start)) ||
                    (!IS_NIL(end) && !IS_NUM(end)))
                    vm_runtime_error(vm, "slice indices must be numbers");
                long len = IS_STRING(obj) ? (long)AS_STRING(obj)->length
                                          : (long)AS_ARRAY(obj)->items.count;
                long a = IS_NIL(start) ? 0 : (long)AS_NUM(start);
                long b = IS_NIL(end) ? len : (long)AS_NUM(end);
                if (a < 0) a += len;       /* negative indices count from the end */
                if (b < 0) b += len;
                if (a < 0) a = 0;
                if (b < 0) b = 0;
                if (a > len) a = len;
                if (b > len) b = len;
                if (a > b) a = b;
                if (IS_STRING(obj)) {
                    ObjString *s = AS_STRING(obj);
                    ObjString *r;
                    if (b - a == 1) r = vm_char_string(vm, (unsigned char)s->chars[a]);
                    else r = vm_make_string(vm, s->chars + a, (size_t)(b - a));
                    vm_push(vm, nova_obj_val((Obj *)r));
                } else {
                    ObjArray *src = AS_ARRAY(obj);
                    ObjArray *out = vm_make_array(vm);
                    for (long i = a; i < b; i++) {
                        val_array_push(&out->items, src->items.data[i]);
                    }
                    vm_push(vm, nova_obj_val((Obj *)out));
                }
                break;
            }
            case OP_HALT: return INTERP_OK;
            default:
                vm_runtime_error(vm, "unknown opcode %d", instr);
                return INTERP_RUNTIME_ERROR;
        }
    }
#undef BINARY_NUM
#undef BINARY_CMP
}

/* ---- Entry points ---- */

InterpretResult nova_interpret_source(NovaVM *vm, const char *file, const char *src) {
    vm->cur_source = src;
    vm->cur_file = (char*)file;
    ObjFunction *fn = nova_compile(vm, file, src);
    if (!fn) return INTERP_COMPILE_ERROR;
    /* nova_compile left the script function rooted until it is reachable
     * from a root set; the VM stack is one. */

    /* Set up first call frame. */
    vm->frame_count = 0;
    CallFrame *frame = &vm->frames[0];
    frame->fn = fn;
    frame->ip = fn->chunk->code;
    frame->slots = vm->sp;
    vm->frame_count = 1;
    /* Push fn as slot 0 */
    vm_push(vm, nova_obj_val((Obj *)fn));
    gc_root_pop(vm);
    InterpretResult r = run(vm);
    return r;
}

/* Compile a file and print the canonical bytecode listing (no execution). */
int nova_dump_file(NovaVM *vm, const char *path) {
    size_t len;
    char *src = read_file(path, &len);
    if (!src) {
        fprintf(stderr, "Error: could not open file '%s'\n", path);
        return 1;
    }
    ObjFunction *fn = nova_compile(vm, path, src);
    free(src);
    if (!fn) return 1;
    chunk_dump_function(fn, 0);
    gc_root_pop(vm);
    return 0;
}

InterpretResult nova_interpret_file(NovaVM *vm, const char *path) {
    /* Set import dir to directory of path. */
    char *slash = strrchr(path, '/');
    if (slash) {
        size_t n = (size_t)(slash - path);
        if (n >= sizeof(vm->import_dir)) n = sizeof(vm->import_dir) - 1;
        memcpy(vm->import_dir, path, n);
        vm->import_dir[n] = '\0';
    } else {
        vm->import_dir[0] = '.'; vm->import_dir[1] = '\0';
    }
    size_t len;
    char *src = read_file(path, &len);
    if (!src) {
        fprintf(stderr, "\033[91mError: could not open file '%s'\033[0m\n", path);
        return INTERP_RUNTIME_ERROR;
    }
    InterpretResult r = nova_interpret_source(vm, path, src);
    free(src);
    return r;
}
