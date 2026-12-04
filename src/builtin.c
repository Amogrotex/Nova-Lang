/* builtin.c - Built-in functions available to Nova programs */
#include "builtin.h"
#include <time.h>
#include <stdio.h>
#include <math.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <errno.h>

/* All builtins have signature: NativeFn(NovaVM*, int argc, NovaVal* args) */

static NovaVal bi_print(NovaVM *vm, int argc, NovaVal *args) {
    for (int i = 0; i < argc; i++) {
        if (i > 0) printf(" ");
        nova_print_val(args[i]);
    }
    printf("\n");
    fflush(stdout);
    (void)vm;
    return nova_nil();
}

static NovaVal bi_write(NovaVM *vm, int argc, NovaVal *args) {
    for (int i = 0; i < argc; i++) {
        if (i > 0) printf(" ");
        nova_print_val(args[i]);
    }
    fflush(stdout);
    (void)vm;
    return nova_nil();
}

/* globals() -> dict of every global (builtins included). */
static NovaVal bi_globals(NovaVM *vm, int argc, NovaVal *args) {
    (void)argc; (void)args;
    ObjDict *d = vm_make_dict(vm);
    for (int i = 0; i < vm->global_count; i++) {
        dict_set(d, vm->global_names[i], vm->global_vals[i]);
    }
    return nova_obj_val((Obj *)d);
}

/* has(dict, key) -> true if the key is present (even when its value is nil). */
static NovaVal bi_has(NovaVM *vm, int argc, NovaVal *args) {
    (void)argc;
    if (!IS_DICT(args[0])) vm_runtime_error(vm, "has() expects a dict");
    if (!IS_STRING(args[1])) vm_runtime_error(vm, "dict keys must be strings");
    NovaVal out;
    return nova_bool(dict_get(AS_DICT(args[0]), AS_STRING(args[1]), &out));
}

/* join(array, sep) -> string. Non-string elements use their print form. */
static NovaVal bi_join(NovaVM *vm, int argc, NovaVal *args) {
    (void)argc;
    if (!IS_ARRAY(args[0])) vm_runtime_error(vm, "join() expects an array");
    if (!IS_STRING(args[1])) vm_runtime_error(vm, "join() expects a string separator");
    ObjArray *a = AS_ARRAY(args[0]);
    ObjString *sep = AS_STRING(args[1]);

    size_t total = 0;                      /* first pass: how much room */
    for (size_t i = 0; i < a->items.count; i++) {
        NovaVal v = a->items.data[i];
        if (IS_STRING(v)) {
            total += AS_STRING(v)->length;
        } else {
            char buf[128];
            total += strlen(nova_val_to_cstr(v, buf, sizeof buf));
        }
        if (i > 0) total += sep->length;
    }

    char *out = (char *)nova_alloc(total + 1);
    size_t pos = 0;
    for (size_t i = 0; i < a->items.count; i++) {
        if (i > 0) {
            memcpy(out + pos, sep->chars, sep->length);
            pos += sep->length;
        }
        NovaVal v = a->items.data[i];
        if (IS_STRING(v)) {
            memcpy(out + pos, AS_CSTRING(v), AS_STRING(v)->length);
            pos += AS_STRING(v)->length;
        } else {
            char buf[128];
            const char *s = nova_val_to_cstr(v, buf, sizeof buf);
            size_t n = strlen(s);
            memcpy(out + pos, s, n);
            pos += n;
        }
    }
    out[pos] = '\0';
    ObjString *s = vm_make_string(vm, out, pos);
    free(out);
    return nova_obj_val((Obj *)s);
}

/* exit(code) -- stop the process immediately with the given status. */
static NovaVal bi_exit(NovaVM *vm, int argc, NovaVal *args) {
    (void)argc;
    if (!IS_NUM(args[0])) vm_runtime_error(vm, "exit expects a number");
    int code = (int)AS_NUM(args[0]);
    fflush(stdout);
    exit(code);
    return nova_nil(); /* unreachable */
}

static NovaVal bi_len(NovaVM *vm, int argc, NovaVal *args) {
    (void)argc;
    NovaVal v = args[0];
    if (IS_STRING(v)) return nova_num((double)AS_STRING(v)->length);
    if (IS_ARRAY(v))  return nova_num((double)AS_ARRAY(v)->items.count);
    if (IS_DICT(v))   return nova_num((double)AS_DICT(v)->count);
    /* Same message as OP_LEN, so len(x) and x.len agree. */
    vm_runtime_error(vm, "len() needs a string, array, or dict");
    return nova_num(0);
}

static NovaVal bi_str(NovaVM *vm, int argc, NovaVal *args) {
    char buf[128];
    const char *s = nova_val_to_cstr(args[0], buf, sizeof buf);
    ObjString *os;
    if ((void*)s == (void*)buf) {
        os = vm_make_string(vm, s, strlen(s));
    } else {
        os = vm_make_string(vm, AS_CSTRING(args[0]), AS_STRING(args[0])->length);
    }
    return nova_obj_val((Obj*)os);
}

static NovaVal bi_num(NovaVM *vm, int argc, NovaVal *args) {
    (void)vm;
    NovaVal v = args[0];
    if (IS_NUM(v)) return v;
    if (IS_STRING(v)) return nova_num(strtod(AS_CSTRING(v), NULL));
    if (IS_BOOL(v)) return nova_num(AS_BOOL(v) ? 1 : 0);
    return nova_num(0);
}

static NovaVal bi_input(NovaVM *vm, int argc, NovaVal *args) {
    if (argc >= 1) { nova_print_val(args[0]); fflush(stdout); }
    char buf[1024];
    if (!fgets(buf, sizeof buf, stdin)) return nova_nil();
    size_t n = strlen(buf);
    while (n > 0 && (buf[n-1] == '\n' || buf[n-1] == '\r')) buf[--n] = '\0';
    ObjString *s = vm_make_string(vm, buf, n);
    return nova_obj_val((Obj*)s);
}

static NovaVal bi_push(NovaVM *vm, int argc, NovaVal *args) {
    (void)vm;
    if (!IS_ARRAY(args[0])) return nova_nil();
    array_push_val(AS_ARRAY(args[0]), args[1]);
    return nova_nil();
}

static NovaVal bi_range(NovaVM *vm, int argc, NovaVal *args) {
    long start = 0, end, step = 1;
    if (argc == 1) { end = (long)AS_NUM(args[0]); }
    else if (argc == 2) { start = (long)AS_NUM(args[0]); end = (long)AS_NUM(args[1]); }
    else { start = (long)AS_NUM(args[0]); end = (long)AS_NUM(args[1]); step = (long)AS_NUM(args[2]); }
    ObjArray *a = vm_make_array(vm);
    if (step > 0) {
        for (long i = start; i < end; i += step)
            array_push_val(a, nova_num((double)i));
    } else if (step < 0) {
        for (long i = start; i > end; i += step)
            array_push_val(a, nova_num((double)i));
    }
    return nova_obj_val((Obj*)a);
}

static NovaVal bi_clock(NovaVM *vm, int argc, NovaVal *args) {
    (void)vm; (void)argc; (void)args;
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return nova_num(ts.tv_sec + ts.tv_nsec / 1e9);
}

static NovaVal bi_type(NovaVM *vm, int argc, NovaVal *args) {
    (void)vm;
    NovaVal v = args[0];
    const char *name = "nil";
    switch (v.type) {
        case NOVA_VAL_NIL:   name = "nil"; break;
        case NOVA_VAL_BOOL:  name = "bool"; break;
        case NOVA_VAL_NUM:   name = "number"; break;
        case NOVA_VAL_OBJ:
            switch (OBJ_TYPE(v)) {
                case NOVA_OBJ_STRING: name = "string"; break;
                case NOVA_OBJ_ARRAY:  name = "array"; break;
                case NOVA_OBJ_DICT:   name = "dict"; break;
                case NOVA_OBJ_FUNCTION: name = "function"; break;
                case NOVA_OBJ_NATIVE:   name = "function"; break;
                default: name = "object"; break;
            }
            break;
    }
    ObjString *s = vm_make_string(vm, name, strlen(name));
    return nova_obj_val((Obj*)s);
}

static NovaVal bi_assert(NovaVM *vm, int argc, NovaVal *args) {
    if (!nova_is_truthy(args[0])) {
        const char *msg = "assertion failed";
        if (argc >= 2 && IS_STRING(args[1])) msg = AS_CSTRING(args[1]);
        vm_runtime_error(vm, "%s", msg);
    }
    return nova_nil();
}

/* ---- File I/O ---- */

static char *read_file_all(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = (char*)nova_alloc(sz + 1);
    size_t n = fread(buf, 1, sz, f);
    buf[n] = '\0';
    fclose(f);
    if (out_len) *out_len = n;
    return buf;
}

static NovaVal bi_read_file(NovaVM *vm, int argc, NovaVal *args) {
    if (!IS_STRING(args[0])) vm_runtime_error(vm, "read_file expects a string path");
    size_t len;
    char *data = read_file_all(AS_CSTRING(args[0]), &len);
    if (!data) return nova_nil();
    ObjString *s = vm_make_string(vm, data, len);
    free(data);
    return nova_obj_val((Obj*)s);
}

static NovaVal bi_write_file(NovaVM *vm, int argc, NovaVal *args) {
    if (!IS_STRING(args[0]) || !IS_STRING(args[1]))
        vm_runtime_error(vm, "write_file(path, contents)");
    FILE *f = fopen(AS_CSTRING(args[0]), "wb");
    if (!f) return nova_bool(false);
    ObjString *data = AS_STRING(args[1]);
    size_t written = fwrite(data->chars, 1, data->length, f);
    int close_status = fclose(f);
    return nova_bool(written == data->length && close_status == 0);
}

static NovaVal bi_exists(NovaVM *vm, int argc, NovaVal *args) {
    if (!IS_STRING(args[0])) vm_runtime_error(vm, "exists expects a string path");
    struct stat st;
    return nova_bool(stat(AS_CSTRING(args[0]), &st) == 0);
}

static NovaVal bi_keys(NovaVM *vm, int argc, NovaVal *args) {
    if (IS_DICT(args[0])) {
        ObjArray *a = vm_dict_keys(vm, AS_DICT(args[0]));
        return nova_obj_val((Obj*)a);
    }
    if (IS_ARRAY(args[0])) {
        ObjArray *a = AS_ARRAY(args[0]);
        ObjArray *out = vm_make_array(vm);
        for (size_t i = 0; i < a->items.count; i++) {
            array_push_val(out, nova_num((double)i));
        }
        return nova_obj_val((Obj*)out);
    }
    vm_runtime_error(vm, "keys() expects a dict or array");
    return nova_nil();
}

static NovaVal bi_append(NovaVM *vm, int argc, NovaVal *args) {
    if (!IS_ARRAY(args[0])) vm_runtime_error(vm, "append() first arg must be array");
    array_push_val(AS_ARRAY(args[0]), args[1]);
    return args[0];
}

static NovaVal bi_sqrt(NovaVM *vm, int argc, NovaVal *args) {
    if (!IS_NUM(args[0])) vm_runtime_error(vm, "sqrt expects a number");
    return nova_num(sqrt(AS_NUM(args[0])));
}

/* ---- ANSI color helpers ---- */

static NovaVal bi_red(NovaVM *vm, int argc, NovaVal *args) {
    char buf[1024];
    const char *s;
    if (IS_STRING(args[0])) s = AS_CSTRING(args[0]);
    else { s = nova_val_to_cstr(args[0], buf, sizeof buf); }
    char out[2048];
    snprintf(out, sizeof out, "\033[91m%s\033[0m", s);
    ObjString *r = vm_make_string(vm, out, strlen(out));
    return nova_obj_val((Obj*)r);
}
static NovaVal bi_green(NovaVM *vm, int argc, NovaVal *args) {
    char buf[1024];
    const char *s;
    if (IS_STRING(args[0])) s = AS_CSTRING(args[0]);
    else { s = nova_val_to_cstr(args[0], buf, sizeof buf); }
    char out[2048];
    snprintf(out, sizeof out, "\033[92m%s\033[0m", s);
    ObjString *r = vm_make_string(vm, out, strlen(out));
    return nova_obj_val((Obj*)r);
}
static NovaVal bi_yellow(NovaVM *vm, int argc, NovaVal *args) {
    char buf[1024];
    const char *s;
    if (IS_STRING(args[0])) s = AS_CSTRING(args[0]);
    else { s = nova_val_to_cstr(args[0], buf, sizeof buf); }
    char out[2048];
    snprintf(out, sizeof out, "\033[93m%s\033[0m", s);
    ObjString *r = vm_make_string(vm, out, strlen(out));
    return nova_obj_val((Obj*)r);
}
static NovaVal bi_blue(NovaVM *vm, int argc, NovaVal *args) {
    char buf[1024];
    const char *s;
    if (IS_STRING(args[0])) s = AS_CSTRING(args[0]);
    else { s = nova_val_to_cstr(args[0], buf, sizeof buf); }
    char out[2048];
    snprintf(out, sizeof out, "\033[94m%s\033[0m", s);
    ObjString *r = vm_make_string(vm, out, strlen(out));
    return nova_obj_val((Obj*)r);
}
static NovaVal bi_bold(NovaVM *vm, int argc, NovaVal *args) {
    char buf[1024];
    const char *s;
    if (IS_STRING(args[0])) s = AS_CSTRING(args[0]);
    else { s = nova_val_to_cstr(args[0], buf, sizeof buf); }
    char out[2048];
    snprintf(out, sizeof out, "\033[1m%s\033[0m", s);
    ObjString *r = vm_make_string(vm, out, strlen(out));
    return nova_obj_val((Obj*)r);
}

/* Defined in vm.c — throws a runtime error catchable by try/catch. */
extern NovaVal bi_error(NovaVM *vm, int argc, NovaVal *args);

/* ---- Shell / system ---- */

static NovaVal bi_shell(NovaVM *vm, int argc, NovaVal *args) {
    if (!IS_STRING(args[0])) vm_runtime_error(vm, "shell expects a string command");
    const char *cmd = AS_CSTRING(args[0]);
    FILE *p = popen(cmd, "r");
    if (!p) return nova_nil();
    size_t cap = 4096, len = 0;
    char *buf = (char*)malloc(cap);
    if (!buf) { pclose(p); return nova_nil(); }
    while (!feof(p)) {
        if (len + 1024 >= cap) { cap *= 2; buf = realloc(buf, cap); }
        size_t n = fread(buf + len, 1, 1024, p);
        len += n;
        if (n == 0) break;
    }
    buf[len] = '\0';
    pclose(p);
    ObjString *s = vm_make_string(vm, buf, len);
    free(buf);
    return nova_obj_val((Obj*)s);
}

/* Global storage for argv (set by main.c) */
char **nova_argv_storage = NULL;
int    nova_argc_storage = 0;

static NovaVal bi_args(NovaVM *vm, int argc, NovaVal *args) {
    (void)argc; (void)args;
    ObjArray *a = vm_make_array(vm);
    for (int i = 0; i < nova_argc_storage; i++) {
        ObjString *s = vm_make_string(vm, nova_argv_storage[i], strlen(nova_argv_storage[i]));
        array_push_val(a, nova_obj_val((Obj*)s));
    }
    return nova_obj_val((Obj*)a);
}

static NovaVal bi_env(NovaVM *vm, int argc, NovaVal *args) {
    if (!IS_STRING(args[0])) vm_runtime_error(vm, "env expects a string key");
    const char *v = getenv(AS_CSTRING(args[0]));
    if (!v) return nova_nil();
    ObjString *s = vm_make_string(vm, v, strlen(v));
    return nova_obj_val((Obj*)s);
}

static NovaVal bi_char_code(NovaVM *vm, int argc, NovaVal *args) {
    if (!IS_STRING(args[0])) vm_runtime_error(vm, "char_code expects a string");
    const char *s = AS_CSTRING(args[0]);
    if (AS_STRING(args[0])->length == 0) return nova_num(-1);
    return nova_num((double)(unsigned char)s[0]);
}

static NovaVal bi_char_from(NovaVM *vm, int argc, NovaVal *args) {
    if (!IS_NUM(args[0])) vm_runtime_error(vm, "char_from expects a number");
    return nova_obj_val((Obj *)vm_char_string(vm, (unsigned char)(int)AS_NUM(args[0])));
}

static NovaVal bi_sleep(NovaVM *vm, int argc, NovaVal *args) {
    if (!IS_NUM(args[0])) vm_runtime_error(vm, "sleep expects seconds");
    double secs = AS_NUM(args[0]);
    struct timespec ts;
    ts.tv_sec = (time_t)secs;
    ts.tv_nsec = (long)((secs - ts.tv_sec) * 1e9);
    nanosleep(&ts, NULL);
    return nova_nil();
}

static NovaVal bi_int(NovaVM *vm, int argc, NovaVal *args) {
    NovaVal v = args[0];
    if (IS_NUM(v)) return nova_num((double)(long long)AS_NUM(v));
    if (IS_STRING(v)) return nova_num((double)strtoll(AS_CSTRING(v), NULL, 10));
    if (IS_BOOL(v)) return nova_num(AS_BOOL(v) ? 1 : 0);
    return nova_num(0);
}

static void reg(NovaVM *vm, const char *name, NativeFn fn, int arity) {
    ObjNative *n = vm_make_native(vm, name, fn, arity);
    ObjString *s = vm_make_string(vm, name, strlen(name));
    vm_add_global(vm, s, nova_obj_val((Obj*)n));
}

/* gc() -- run the garbage collector now. Returns nil; use gc_stats() for
 * the numbers. */
static NovaVal bi_gc(NovaVM *vm, int argc, NovaVal *args) {
    (void)argc; (void)args;
    gc_collect(vm);
    return nova_nil();
}

/* gc_stats() -> dict with what the collector has done so far. */
static NovaVal bi_gc_stats(NovaVM *vm, int argc, NovaVal *args) {
    (void)argc; (void)args;
    ObjDict *d = vm_make_dict(vm);
    dict_set(d, vm_make_string(vm, "live_bytes", 10),    nova_num((double)vm->gc_live_bytes));
    dict_set(d, vm_make_string(vm, "freed_bytes", 11),   nova_num((double)vm->gc_freed_bytes));
    dict_set(d, vm_make_string(vm, "collections", 11),   nova_num((double)vm->gc_collections));
    dict_set(d, vm_make_string(vm, "threshold", 9),      nova_num((double)vm->gc_threshold));
    dict_set(d, vm_make_string(vm, "enabled", 7),        nova_bool(vm->gc_enabled != 0));
    return nova_obj_val((Obj *)d);
}

void nova_register_builtins(NovaVM *vm) {
    reg(vm, "print",  bi_print, -1); /* variadic */
    reg(vm, "write",  bi_write, -1); /* variadic, no newline */
    reg(vm, "globals", bi_globals, 0);
    reg(vm, "has",    bi_has, 2);
    reg(vm, "join",   bi_join, 2);
    reg(vm, "exit",   bi_exit, 1);
    reg(vm, "len",    bi_len, 1);
    reg(vm, "str",    bi_str, 1);
    reg(vm, "num",    bi_num, 1);
    reg(vm, "input",  bi_input, -1);
    reg(vm, "push",   bi_push, 2);
    reg(vm, "range",  bi_range, -1);
    reg(vm, "clock",  bi_clock, 0);
    reg(vm, "type",   bi_type, 1);
    reg(vm, "assert", bi_assert, -1);
    reg(vm, "read_file",  bi_read_file, 1);
    reg(vm, "write_file", bi_write_file, 2);
    reg(vm, "exists", bi_exists, 1);
    reg(vm, "keys",   bi_keys, 1);
    reg(vm, "append", bi_append, 2);
    reg(vm, "sqrt",   bi_sqrt, 1);
    reg(vm, "int",    bi_int, 1);
    reg(vm, "red",    bi_red, 1);
    reg(vm, "green",  bi_green, 1);
    reg(vm, "yellow", bi_yellow, 1);
    reg(vm, "blue",   bi_blue, 1);
    reg(vm, "bold",   bi_bold, 1);
    reg(vm, "error",  bi_error, 1);
    reg(vm, "shell",  bi_shell, 1);
    reg(vm, "args",   bi_args, 0);
    reg(vm, "env",    bi_env, 1);
    reg(vm, "sleep",  bi_sleep, 1);
    reg(vm, "char_code", bi_char_code, 1);
    reg(vm, "char_from", bi_char_from, 1);
    reg(vm, "gc",       bi_gc, 0);
    reg(vm, "gc_stats", bi_gc_stats, 0);
}
