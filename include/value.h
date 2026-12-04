/* value.h - Runtime values for Nova (tagged unions) */
#ifndef NOVA_VALUE_H
#define NOVA_VALUE_H

#include "nova.h"

/* Value tags. NOVA_VAL_NIL is our "null". */
typedef enum {
    NOVA_VAL_NIL,
    NOVA_VAL_BOOL,
    NOVA_VAL_NUM,       /* double */
    NOVA_VAL_OBJ        /* heap-allocated (strings, arrays, functions) */
} NovaValType;

/* Object subtypes (only valid when type == NOVA_VAL_OBJ). */
typedef enum {
    NOVA_OBJ_STRING,
    NOVA_OBJ_ARRAY,
    NOVA_OBJ_DICT,
    NOVA_OBJ_FUNCTION,
    NOVA_OBJ_NATIVE,    /* built-in function implemented in C */
    NOVA_OBJ_UPVALUE    /* closure captured var (reserved for later) */
} NovaObjType;

/* Forward declarations */
typedef struct Obj Obj;
typedef struct ObjString ObjString;
typedef struct ObjArray ObjArray;
typedef struct ObjDict ObjDict;
typedef struct ObjFunction ObjFunction;
typedef struct ObjNative ObjNative;

/*
 * NovaVal is a tagged value. We use a tagged union for speed:
 * numbers and booleans fit inline; heap objects use a pointer.
 */
typedef struct {
    NovaValType type;
    union {
        bool boolean;
        double number;
        Obj *obj;
    } as;
} NovaVal;

/* Base heap object header. Every heap object starts with these fields
 * so we can cast between them safely. */
struct Obj {
    NovaObjType obj_type;
    uint8_t marked;  /* GC mark bit: set while the object is reachable */
    Obj *next;       /* linked list for GC / freeing */
};

struct ObjString {
    Obj obj;
    size_t length;
    uint32_t hash;   /* FNV-1a of immutable contents, computed at creation */
    int global_slot; /* last resolved global slot; validate before reuse */
    char chars[];    /* flexible array member */
};

/* A dynamic array of NovaVals, used for both arrays and call arg lists. */
typedef struct {
    NovaVal *data;
    size_t count;
    size_t capacity;
} ValArray;

struct ObjArray {
    Obj obj;
    ValArray items;
};

/* Dictionary / hash map (string keys → NovaVal).
 * Uses open addressing with linear probing. */
typedef struct {
    ObjString *key;   /* NULL = empty slot, tombstone = (ObjString*)-1 */
    NovaVal value;
} DictEntry;

struct ObjDict {
    Obj obj;
    DictEntry *entries;
    size_t count;     /* number of live entries */
    size_t used;      /* live entries plus tombstones */
    size_t capacity;  /* number of slots */
};

/* Sentinel used to mark deleted slots during probing. */
#define DICT_TOMBSTONE ((ObjString*)1)

/* Each function owns a Chunk of bytecode (declared in compiler.h).
 * We forward-declare Chunk here to avoid a circular include. */
struct Chunk;  /* see compiler.h */

struct ObjFunction {
    Obj obj;
    int arity;
    struct Chunk *chunk;
    char *name;
};

/* A built-in function implemented in C. */
typedef NovaVal (*NativeFn)(NovaVM *vm, int arg_count, NovaVal *args);

struct ObjNative {
    Obj obj;
    NativeFn fn;
    char *name;
    int arity;  /* -1 = variadic */
};

/* ---- Value constructors ---- */
static inline NovaVal nova_nil(void) {
    NovaVal v; v.type = NOVA_VAL_NIL; v.as.number = 0; return v;
}
static inline NovaVal nova_bool(bool b) {
    NovaVal v; v.type = NOVA_VAL_BOOL; v.as.boolean = b; return v;
}
static inline NovaVal nova_num(double n) {
    NovaVal v; v.type = NOVA_VAL_NUM; v.as.number = n; return v;
}
static inline NovaVal nova_obj_val(Obj *o) {
    NovaVal v; v.type = NOVA_VAL_OBJ; v.as.obj = o; return v;
}

/* ---- Object allocators ---- */
ObjString *nova_take_string(const char *chars, size_t length);
ObjString *nova_copy_string(const char *chars, size_t length);
ObjArray  *nova_new_array(void);
ObjDict   *nova_new_dict(void);
ObjFunction *nova_new_function(const char *name, int arity);
ObjNative *nova_new_native(const char *name, NativeFn fn, int arity);

/* ---- Array helpers ---- */
void val_array_init(ValArray *a);
void val_array_push(ValArray *a, NovaVal v);
void val_array_free(ValArray *a);
NovaVal array_get(ObjArray *a, double idx);
void    array_set(ObjArray *a, double idx, NovaVal v);
void    array_push_val(ObjArray *a, NovaVal v);

/* ---- Value helpers ---- */
void nova_print_val(NovaVal v);
const char *nova_val_to_cstr(NovaVal v, char *buf, size_t bufsz);

/* ---- Object memory ---- */
/* The garbage collector owns the object list now; see gc.h. */

/* ---- Dictionary helpers ---- */
bool     dict_get(ObjDict *d, ObjString *key, NovaVal *out);
bool     dict_set(ObjDict *d, ObjString *key, NovaVal val);
bool     dict_delete(ObjDict *d, ObjString *key);
ObjArray *dict_keys(ObjDict *d); /* returns array of key strings */

/* Convenience macros */
#define AS_BOOL(v)   ((v).as.boolean)
#define AS_NUM(v)    ((v).as.number)
#define AS_OBJ(v)    ((v).as.obj)
#define IS_NIL(v)    ((v).type == NOVA_VAL_NIL)
#define IS_BOOL(v)   ((v).type == NOVA_VAL_BOOL)
#define IS_NUM(v)    ((v).type == NOVA_VAL_NUM)
#define IS_OBJ(v)    ((v).type == NOVA_VAL_OBJ)
#define OBJ_TYPE(v)  (AS_OBJ(v)->obj_type)
#define IS_STRING(v) (IS_OBJ(v) && OBJ_TYPE(v) == NOVA_OBJ_STRING)
#define IS_ARRAY(v)  (IS_OBJ(v) && OBJ_TYPE(v) == NOVA_OBJ_ARRAY)
#define IS_DICT(v)   (IS_OBJ(v) && OBJ_TYPE(v) == NOVA_OBJ_DICT)
#define IS_FN(v)     (IS_OBJ(v) && OBJ_TYPE(v) == NOVA_OBJ_FUNCTION)
#define IS_NATIVE(v) (IS_OBJ(v) && OBJ_TYPE(v) == NOVA_OBJ_NATIVE)
#define AS_STRING(v) ((ObjString *)AS_OBJ(v))
#define AS_CSTRING(v)(((ObjString *)AS_OBJ(v))->chars)
#define AS_ARRAY(v)  ((ObjArray *)AS_OBJ(v))
#define AS_DICT(v)   ((ObjDict *)AS_OBJ(v))
#define AS_FN(v)     ((ObjFunction *)AS_OBJ(v))
#define AS_NATIVE(v) ((ObjNative *)AS_OBJ(v))

/* ---- Value helpers that every instruction needs: inline ---- */
static inline bool nova_is_truthy(NovaVal v) {
    if (IS_NIL(v)) return false;
    if (IS_BOOL(v)) return AS_BOOL(v);
    if (IS_NUM(v)) return AS_NUM(v) != 0;
    return true;  /* all objects truthy */
}
static inline bool nova_val_equal(NovaVal a, NovaVal b) {
    if (a.type != b.type) return false;
    switch (a.type) {
        case NOVA_VAL_NIL:  return true;
        case NOVA_VAL_BOOL: return AS_BOOL(a) == AS_BOOL(b);
        case NOVA_VAL_NUM:  return AS_NUM(a) == AS_NUM(b);
        case NOVA_VAL_OBJ: {
            if (IS_STRING(a) && IS_STRING(b)) {
                ObjString *sa = AS_STRING(a), *sb = AS_STRING(b);
                return sa->length == sb->length &&
                       memcmp(sa->chars, sb->chars, sa->length) == 0;
            }
            return AS_OBJ(a) == AS_OBJ(b);
        }
    }
    return false;
}
#endif /* NOVA_VALUE_H */
