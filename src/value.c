/* value.c - Runtime values, allocation, printing */
#include "value.h"
#include <math.h>
#include <stdio.h>

/* ---- Constructors ---- */


/* ---- Allocators ---- */

static uint32_t hash_string(const char *key, size_t len) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint8_t)key[i];
        h *= 16777619u;
    }
    return h;
}

static Obj *obj_alloc(NovaObjType t, size_t sz) {
    Obj *o = (Obj *)nova_alloc(sz);
    o->obj_type = t;
    o->next = NULL;
    return o;
}

ObjString *nova_take_string(const char *chars, size_t length) {
    /* Copy chars (so caller can free theirs). */
    ObjString *s = (ObjString *)obj_alloc(NOVA_OBJ_STRING,
                                          sizeof(ObjString) + length + 1);
    s->length = length;
    s->hash = hash_string(chars, length);
    s->global_slot = -1;
    memcpy(s->chars, chars, length);
    s->chars[length] = '\0';
    return s;
}

ObjString *nova_copy_string(const char *chars, size_t length) {
    return nova_take_string(chars, length);
}

ObjArray *nova_new_array(void) {
    ObjArray *a = (ObjArray *)obj_alloc(NOVA_OBJ_ARRAY, sizeof(ObjArray));
    val_array_init(&a->items);
    return a;
}

ObjFunction *nova_new_function(const char *name, int arity) {
    ObjFunction *f = (ObjFunction *)obj_alloc(NOVA_OBJ_FUNCTION, sizeof(ObjFunction));
    f->arity = arity;
    f->name = name ? nova_strdup(name) : nova_strdup("<script>");
    f->chunk = NULL;  /* set later by compiler */
    return f;
}

ObjNative *nova_new_native(const char *name, NativeFn fn, int arity) {
    ObjNative *n = (ObjNative *)obj_alloc(NOVA_OBJ_NATIVE, sizeof(ObjNative));
    n->fn = fn;
    n->name = nova_strdup(name);
    n->arity = arity;
    return n;
}

/* ---- ValArray (dynamic array of NovaVal) ---- */

void val_array_init(ValArray *a) {
    a->data = NULL; a->count = 0; a->capacity = 0;
}

void val_array_push(ValArray *a, NovaVal v) {
    if (a->count + 1 > a->capacity) {
        size_t nc = a->capacity < 8 ? 8 : a->capacity * 2;
        a->data = (NovaVal *)nova_realloc(a->data,
                                           a->capacity * sizeof(NovaVal),
                                           nc * sizeof(NovaVal));
        a->capacity = nc;
    }
    a->data[a->count++] = v;
}

void val_array_free(ValArray *a) {
    if (a->data) free(a->data);
    a->data = NULL; a->count = 0; a->capacity = 0;
}

/* ---- Array get/set ---- */

NovaVal array_get(ObjArray *a, double idx) {
    long i = (long)idx;
    if (idx != (double)i || i < 0 || (size_t)i >= a->items.count) {
        return nova_nil();
    }
    return a->items.data[i];
}

void array_set(ObjArray *a, double idx, NovaVal v) {
    long i = (long)idx;
    if (idx != (double)i || i < 0) return;
    while ((size_t)i >= a->items.count) {
        val_array_push(&a->items, nova_nil());
    }
    a->items.data[i] = v;
}

void array_push_val(ObjArray *a, NovaVal v) {
    val_array_push(&a->items, v);
}

/* ---------------- Dict (hash map) ---------------- */

ObjDict *nova_new_dict(void) {
    ObjDict *d = (ObjDict *)obj_alloc(NOVA_OBJ_DICT, sizeof(ObjDict));
    d->entries = NULL;
    d->count = 0;
    d->used = 0;
    d->capacity = 0;
    return d;
}

static DictEntry *dict_find_entry(DictEntry *entries, size_t cap, ObjString *key) {
    size_t idx = key->hash & (cap - 1);
    DictEntry *tomb = NULL;
    for (;;) {
        DictEntry *e = &entries[idx];
        if (e->key == NULL) {
            return tomb ? tomb : e;
        }
        if (e->key == DICT_TOMBSTONE) {
            if (!tomb) tomb = e;
        } else if (e->key == key ||
                   (e->key->hash == key->hash &&
                    e->key->length == key->length &&
                    memcmp(e->key->chars, key->chars, key->length) == 0)) {
            return e;
        }
        idx = (idx + 1) & (cap - 1);
    }
}

static void dict_adjust_capacity(ObjDict *d, size_t new_cap) {
    DictEntry *new_entries = (DictEntry *)calloc(new_cap, sizeof(DictEntry));
    if (!new_entries) { fprintf(stderr, "out of memory\n"); exit(1); }
    for (size_t i = 0; i < new_cap; i++) {
        new_entries[i].key = NULL;
        new_entries[i].value = nova_nil();
    }
    d->count = 0;
    for (size_t i = 0; i < d->capacity; i++) {
        DictEntry *src = &d->entries[i];
        if (src->key == NULL || src->key == DICT_TOMBSTONE) continue;
        DictEntry *dst = dict_find_entry(new_entries, new_cap, src->key);
        dst->key = src->key;
        dst->value = src->value;
        d->count++;
    }
    d->used = d->count; /* rehash discards all tombstones */
    if (d->entries) free(d->entries);
    d->entries = new_entries;
    d->capacity = new_cap;
}

bool dict_set(ObjDict *d, ObjString *key, NovaVal val) {
    /* Counting tombstones prevents probe loops from filling every slot. */
    if (d->used + 1 > d->capacity * 0.75) {
        /* Rehash at the same size when tombstones are the reason for the
         * high load; grow only if the live entries need more space. */
        size_t nc = d->capacity < 8 ? 8 :
            (d->count + 1 > d->capacity * 0.75 ? d->capacity * 2 : d->capacity);
        dict_adjust_capacity(d, nc);
    }
    DictEntry *e = dict_find_entry(d->entries, d->capacity, key);
    bool is_new = (e->key == NULL || e->key == DICT_TOMBSTONE);
    if (e->key == NULL) d->used++;
    e->key = key;
    e->value = val;
    if (is_new) d->count++;
    return is_new;
}

bool dict_get(ObjDict *d, ObjString *key, NovaVal *out) {
    if (d->count == 0) return false;
    DictEntry *e = dict_find_entry(d->entries, d->capacity, key);
    if (e->key == NULL || e->key == DICT_TOMBSTONE) return false;
    *out = e->value;
    return true;
}

bool dict_delete(ObjDict *d, ObjString *key) {
    if (d->count == 0) return false;
    DictEntry *e = dict_find_entry(d->entries, d->capacity, key);
    if (e->key == NULL || e->key == DICT_TOMBSTONE) return false;
    e->key = DICT_TOMBSTONE;
    e->value = nova_nil();
    d->count--;
    return true;
}

ObjArray *dict_keys(ObjDict *d) {
    ObjArray *a = nova_new_array();
    for (size_t i = 0; i < d->capacity; i++) {
        DictEntry *e = &d->entries[i];
        if (e->key && e->key != DICT_TOMBSTONE) {
            val_array_push(&a->items, nova_obj_val((Obj *)e->key));
        }
    }
    return a;
}

/* ---- Value helpers ---- */


static void print_array(ObjArray *a) {
    printf("[");
    for (size_t i = 0; i < a->items.count; i++) {
        if (i > 0) printf(", ");
        nova_print_val(a->items.data[i]);
    }
    printf("]");
}

static void print_dict(ObjDict *d) {
    printf("{");
    bool first = true;
    for (size_t i = 0; i < d->capacity; i++) {
        DictEntry *e = &d->entries[i];
        if (!e->key || e->key == DICT_TOMBSTONE) continue;
        if (!first) printf(", ");
        first = false;
        nova_print_val(nova_obj_val((Obj *)e->key));
        printf(": ");
        nova_print_val(e->value);
    }
    printf("}");
}

void nova_print_val(NovaVal v) {
    switch (v.type) {
        case NOVA_VAL_NIL:  printf("nil"); break;
        case NOVA_VAL_BOOL: printf(AS_BOOL(v) ? "true" : "false"); break;
        case NOVA_VAL_NUM: {
            double n = AS_NUM(v);
            if (n == (long long)n) printf("%lld", (long long)n);
            else printf("%.10g", n);
            break;
        }
        case NOVA_VAL_OBJ: {
            Obj *o = AS_OBJ(v);
            switch (o->obj_type) {
                case NOVA_OBJ_STRING:
                    /* fwrite, not %s: the length is authoritative (NUL bytes). */
                    fwrite(AS_CSTRING(v), 1, AS_STRING(v)->length, stdout);
                    break;
                case NOVA_OBJ_ARRAY:  print_array(AS_ARRAY(v)); break;
            case NOVA_OBJ_DICT:   print_dict(AS_DICT(v)); break;
                case NOVA_OBJ_FUNCTION:
                    printf("<fn %s>", AS_FN(v)->name ? AS_FN(v)->name : "?"); break;
                case NOVA_OBJ_NATIVE:
                    printf("<native fn %s>", AS_NATIVE(v)->name); break;
                default: printf("<object>"); break;
            }
            break;
        }
    }
}

const char *nova_val_to_cstr(NovaVal v, char *buf, size_t bufsz) {
    switch (v.type) {
        case NOVA_VAL_NIL:  snprintf(buf, bufsz, "nil"); break;
        case NOVA_VAL_BOOL: snprintf(buf, bufsz, AS_BOOL(v) ? "true" : "false"); break;
        case NOVA_VAL_NUM: {
            double n = AS_NUM(v);
            if (n == (long long)n) snprintf(buf, bufsz, "%lld", (long long)n);
            else snprintf(buf, bufsz, "%.10g", n);
            break;
        }
        case NOVA_VAL_OBJ:
            if (IS_STRING(v)) return AS_CSTRING(v);
            snprintf(buf, bufsz, "<object>"); break;
    }
    return buf;
}

/* ---- Free all heap objects ---- */

void nova_free_objects(Obj *head) {
    Obj *o = head;
    while (o) {
        Obj *next = o->next;
        switch (o->obj_type) {
            case NOVA_OBJ_STRING: free(o); break;
            case NOVA_OBJ_ARRAY:
                val_array_free(&((ObjArray *)o)->items);
                free(o); break;
            case NOVA_OBJ_DICT:
                if (((ObjDict *)o)->entries) free(((ObjDict *)o)->entries);
                free(o); break;
            case NOVA_OBJ_FUNCTION: {
                ObjFunction *f = (ObjFunction *)o;
                /* chunk freed by compiler side */
                if (f->name) free(f->name);
                free(o); break;
            }
            case NOVA_OBJ_NATIVE: {
                ObjNative *n = (ObjNative *)o;
                if (n->name) free(n->name);
                free(o); break;
            }
            default: free(o); break;
        }
        o = next;
    }
}
