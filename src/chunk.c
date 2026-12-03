/* chunk.c - Bytecode chunk implementation */
#include "chunk.h"

/* ---- Opcode metadata (mirrored by selfhost/opcodes.nv) ---- */

static const char *const op_names[] = {
    "OP_NIL", "OP_TRUE", "OP_FALSE", "OP_CONSTANT", "OP_POP", "OP_DUP",
    "OP_GET_LOCAL", "OP_SET_LOCAL", "OP_DEF_GLOBAL", "OP_GET_GLOBAL", "OP_SET_GLOBAL",
    "OP_ADD", "OP_SUB", "OP_MUL", "OP_DIV", "OP_MOD",
    "OP_NEGATE", "OP_NOT",
    "OP_EQ", "OP_NEQ", "OP_LT", "OP_GT", "OP_LTE", "OP_GTE",
    "OP_JUMP", "OP_JUMP_IF_FALSE", "OP_JUMP_IF_TRUE", "OP_LOOP",
    "OP_CALL", "OP_RETURN_0", "OP_RETURN_1",
    "OP_ARRAY_NEW", "OP_ARRAY_GET", "OP_ARRAY_SET", "OP_ARRAY_PUSH",
    "OP_DICT_NEW", "OP_DICT_SET", "OP_DICT_GET", "OP_DICT_HAS",
    "OP_LEN",
    "OP_PUSH_HANDLER", "OP_POP_HANDLER",
    "OP_IMPORT", "OP_SLICE", "OP_HALT"
};

/* Total instruction size: opcode byte + operand bytes. */
static const uint8_t op_sizes[] = {
    1, 1, 1, 3, 1, 1,
    2, 2, 3, 3, 3,
    1, 1, 1, 1, 1,
    1, 1,
    1, 1, 1, 1, 1, 1,
    3, 3, 3, 3,
    2, 1, 1,
    2, 1, 1, 1,
    1, 1, 1, 1,
    1,
    3, 1,
    3, 1, 1
};

_Static_assert(sizeof(op_names) / sizeof(op_names[0]) == OP_HALT + 1,
               "op_names out of sync with OpCode");
_Static_assert(sizeof(op_sizes) / sizeof(op_sizes[0]) == OP_HALT + 1,
               "op_sizes out of sync with OpCode");

const char *chunk_op_name(uint8_t op) {
    return op <= OP_HALT ? op_names[op] : "OP_UNKNOWN";
}

int chunk_op_size(uint8_t op) {
    return op <= OP_HALT ? op_sizes[op] : 1;
}

void chunk_init(Chunk *c) {
    c->code = NULL; c->lines = NULL;
    c->count = 0; c->capacity = 0;
    val_array_init(&c->constants);
}

void chunk_free(Chunk *c) {
    if (c->code) free(c->code);
    if (c->lines) free(c->lines);
    c->code = NULL; c->lines = NULL;
    c->count = 0; c->capacity = 0;
    val_array_free(&c->constants);
}

void chunk_write(Chunk *c, uint8_t byte, int line) {
    if (c->count + 1 > c->capacity) {
        size_t nc = c->capacity < 8 ? 8 : c->capacity * 2;
        c->code  = (uint8_t *)nova_realloc(c->code,  c->capacity, nc);
        c->lines = (int *)nova_realloc(c->lines, c->capacity * sizeof(int),
                                        nc * sizeof(int));
        c->capacity = nc;
    }
    c->code[c->count] = byte;
    c->lines[c->count] = line;
    c->count++;
}

void chunk_write_u16(Chunk *c, uint16_t val, int line) {
    chunk_write(c, (uint8_t)(val & 0xff), line);
    chunk_write(c, (uint8_t)((val >> 8) & 0xff), line);
}

uint16_t chunk_add_constant(Chunk *c, NovaVal v) {
    val_array_push(&c->constants, v);
    size_t idx = c->constants.count - 1;
    if (idx > 0xffff) {
        nova_error(NULL, 0, "too many constants in one chunk");
        exit(1);
    }
    return (uint16_t)idx;
}

/* ---- Disassembler (debug) ---- */

static int simple_instr(const char *name, int off) {
    printf("%-24s\n", name);
    return off + 1;
}
static int byte_instr(const char *name, Chunk *c, int off) {
    uint8_t slot = c->code[off+1];
    printf("%-24s %4d\n", name, slot);
    return off + 2;
}
static int u16_instr(const char *name, Chunk *c, int off) {
    uint16_t idx = (uint16_t)(c->code[off+1] | (c->code[off+2] << 8));
    printf("%-24s %4d  (", name, idx);
    if (idx < c->constants.count) nova_print_val(c->constants.data[idx]);
    printf(")\n");
    return off + 3;
}
static int jump_instr(const char *name, int sign, Chunk *c, int off) {
    uint16_t jmp = (uint16_t)(c->code[off+1] | (c->code[off+2] << 8));
    printf("%-24s %4d -> %d\n", name, off, off + 3 + sign * jmp);
    return off + 3;
}

int chunk_disassemble_instr(Chunk *c, int off) {
    printf("%04d ", off);
    if (off > 0 && c->lines[off] == c->lines[off-1]) printf("   | ");
    else printf("%4d ", c->lines[off]);

    uint8_t i = c->code[off];
    switch (i) {
        case OP_NIL:    return simple_instr("OP_NIL", off);
        case OP_TRUE:   return simple_instr("OP_TRUE", off);
        case OP_FALSE:  return simple_instr("OP_FALSE", off);
        case OP_CONSTANT: return u16_instr("OP_CONSTANT", c, off);
        case OP_POP:    return simple_instr("OP_POP", off);
        case OP_DUP:    return simple_instr("OP_DUP", off);
        case OP_GET_LOCAL: return byte_instr("OP_GET_LOCAL", c, off);
        case OP_SET_LOCAL: return byte_instr("OP_SET_LOCAL", c, off);
        case OP_DEF_GLOBAL: return u16_instr("OP_DEF_GLOBAL", c, off);
        case OP_GET_GLOBAL: return u16_instr("OP_GET_GLOBAL", c, off);
        case OP_SET_GLOBAL: return u16_instr("OP_SET_GLOBAL", c, off);
        case OP_ADD: return simple_instr("OP_ADD", off);
        case OP_SUB: return simple_instr("OP_SUB", off);
        case OP_MUL: return simple_instr("OP_MUL", off);
        case OP_DIV: return simple_instr("OP_DIV", off);
        case OP_MOD: return simple_instr("OP_MOD", off);
        case OP_NEGATE: return simple_instr("OP_NEGATE", off);
        case OP_NOT: return simple_instr("OP_NOT", off);
        case OP_EQ: return simple_instr("OP_EQ", off);
        case OP_NEQ: return simple_instr("OP_NEQ", off);
        case OP_LT: return simple_instr("OP_LT", off);
        case OP_GT: return simple_instr("OP_GT", off);
        case OP_LTE: return simple_instr("OP_LTE", off);
        case OP_GTE: return simple_instr("OP_GTE", off);
        case OP_JUMP: return jump_instr("OP_JUMP", 1, c, off);
        case OP_JUMP_IF_FALSE: return jump_instr("OP_JUMP_IF_FALSE", 1, c, off);
        case OP_JUMP_IF_TRUE: return jump_instr("OP_JUMP_IF_TRUE", 1, c, off);
        case OP_LOOP: return jump_instr("OP_LOOP", -1, c, off);
        case OP_CALL: return byte_instr("OP_CALL", c, off);
        case OP_RETURN_0: return simple_instr("OP_RETURN_0", off);
        case OP_RETURN_1: return simple_instr("OP_RETURN_1", off);
        case OP_ARRAY_NEW: return byte_instr("OP_ARRAY_NEW", c, off);
        case OP_ARRAY_GET: return simple_instr("OP_ARRAY_GET", off);
        case OP_ARRAY_SET: return simple_instr("OP_ARRAY_SET", off);
        case OP_ARRAY_PUSH: return simple_instr("OP_ARRAY_PUSH", off);
        case OP_DICT_NEW: return simple_instr("OP_DICT_NEW", off);
        case OP_DICT_SET: return simple_instr("OP_DICT_SET", off);
        case OP_DICT_GET: return simple_instr("OP_DICT_GET", off);
        case OP_DICT_HAS: return simple_instr("OP_DICT_HAS", off);
        case OP_LEN: return simple_instr("OP_LEN", off);
        case OP_PUSH_HANDLER: return jump_instr("OP_PUSH_HANDLER", 1, c, off);
        case OP_POP_HANDLER: return simple_instr("OP_POP_HANDLER", off);
        case OP_IMPORT: return u16_instr("OP_IMPORT", c, off);
        case OP_SLICE: return simple_instr("OP_SLICE", off);
        case OP_HALT: return simple_instr("OP_HALT", off);
        default:
            printf("Unknown opcode %d\n", i);
            return off + 1;
    }
}

/* ---- Canonical dump (must match selfhost/main.nv dump_fn) ---- */

static void dump_indent(int indent) {
    for (int i = 0; i < indent; i++) putchar(' ');
}

static void dump_quoted(const char *s, size_t len) {
    putchar('"');
    for (size_t i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)s[i];
        switch (ch) {
            case '\\': fputs("\\\\", stdout); break;
            case '"':  fputs("\\\"", stdout); break;
            case '\n': fputs("\\n", stdout); break;
            case '\r': fputs("\\r", stdout); break;
            case '\t': fputs("\\t", stdout); break;
            default:
                if (ch < 32 || ch >= 127) printf("\\x%02X", ch);
                else putchar(ch);
                break;
        }
    }
    putchar('"');
}

void chunk_dump_function(ObjFunction *f, int indent) {
    Chunk *c = f->chunk;

    dump_indent(indent);
    printf("== fn %s arity %d ==\n", f->name, f->arity);

    for (size_t i = 0; i < c->count; ) {
        uint8_t op = c->code[i];
        int size = chunk_op_size(op);
        dump_indent(indent);
        printf("%d %s", (int)i, chunk_op_name(op));
        for (int j = 1; j < size; j++) printf(" %d", c->code[i + j]);
        putchar('\n');
        i += (size_t)size;
    }

    dump_indent(indent);
    printf("-- consts %d --\n", (int)c->constants.count);
    for (size_t i = 0; i < c->constants.count; i++) {
        NovaVal v = c->constants.data[i];
        dump_indent(indent);
        printf("[%d] ", (int)i);
        if (IS_NIL(v)) {
            fputs("nil\n", stdout);
        } else if (IS_BOOL(v)) {
            printf("bool %s\n", AS_BOOL(v) ? "true" : "false");
        } else if (IS_NUM(v)) {
            char buf[64];
            printf("num %s\n", nova_val_to_cstr(v, buf, sizeof buf));
        } else if (IS_STRING(v)) {
            fputs("str ", stdout);
            dump_quoted(AS_CSTRING(v), AS_STRING(v)->length);
            putchar('\n');
        } else if (IS_FN(v)) {
            ObjFunction *nf = AS_FN(v);
            printf("fn %s arity %d\n", nf->name, nf->arity);
            chunk_dump_function(nf, indent + 2);
        } else if (IS_NATIVE(v)) {
            printf("native %s\n", AS_NATIVE(v)->name);
        } else {
            fputs("object\n", stdout);
        }
    }

    dump_indent(indent);
    printf("-- code %d --\n", (int)c->count);
    dump_indent(indent);
    for (size_t i = 0; i < c->count; i++) {
        if (i) putchar(' ');
        printf("%d", c->code[i]);
    }
    putchar('\n');

    dump_indent(indent);
    fputs("-- lines --\n", stdout);
    dump_indent(indent);
    for (size_t i = 0; i < c->count; i++) {
        if (i) putchar(' ');
        printf("%d", c->lines[i]);
    }
    putchar('\n');
}

void chunk_disassemble(Chunk *c, const char *name) {
    printf("== %s ==\n", name);
    for (int off = 0; off < (int)c->count; ) {
        off = chunk_disassemble_instr(c, off);
    }
}
