/* vm.h - Nova bytecode virtual machine */
#ifndef NOVA_VM_H
#define NOVA_VM_H

#include "nova.h"
#include "value.h"
#include "chunk.h"
#include "compiler.h"
#include "gc.h"

#define STACK_MAX 4096
#define FRAMES_MAX 128
#define GLOBALS_MAX 65536
#define HANDLER_MAX 64

typedef struct ExceptionHandler {
    int frame_idx;
    uint8_t *ip;        /* catch address */
    NovaVal *sp;        /* stack pointer to unwind to */
} ExceptionHandler;

typedef struct {
    ObjFunction *fn;
    uint8_t *ip;
    NovaVal *slots;  /* base of stack window for this frame */
} CallFrame;

struct NovaVM {
    NovaVal stack[STACK_MAX];
    NovaVal *sp;   /* stack pointer: points at first free slot */
    CallFrame frames[FRAMES_MAX];
    int frame_count;
    /* Globals: parallel arrays of name->value, plus a hash index from name
     * to slot so lookups do not scan every global. */
    ObjString *global_names[GLOBALS_MAX];
    NovaVal     global_vals[GLOBALS_MAX];
    int         global_count;
    ObjDict   *global_index;   /* name -> slot number */
    /* Modules already imported in this run (name -> true). */
    ObjDict   *imported;
    /* Linked list of all heap objects (for freeing). */
    Obj *objs;
    /* Path for imports (directory of current script). */
    char import_dir[1024];
    /* Exit code from last run. */
    int exit_code;
    /* Tracing flag (--trace). */
    bool trace;
    /* Current source text (for runtime error reporting). */
    const char *cur_source;
    const char *cur_file;
    /* Exception handler stack for try/catch. */
    ExceptionHandler handlers[HANDLER_MAX];
    int handler_count;
    /* One-character strings, created on first use and then shared, so that
     * s[i] on a string does not allocate a new object every time. */
    ObjString *char_cache[256];
    /* ---- Garbage collector ---- */
    /* Objects a C local still holds; see gc.h. */
    Obj  **gc_roots;
    int    gc_root_count;
    int    gc_root_cap;
    /* The mark worklist. */
    Obj  **gc_mark_stack;
    int    gc_mark_count;
    int    gc_mark_cap;
    /* Allocation counter at the last collection, and the budget for the
     * next one. */
    size_t gc_alloc_mark;
    size_t gc_threshold;
    /* Bytes held by live objects after the last collection. */
    size_t gc_live_bytes;
    /* Totals, for --gc-stats and the gc_stats() builtin. */
    size_t gc_freed_bytes;
    int    gc_collections;
    /* 0 disables collection, 1 collects at every safe point. */
    int    gc_enabled;
    int    gc_stress;
};

typedef enum {
    INTERP_OK,
    INTERP_COMPILE_ERROR,
    INTERP_RUNTIME_ERROR,
} InterpretResult;

void   vm_init(NovaVM *vm);
void   vm_free(NovaVM *vm);
void   vm_push(NovaVM *vm, NovaVal v);
NovaVal vm_pop(NovaVM *vm);
NovaVal vm_peek(NovaVM *vm, int distance);

InterpretResult nova_interpret_source(NovaVM *vm, const char *file, const char *src);
InterpretResult nova_interpret_file(NovaVM *vm, const char *path);
/* Compile a file and print its canonical bytecode listing. Returns 0 on success. */
int nova_dump_file(NovaVM *vm, const char *path);
void            nova_register_builtins(NovaVM *vm);

/* Globals table helpers */
int  vm_find_global(NovaVM *vm, ObjString *name);
int  vm_add_global(NovaVM *vm, ObjString *name, NovaVal val);
void vm_set_global(NovaVM *vm, int idx, NovaVal val);
NovaVal vm_get_global(NovaVM *vm, int idx);

/* Runtime error (sets INTERP_RUNTIME_ERROR). */
void vm_runtime_error(NovaVM *vm, const char *fmt, ...);

/* Import helper: compile the module called 'module' (searched next to the
 * running script, in the working directory, then in ./nova_pkg/).
 * Returns NULL and longjmps on failure. */
ObjFunction *vm_import_compile(NovaVM *vm, ObjString *module);


/* Link a freshly allocated heap object into the VM object list.
 * Must be called exactly once per object. */
void vm_track(NovaVM *vm, Obj *o);

/* Allocate heap objects (auto-tracked on the VM). */
ObjString   *vm_make_string(NovaVM *vm, const char *s, size_t len);
/* The one-character string for a byte; created once per VM and shared.
   Strings are immutable, and equality compares their contents, so sharing
   is invisible to programs. */
ObjString   *vm_char_string(NovaVM *vm, unsigned char c);
ObjArray    *vm_make_array(NovaVM *vm);
ObjDict     *vm_make_dict(NovaVM *vm);
/* The keys of a dictionary, as a tracked array. */
ObjArray    *vm_dict_keys(NovaVM *vm, ObjDict *d);
ObjFunction *vm_make_function(NovaVM *vm, const char *name, int arity);
ObjNative   *vm_make_native(NovaVM *vm, const char *name, NativeFn fn, int arity);

#endif /* NOVA_VM_H */
