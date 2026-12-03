/* chunk.h - Bytecode chunk (a list of instructions + constants + debug info) */
#ifndef NOVA_CHUNK_H
#define NOVA_CHUNK_H

#include "value.h"

/*
 * Opcodes for Nova's bytecode VM. Each instruction is 1 byte, possibly
 * followed by operand bytes (see comments).
 */
typedef enum {
    OP_NIL, OP_TRUE, OP_FALSE,     /* stack: -- -> val */
    OP_CONSTANT,                   /* u16 idx in constants */
    OP_POP,                        /* drop top */
    OP_DUP,                        /* duplicate top */
    /* Locals are just stack slots; we address them by slot number. */
    OP_GET_LOCAL,   /* u8 slot */
    OP_SET_LOCAL,   /* u8 slot */
    OP_DEF_GLOBAL,  /* u16 name-idx  (define top as global) */
    OP_GET_GLOBAL,  /* u16 name-idx */
    OP_SET_GLOBAL,  /* u16 name-idx */
    /* Binary / unary ops */
    OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
    OP_NEGATE, OP_NOT,
    OP_EQ, OP_NEQ, OP_LT, OP_GT, OP_LTE, OP_GTE,
    /* Control flow (offsets are u16 relative jumps) */
    OP_JUMP,            /* u16 offset */
    OP_JUMP_IF_FALSE,   /* u16 offset, peeks top, jumps if falsy (does NOT pop) */
    OP_JUMP_IF_TRUE,    /* u16 offset, peeks top, jumps if truthy (does NOT pop) */
    OP_LOOP,            /* u16 backward offset */
    /* Calls / return */
    OP_CALL,     /* u8 argc */
    OP_RETURN_0, /* return nil */
    OP_RETURN_1, /* return top */
    /* Arrays */
    OP_ARRAY_NEW,   /* u8 count -- pop count items, push array */
    OP_ARRAY_GET,   /* a i -- a[i] */
    OP_ARRAY_SET,   /* a i v -- a[i] = v, push v */
    OP_ARRAY_PUSH,  /* a v -- a.push(v) */
    /* Dicts */
    OP_DICT_NEW,    /* -- push new empty dict */
    OP_DICT_SET,    /* d k v -- d[k]=v, push d */
    OP_DICT_GET,    /* d k -- d[k] or nil */
    OP_DICT_HAS,    /* d k -- true if d has key k */
    /* Length (strings/arrays/dicts) */
    OP_LEN,
    /* Error handling */
    OP_PUSH_HANDLER,   /* u16 catch-offset -- push an exception handler */
    OP_POP_HANDLER,    /* pop exception handler (normal exit from try) */
    /* Misc */
    OP_IMPORT,      /* u16 name-idx -- import module */
    OP_SLICE,       /* a b c -- a[b:c]  (strings and arrays; nil index = open end) */
    OP_HALT
} OpCode;

/* Human-readable opcode name, e.g. "OP_ADD". */
const char *chunk_op_name(uint8_t op);
/* Total size in bytes of an instruction: opcode + operand bytes (1, 2 or 3). */
int chunk_op_size(uint8_t op);

/* Canonical textual dump of a function and everything it references
 * (constants, nested functions). The Nova-in-Nova compiler emits the exact
 * same text for the same bytecode; tests diff the two. */
void chunk_dump_function(struct ObjFunction *f, int indent);

typedef struct Chunk {
    uint8_t *code;
    int *lines;            /* source line for each instruction (debug) */
    size_t count;
    size_t capacity;
    ValArray constants;    /* constant pool */
} Chunk;

void chunk_init(Chunk *c);
void chunk_free(Chunk *c);
void chunk_write(Chunk *c, uint8_t byte, int line);
/* Write a 16-bit operand (little-endian). */
void chunk_write_u16(Chunk *c, uint16_t val, int line);
/* Add a constant, return its 16-bit index. */
uint16_t chunk_add_constant(Chunk *c, NovaVal v);
/* For debug: disassemble a chunk. */
void chunk_disassemble(Chunk *c, const char *name);
int  chunk_disassemble_instr(Chunk *c, int offset);

#endif /* NOVA_CHUNK_H */
