/* compiler.c - Single-pass parser + bytecode compiler for Nova.
 *
 * This follows Pratt parsing for expressions (precedence climbing)
 * and recursive descent for statements. Output is a Chunk of bytecode.
 */
#include "compiler.h"
#include "vm.h"
#include "gc.h"
#include "diag.h"
#include <stdio.h>
#include <setjmp.h>

/* ---- Forward decls ---- */
typedef struct Compiler Compiler;
static void declaration(Compiler *c);
static void statement(Compiler *c);
static void expression(Compiler *c);

/* ---- Parse rules for Pratt parser ---- */
typedef enum {
    PREC_NONE,
    PREC_ASSIGN,   /* = */
    PREC_OR,       /* or */
    PREC_AND,      /* and */
    PREC_EQUALITY, /* == != */
    PREC_COMPARE,  /* < > <= >= */
    PREC_TERM,     /* + - */
    PREC_FACTOR,   /* * / % */
    PREC_UNARY,    /* ! - */
    PREC_CALL,     /* . () [] */
    PREC_PRIMARY
} Precedence;

typedef void (*ParseFn)(Compiler *c, bool can_assign);

typedef struct {
    ParseFn prefix;
    ParseFn infix;
    Precedence prec;
} ParseRule;

/* ---- Local variable tracking ---- */
#define MAX_LOCALS 256
#define UPVAL_MAX 256

typedef struct {
    Token name;
    int depth;     /* scope depth; -1 = uninitialized */
    bool is_captured;
} Local;

typedef enum { FN_SCRIPT, FN_FUNCTION } FnType;

struct Compiler {
    Compiler *enclosing;
    ObjFunction *fn;
    FnType fntype;
    Local locals[MAX_LOCALS];
    int local_count;
    int scope_depth;
    /* Loops: for break/continue */
    int *loop_breaks;     /* offsets to patch */
    int  break_count;
    int  break_cap;
    int  loop_start;      /* offset where continue should jump */
    int  loop_scope_depth;
    int  loop_try_depth;  /* try_depth when the innermost loop began */
    /* try/catch: how many exception handlers are open in this function */
    int  try_depth;
};

struct NovaVM;

/* ---- The Parser (shared while compiling one function) ---- */
typedef struct {
    Lexer lex;
    Token prev;
    Token cur;
    bool had_error;
    bool panic;
    bool compiling;   /* true while a compilation is in progress */
    NovaVM *vm;
    Compiler *current;
    const char *source;
} Parser;

static Parser parser;

int compiler_cur_col(void) { return parser.cur.col; }
int compiler_prev_col(void) { return parser.prev.col; }
const char *compiler_source(void) { return parser.source; }

/* ---------------- Errors ---------------- */

static void error_at(Token *t, const char *msg) {
    if (parser.panic) return;
    parser.panic = true;
    parser.had_error = true;

    const char *sev = "Error";
    if (t->kind == TOK_EOF) {
        diag_show_source(parser.lex.file, t->line, t->col, parser.source,
                         0, 0, sev, C_RED, msg);
        fprintf(stderr, "      %sat end of input%s\n", C_DIM, C_RESET);
    } else if (t->kind == TOK_ERROR) {
        /* Lexer error: point at the character that caused it. */
        diag_show_source(parser.lex.file, t->line, t->col, parser.source,
                         t->col - 1, 1, sev, C_RED, msg);
    } else {
        diag_show_source(parser.lex.file, t->line, t->col, parser.source,
                         t->col - 1, t->length > 0 ? t->length : 1,
                         sev, C_RED, msg);
    }
}
static void error(const char *msg) { error_at(&parser.prev, msg); }
static void error_at_cur(const char *msg) { error_at(&parser.cur, msg); }

/* ---------------- Token helpers ---------------- */

static void advance_p(void) {
    parser.prev = parser.cur;
    while (true) {
        parser.cur = lexer_next(&parser.lex);
        if (parser.cur.kind != TOK_ERROR) break;
        error_at_cur(parser.cur.start);
    }
}
static bool check(TokKind k) { return parser.cur.kind == k; }
static bool match_p(TokKind k) {
    if (!check(k)) return false;
    advance_p();
    return true;
}
static void consume(TokKind k, const char *msg) {
    if (parser.cur.kind == k) { advance_p(); return; }
    error_at_cur(msg);
}

/* ---------------- Chunk emit helpers ---------------- */

static Chunk *cur_chunk(void) { return parser.current->fn->chunk; }
static int cur_line(void) { return parser.prev.line; }

static void emit(uint8_t b) { chunk_write(cur_chunk(), b, cur_line()); }
static void emit_u16(uint16_t w) { chunk_write_u16(cur_chunk(), w, cur_line()); }
static void emit_const(NovaVal v) {
    emit(OP_CONSTANT); emit_u16(chunk_add_constant(cur_chunk(), v));
}
static uint16_t identifier_const(Token *name) {
    ObjString *s = vm_make_string(parser.vm, name->start, name->length);
    return chunk_add_constant(cur_chunk(), nova_obj_val((Obj *)s));
}
static void emit_loop(int loop_start) {
    emit(OP_LOOP);
    int off = (int)cur_chunk()->count - loop_start + 2;
    if (off > 0xffff) { error("loop body too large"); off = 0; }
    emit_u16((uint16_t)off);
}
static int emit_jump(uint8_t op) {
    emit(op); emit_u16(0xffff); return (int)cur_chunk()->count - 2;
}
static void patch_jump(int off) {
    int jump = (int)cur_chunk()->count - off - 2;
    if (jump > 0xffff) error("jump too far");
    cur_chunk()->code[off]     = (uint8_t)(jump & 0xff);
    cur_chunk()->code[off + 1] = (uint8_t)((jump >> 8) & 0xff);
}
static void emit_return() {
    emit(OP_NIL); emit(OP_RETURN_1);
}

/* ---------------- Compiler scope/locals ---------------- */

static void compiler_init(Compiler *c, Compiler *enclosing, FnType ft, const char *name) {
    c->enclosing = enclosing;
    c->fn = vm_make_function(parser.vm, name, 0);
    c->fn->chunk = (Chunk *)nova_alloc(sizeof(Chunk));
    chunk_init(c->fn->chunk);
    c->fntype = ft;
    c->local_count = 0;
    c->scope_depth = 0;
    c->loop_breaks = NULL;
    c->break_count = 0;
    c->break_cap = 0;
    c->loop_start = -1;
    c->loop_scope_depth = 0;
    c->loop_try_depth = 0;
    c->try_depth = 0;
    parser.current = c;

    /* Locals[0] is reserved for the VM's own use (the call frame base). */
    Local *local = &c->locals[c->local_count++];
    local->depth = 0;
    local->name.start = ""; local->name.length = 0;
    local->is_captured = false;
}

static ObjFunction *compiler_end(void) {
    emit_return();
    ObjFunction *f = parser.current->fn;
    if (parser.current->loop_breaks) free(parser.current->loop_breaks);
    parser.current = parser.current->enclosing;
    return f;
}

static void begin_scope(void) { parser.current->scope_depth++; }
static void end_scope(void) {
    Compiler *c = parser.current;
    c->scope_depth--;
    /* Pop locals that went out of scope. */
    while (c->local_count > 0 &&
           c->locals[c->local_count - 1].depth > c->scope_depth) {
        emit(OP_POP);
        c->local_count--;
    }
}

static bool ident_eq(Token *a, Token *b) {
    if (a->length != b->length) return false;
    return memcmp(a->start, b->start, a->length) == 0;
}

/* Find a local by name in current compiler. Returns slot index or -1. */
static int resolve_local(Compiler *c, Token *name) {
    for (int i = c->local_count - 1; i >= 0; i--) {
        Local *l = &c->locals[i];
        if (ident_eq(&l->name, name)) {
            if (l->depth == -1) error("can't read local in its own initializer");
            return i;
        }
    }
    return -1;
}

static void add_local(Token name) {
    Compiler *c = parser.current;
    if (c->local_count >= MAX_LOCALS) {
        error_at_cur("too many locals in function"); return;
    }
    Local *l = &c->locals[c->local_count++];
    l->name = name;
    l->depth = -1; /* uninitialized */
    l->is_captured = false;
}

/* Returns true if we're in the top-level script's global scope (depth 0, script). */
static bool in_global_scope(void) {
    return parser.current->fntype == FN_SCRIPT && parser.current->scope_depth == 0;
}

static void declare_local(void) {
    /* In the top-level script's outermost scope, variables are globals, not locals. */
    if (in_global_scope()) return;
    Token *name = &parser.prev;
    Compiler *c = parser.current;
    for (int i = c->local_count - 1; i >= 0; i--) {
        Local *l = &c->locals[i];
        if (l->depth != -1 && l->depth < c->scope_depth) break;
        if (ident_eq(&l->name, name)) {
            error("variable with this name already declared in this scope");
        }
    }
    add_local(*name);
}

static uint16_t declare_define_variable() {
    declare_local();
    if (!in_global_scope()) return 0; /* local, no global index */
    return identifier_const(&parser.prev);
}

static void mark_local_initialized(void) {
    if (in_global_scope()) return;
    /* For function-scope depth 0, assign depth 0 explicitly. */
    parser.current->locals[parser.current->local_count - 1].depth
        = parser.current->scope_depth;
}

static void define_variable(uint16_t global) {
    if (!in_global_scope()) {
        mark_local_initialized();
        return;
    }
    emit(OP_DEF_GLOBAL); emit_u16(global);
}

/* ---------------- Expressions (Pratt parser) ---------------- */

static ParseRule *get_rule(TokKind k); /* forward */

static void parse_precedence(Precedence p) {
    advance_p();
    ParseFn prefix = get_rule(parser.prev.kind)->prefix;
    if (!prefix) { error("expected expression"); return; }
    bool can_assign = p <= PREC_ASSIGN;
    prefix(parser.current, can_assign);

    while (p <= get_rule(parser.cur.kind)->prec) {
        advance_p();
        ParseFn infix = get_rule(parser.prev.kind)->infix;
        infix(parser.current, can_assign);
    }

    /* Assignment (=) is handled directly in the variable/subscript rules. */
}

static void expression(Compiler *c) { (void)c; parse_precedence(PREC_ASSIGN); }

static void block(void);

static void number_literal(Compiler *c, bool can_assign) {
    (void)c; (void)can_assign;
    emit_const(nova_num(parser.prev.num));
}
static void literal(Compiler *c, bool can_assign) {
    (void)c; (void)can_assign;
    switch (parser.prev.kind) {
        case TOK_TRUE:  emit(OP_TRUE); break;
        case TOK_FALSE: emit(OP_FALSE); break;
        case TOK_NIL:   emit(OP_NIL); break;
        default: return;
    }
}
static void string_literal(Compiler *c, bool can_assign) {
    (void)c; (void)can_assign;
    /* Token includes quotes; slice them out and process escapes simply. */
    const char *src_chars = parser.prev.start + 1;
    int len = parser.prev.length - 2;
    /* Build processed string (handle \n, \t, \\, \", \0). */
    char *buf = (char *)nova_alloc(len + 1);
    int bi = 0;
    for (int i = 0; i < len; i++) {
        char ch = src_chars[i];
        if (ch == '\\' && i + 1 < len) {
            char nx = src_chars[++i];
            switch (nx) {
                case 'n': buf[bi++] = '\n'; break;
                case 't': buf[bi++] = '\t'; break;
                case 'r': buf[bi++] = '\r'; break;
                case '0': buf[bi++] = '\0'; break;
                case '\\': buf[bi++] = '\\'; break;
                case '"': buf[bi++] = '"'; break;
                default: buf[bi++] = nx; break;
            }
        } else {
            buf[bi++] = ch;
        }
    }
    ObjString *s = vm_make_string(parser.vm, buf, (size_t)bi);
    uint16_t idx = chunk_add_constant(cur_chunk(), nova_obj_val((Obj *)s));
    emit(OP_CONSTANT); emit_u16(idx);
    free(buf);
}

static void grouping(Compiler *c, bool can_assign) {
    (void)can_assign;
    expression(c);
    consume(TOK_RPAREN, "expected ')' after expression");
}

static void unary(Compiler *c, bool can_assign) {
    (void)can_assign;
    TokKind op = parser.prev.kind;
    parse_precedence(PREC_UNARY);
    switch (op) {
        case TOK_MINUS: emit(OP_NEGATE); break;
        case TOK_BANG:  emit(OP_NOT); break;
        default: return;
    }
}

static void binary(Compiler *c, bool can_assign) {
    (void)c; (void)can_assign;
    TokKind op = parser.prev.kind;
    ParseRule *r = get_rule(op);
    parse_precedence((Precedence)(r->prec + 1));
    switch (op) {
        case TOK_PLUS:  emit(OP_ADD); break;
        case TOK_MINUS: emit(OP_SUB); break;
        case TOK_STAR:  emit(OP_MUL); break;
        case TOK_SLASH: emit(OP_DIV); break;
        case TOK_PERCENT: emit(OP_MOD); break;
        case TOK_EQ:    emit(OP_EQ); break;
        case TOK_NEQ:   emit(OP_NEQ); break;
        case TOK_LT:    emit(OP_LT); break;
        case TOK_GT:    emit(OP_GT); break;
        case TOK_LTE:   emit(OP_LTE); break;
        case TOK_GTE:   emit(OP_GTE); break;
        default: return;
    }
}

static void logical_and(Compiler *c, bool can_assign) {
    (void)c; (void)can_assign;
    /* If left is falsy, short-circuit (leave it on stack, skip right). */
    int jf = emit_jump(OP_JUMP_IF_FALSE);
    emit(OP_POP);
    parse_precedence(PREC_AND);
    patch_jump(jf);
}

static void logical_or(Compiler *c, bool can_assign) {
    (void)c; (void)can_assign;
    /* If left is truthy, short-circuit (leave it on stack, skip right). */
    int jt = emit_jump(OP_JUMP_IF_TRUE);
    emit(OP_POP);
    parse_precedence(PREC_OR);
    patch_jump(jt);
}

static void array_literal(Compiler *c, bool can_assign) {
    (void)c; (void)can_assign;
    uint8_t count = 0;
    if (!check(TOK_RBRACKET)) {
        do {
            expression(c);
            if (count == 255) { error("array literal too large"); break; }
            count++;
        } while (match_p(TOK_COMMA));
    }
    consume(TOK_RBRACKET, "expected ']' after array elements");
    emit(OP_ARRAY_NEW); emit(count);
}

static void dict_literal(Compiler *c, bool can_assign) {
    (void)c; (void)can_assign;
    emit(OP_DICT_NEW);
    if (!check(TOK_RBRACE)) {
        do {
            /* Key: either an identifier (treated as string) or a string literal, or any expr */
            bool key_is_ident = (parser.cur.kind == TOK_IDENT);
            if (key_is_ident) {
                advance_p();
                ObjString *ks = vm_make_string(parser.vm, parser.prev.start, parser.prev.length);
                uint16_t kidx = chunk_add_constant(cur_chunk(), nova_obj_val((Obj*)ks));
                emit(OP_CONSTANT); emit_u16(kidx);
            } else {
                expression(c);
            }
            consume(TOK_COLON, "expected ':' between dict key and value");
            expression(c);
            emit(OP_DICT_SET);
        } while (match_p(TOK_COMMA));
    }
    consume(TOK_RBRACE, "expected '}' after dict literal");
}

/* The part after the ':' of a slice: the end index, then ']'. */
static void slice_rest(Compiler *c) {
    if (check(TOK_RBRACKET)) {
        emit(OP_NIL);           /* open end */
    } else {
        expression(c);
    }
    consume(TOK_RBRACKET, "expected ']' after slice");
    emit(OP_SLICE);
}

/* x[i]  x[i] = v  and slices  x[a:b]  x[:b]  x[a:] */
static void subscript(Compiler *c, bool can_assign) {
    (void)c;
    if (match_p(TOK_COLON)) {
        emit(OP_NIL);           /* open start */
        slice_rest(c);
        return;
    }
    expression(c); /* index */
    if (match_p(TOK_COLON)) {
        slice_rest(c);
        return;
    }
    consume(TOK_RBRACKET, "expected ']' after index");
    if (can_assign && match_p(TOK_ASSIGN)) {
        expression(c);
        /* Could be array set or dict set — emit a SET that decides at runtime.
         * For simplicity we keep array-only set and add a separate OP_DICT_SET via
         * a runtime "is_dict" check. To keep the VM simple, emit OP_ARRAY_SET;
         * we extend the VM to detect dicts and call dict_set. */
        emit(OP_ARRAY_SET);
    } else {
        /* Similarly, OP_ARRAY_GET will fall through to dict get at runtime. */
        emit(OP_ARRAY_GET);
    }
}

static void call_args(Compiler *c, uint8_t *arg_count) {
    *arg_count = 0;
    if (!check(TOK_RPAREN)) {
        do {
            expression(c);
            if (*arg_count == 255) { error("too many arguments"); break; }
            (*arg_count)++;
        } while (match_p(TOK_COMMA));
    }
    consume(TOK_RPAREN, "expected ')' after arguments");
}

static void call(Compiler *c, bool can_assign) {
    (void)c; (void)can_assign;
    uint8_t argc;
    call_args(c, &argc);
    emit(OP_CALL); emit(argc);
}

static void dot_access(Compiler *c, bool can_assign) {
    (void)c; (void)can_assign;
    consume(TOK_IDENT, "expected property name after '.'");
    Token prop = parser.prev;
    if (prop.length == 4 && memcmp(prop.start, "push", 4) == 0) {
        consume(TOK_LPAREN, "expected '(' after method name");
        uint8_t argc;
        call_args(c, &argc);
        if (argc != 1) error("push() takes exactly 1 argument");
        emit(OP_ARRAY_PUSH);
    } else if (prop.length == 3 && memcmp(prop.start, "len", 3) == 0) {
        emit(OP_LEN);
    } else if (prop.length == 4 && memcmp(prop.start, "keys", 4) == 0) {
        /* a.keys() for dicts: replace with bi_keys native at runtime via a
         * builtin; for simplicity emit call to 'keys' builtin. */
        /* Push the value already on stack becomes arg to keys().
         * Actually keys() takes dict, returns array. Let's implement as builtin. */
        error("use keys(dict) builtin instead of .keys()");
    } else {
        /* obj.prop becomes obj["prop"] on dicts. Emit constant string key
         * then OP_ARRAY_GET (which handles dicts at runtime). */
        ObjString *ks = vm_make_string(parser.vm, prop.start, prop.length);
        uint16_t idx = chunk_add_constant(cur_chunk(), nova_obj_val((Obj*)ks));
        emit(OP_CONSTANT); emit_u16(idx);
        if (can_assign && match_p(TOK_ASSIGN)) {
            expression(c);
            emit(OP_ARRAY_SET);
        } else {
            emit(OP_ARRAY_GET);
        }
    }
}

static void variable(Compiler *c, bool can_assign) {
    Token name = parser.prev;
    int slot = resolve_local(c, &name);

    /* Look ahead for '=' — assignment. */
    if (can_assign && check(TOK_ASSIGN)) {
        advance_p(); /* consume '=' */
        expression(c);
        if (slot != -1) {
            emit(OP_SET_LOCAL); emit((uint8_t)slot);
        } else {
            uint16_t g = identifier_const(&name);
            emit(OP_SET_GLOBAL); emit_u16(g);
        }
        /* SET leaves the value on the stack (for chained assignment). */
        return;
    }

    if (slot != -1) {
        emit(OP_GET_LOCAL); emit((uint8_t)slot);
    } else {
        uint16_t g = identifier_const(&name);
        emit(OP_GET_GLOBAL); emit_u16(g);
    }
}

/* ---- ParseRule table ---- */

static ParseRule rules[] = {
    [TOK_NUM]     = {number_literal, NULL,  PREC_NONE},
    [TOK_STRING]  = {string_literal, NULL,  PREC_NONE},
    [TOK_IDENT]   = {variable,       NULL,  PREC_NONE},
    [TOK_TRUE]    = {literal,        NULL,  PREC_NONE},
    [TOK_FALSE]   = {literal,        NULL,  PREC_NONE},
    [TOK_NIL]     = {literal,        NULL,  PREC_NONE},
    [TOK_PLUS]    = {NULL,           binary,PREC_TERM},
    [TOK_MINUS]   = {unary,          binary,PREC_TERM},
    [TOK_STAR]    = {NULL,           binary,PREC_FACTOR},
    [TOK_SLASH]   = {NULL,           binary,PREC_FACTOR},
    [TOK_PERCENT] = {NULL,           binary,PREC_FACTOR},
    [TOK_BANG]    = {unary,          NULL,  PREC_NONE},
    [TOK_EQ]      = {NULL,           binary,PREC_EQUALITY},
    [TOK_NEQ]     = {NULL,           binary,PREC_EQUALITY},
    [TOK_LT]      = {NULL,           binary,PREC_COMPARE},
    [TOK_GT]      = {NULL,           binary,PREC_COMPARE},
    [TOK_LTE]     = {NULL,           binary,PREC_COMPARE},
    [TOK_GTE]     = {NULL,           binary,PREC_COMPARE},
    [TOK_AND]     = {NULL,           logical_and, PREC_AND},
    [TOK_OR]      = {NULL,           logical_or,  PREC_OR},
    [TOK_LPAREN]  = {grouping,       call,  PREC_CALL},
    [TOK_RPAREN]  = {NULL,           NULL,  PREC_NONE},
    [TOK_LBRACKET]= {array_literal,  subscript, PREC_CALL},
    [TOK_RBRACKET]= {NULL,           NULL,  PREC_NONE},
    [TOK_DOT]     = {NULL,           dot_access, PREC_CALL},
    /* LBRACE is a dict literal in expression position; blocks are handled in
     * statement parsing where we expect a brace. */
    [TOK_LBRACE]  = {dict_literal,   NULL,  PREC_NONE},
    [TOK_RBRACE]  = {NULL,           NULL,  PREC_NONE},
    /* Tokens that shouldn't appear as expressions */
    [TOK_LET]= {NULL,NULL,PREC_NONE}, [TOK_IF]={NULL,NULL,PREC_NONE},
    [TOK_ELSE]={NULL,NULL,PREC_NONE}, [TOK_WHILE]={NULL,NULL,PREC_NONE},
    [TOK_FOR]={NULL,NULL,PREC_NONE}, [TOK_FN]={NULL,NULL,PREC_NONE},
    [TOK_RETURN]={NULL,NULL,PREC_NONE},
    [TOK_IN]={NULL,NULL,PREC_NONE},
    [TOK_BREAK]={NULL,NULL,PREC_NONE}, [TOK_CONTINUE]={NULL,NULL,PREC_NONE},
    [TOK_TRY]={NULL,NULL,PREC_NONE}, [TOK_CATCH]={NULL,NULL,PREC_NONE},
    [TOK_IMPORT]={NULL,NULL,PREC_NONE},
    [TOK_SEMICOLON]={NULL,NULL,PREC_NONE}, [TOK_COMMA]={NULL,NULL,PREC_NONE},
    [TOK_COLON]={NULL,NULL,PREC_NONE},
    [TOK_ASSIGN]={NULL,NULL,PREC_NONE},
    [TOK_INCREMENT]={NULL,NULL,PREC_NONE},[TOK_DECREMENT]={NULL,NULL,PREC_NONE},
    [TOK_PLUS_ASSIGN]={NULL,NULL,PREC_NONE},[TOK_MINUS_ASSIGN]={NULL,NULL,PREC_NONE},
    [TOK_STAR_ASSIGN]={NULL,NULL,PREC_NONE},[TOK_SLASH_ASSIGN]={NULL,NULL,PREC_NONE},
    [TOK_EOF]={NULL,NULL,PREC_NONE}, [TOK_ERROR]={NULL,NULL,PREC_NONE},
};

static ParseRule *get_rule(TokKind k) { return &rules[k]; }

/* ---------------- Statements ---------------- */

static void synchronize(void) {
    parser.panic = false;
    while (parser.cur.kind != TOK_EOF) {
        if (parser.prev.kind == TOK_SEMICOLON) return;
        switch (parser.cur.kind) {
            case TOK_FN: case TOK_LET: case TOK_FOR: case TOK_IF:
            case TOK_WHILE: case TOK_RETURN: case TOK_TRY:
            case TOK_IMPORT:
                return;
            default: break;
        }
        advance_p();
    }
}

static void expression_statement(void) {
    expression(parser.current);
    consume(TOK_SEMICOLON, "expected ';' after expression");
    emit(OP_POP); /* discard result of expression-statement */
}

static void block(void) {
    while (!check(TOK_RBRACE) && !check(TOK_EOF)) {
        declaration(parser.current);
    }
    consume(TOK_RBRACE, "expected '}' after block");
}

static void block_statement(void) {
    begin_scope();
    block();
    end_scope();
}

static void if_statement(void) {
    consume(TOK_LPAREN, "expected '(' after 'if'");
    expression(parser.current);
    consume(TOK_RPAREN, "expected ')' after condition");
    int then_jf = emit_jump(OP_JUMP_IF_FALSE);
    emit(OP_POP);
    statement(parser.current);
    int else_jump = emit_jump(OP_JUMP);
    patch_jump(then_jf);
    emit(OP_POP);
    if (match_p(TOK_ELSE)) statement(parser.current);
    patch_jump(else_jump);
}

static void add_break(int off) {
    Compiler *c = parser.current;
    if (c->break_count >= c->break_cap) {
        c->break_cap = c->break_cap < 4 ? 4 : c->break_cap * 2;
        c->loop_breaks = (int *)nova_realloc(c->loop_breaks, 0,
                                              c->break_cap * sizeof(int));
    }
    c->loop_breaks[c->break_count++] = off;
}

static void patch_breaks(int target) {
    Compiler *c = parser.current;
    for (int i = 0; i < c->break_count; i++) {
        int off = c->loop_breaks[i];
        int jmp = target - off - 2;
        cur_chunk()->code[off]     = (uint8_t)(jmp & 0xff);
        cur_chunk()->code[off + 1] = (uint8_t)((jmp >> 8) & 0xff);
    }
    c->break_count = 0;
}

static void while_statement(void) {
    Compiler *c = parser.current;
    int prev_loop = c->loop_start;
    int prev_depth = c->loop_scope_depth;
    int prev_breaks = c->break_count;
    int prev_try = c->loop_try_depth;

    int loop_start = (int)cur_chunk()->count;
    c->loop_start = loop_start;
    c->loop_scope_depth = c->scope_depth + 1;
    c->loop_try_depth = c->try_depth;

    consume(TOK_LPAREN, "expected '(' after 'while'");
    expression(c);
    consume(TOK_RPAREN, "expected ')' after condition");

    int exit_jump = emit_jump(OP_JUMP_IF_FALSE);
    emit(OP_POP);
    statement(c);
    emit_loop(loop_start);
    patch_jump(exit_jump);
    emit(OP_POP); /* condition */

    patch_breaks((int)cur_chunk()->count);

    c->loop_start = prev_loop;
    c->loop_scope_depth = prev_depth;
    c->break_count = prev_breaks;
    c->loop_try_depth = prev_try;
}

static void for_cstyle(Compiler *c) {
    /* for (init; cond; step) body */
    begin_scope();
    consume(TOK_LPAREN, "expected '(' after 'for'");
    /* init */
    if (match_p(TOK_SEMICOLON)) {
        /* no init */
    } else if (match_p(TOK_LET)) {
        consume(TOK_IDENT, "expected variable name");
        uint16_t g = declare_define_variable();
        if (match_p(TOK_ASSIGN)) {
            expression(c);
        } else {
            emit(OP_NIL);   /* the local needs a stack slot */
        }
        define_variable(g);
        consume(TOK_SEMICOLON, "expected ';' after for init");
    } else {
        expression_statement();
    }
    int prev_loop = c->loop_start;
    int prev_depth = c->loop_scope_depth;
    int prev_breaks = c->break_count;
    int prev_try = c->loop_try_depth;

    int loop_start = (int)cur_chunk()->count;
    c->loop_start = loop_start;
    c->loop_scope_depth = c->scope_depth + 1;
    c->loop_try_depth = c->try_depth;

    /* condition */
    int exit_jump = -1;
    if (!match_p(TOK_SEMICOLON)) {
        expression(c);
        consume(TOK_SEMICOLON, "expected ';' after for condition");
        exit_jump = emit_jump(OP_JUMP_IF_FALSE);
        emit(OP_POP);
    }
    /* step */
    if (!check(TOK_RPAREN)) {
        int body_jump = emit_jump(OP_JUMP);
        int step_start = (int)cur_chunk()->count;
        expression(c);
        emit(OP_POP);
        consume(TOK_RPAREN, "expected ')' after for clauses");
        emit_loop(loop_start);
        loop_start = step_start;
        c->loop_start = step_start;  /* update continue target */
        patch_jump(body_jump);
    } else {
        consume(TOK_RPAREN, "expected ')' after for clauses");
    }

    statement(c);
    emit_loop(loop_start);
    if (exit_jump != -1) {
        patch_jump(exit_jump);
        emit(OP_POP);
    }
    patch_breaks((int)cur_chunk()->count);

    end_scope();
    c->loop_start = prev_loop;
    c->loop_scope_depth = prev_depth;
    c->break_count = prev_breaks;
    c->loop_try_depth = prev_try;
}

/* for-in: for (let x in iterable) body
 * We desugar this by calling keys() and an index counter.
 */
static void for_in_statement(Compiler *c) {
    begin_scope();
    consume(TOK_LPAREN, "expected '(' after 'for'");
    consume(TOK_LET, "expected 'let' in for-in");
    consume(TOK_IDENT, "expected loop variable name");
    Token var_tok = parser.prev;

    /* We'll generate:
     *   let __iter = keys(<iterable>);
     *   let __i = 0;
     *   while (__i < len(__iter)) {
     *     let var = __iter[__i];
     *     <body>
     *     __i = __i + 1;
     *   }
     * The variable names __iter/__i are mangled to avoid collisions.
     */
    /* The iterable expression follows 'in' */
    consume(TOK_IN, "expected 'in' in for-in loop");
    expression(c); /* iterable is on stack */
    /* Now call keys() on it. We can emit a call to 'keys' global. */
    /* Emit OP_GET_GLOBAL for "keys", DUP top (iterable), call keys(iterable). */
    /* But expression already consumed iterable; let's do this differently:
     * Emit OP_GET_GLOBAL "keys" now, SWAP with iterable, call.
     * Simpler: push the iterable into a temp local, then get keys. */

    /* Easier: emit as if written: */
    /* The iterable is already compiled above (on stack). We'll bind it to a
     * synthetic local "__arr", then emit the while loop. */
    (void)var_tok;
    /* Reserve two synthetic local slots. For simplicity, define them via
     * declare_local/define_local with generated names. Since scope_depth is
     * 1 (we called begin_scope()), these are locals. */

    /* We don't actually have a way to create a Token for "__iter" easily —
     * instead, let's emit the loop purely on the stack without locals by
     * using stack gymnastics. To keep this simple, I'll just emit the while
     * using indices directly via range(): tell user to write
     *   for (let i in range(0, n)) { ... use a[i] ... }
     * Since for-in requires more compiler complexity, let me do a simpler
     * version: require iterable is an array, and use the range-style pattern. */

    /* SIMPLE for-in: expect iterable that supports len() and [] indexing. */
    /* Save state for break/continue */
    int prev_loop = c->loop_start;
    int prev_depth = c->loop_scope_depth;
    int prev_breaks = c->break_count;

    /* Stack at this point: iterable. Duplicate it, then use. */
    emit(OP_DUP);
    /* declare loop variable */
    declare_local();
    /* also declare __i */
    /* Instead of synthetic locals, we'll keep iterable on the stack
     * throughout the loop. This is getting complex, so let's instead
     * use a simpler pattern: for (let k in obj) { ... uses k ... }. */

    /* Fallback: simplest working for-in is "for (let i in array)" where array
     * is pushed and iterated with an index counter local. */

    /* Emit local var slot for index */
    /* We need a local for the iter and the counter. But the parser currently
     * only adds locals via let-declarations. Let's just push a 'let __i = 0'
     * by manually adding the local. */
    /* Since the token machinery is tricky, do this: emit OP_NIL, pop it
     * into a new local by duplicating the begin_scope local mechanism. */
    /* for-in is a TODO; error out gracefully. */
    error("for-in loops are not implemented yet; use C-style for(init;cond;step) or while()");
    /* Skip until closing paren and body to not crash. */
    int depth = 1;
    while (depth > 0 && parser.cur.kind != TOK_EOF) {
        advance_p();
        if (parser.prev.kind == TOK_LPAREN) depth++;
        else if (parser.prev.kind == TOK_RPAREN) depth--;
    }
    statement(c);
    end_scope();
    c->loop_start = prev_loop;
    c->loop_scope_depth = prev_depth;
    c->break_count = prev_breaks;
}

static void for_statement(void) {
    Compiler *c = parser.current;
    /* Peek ahead: after '(', if we see 'let IDENT in', it's a for-in loop.
     * We need at least two tokens of lookahead. Simpler: try to match TOK_LET
     * after '(', then check if after the ident we see 'in'. But the token
     * stream is harder to backtrack. Use a flag: check if after '(', the
     * next two tokens (after optional 'let') produce an IDENT followed by IN.
     */
    if (parser.cur.kind == TOK_LPAREN) {
        /* Peek: save parser state, scan ahead. */
        Token saved_cur = parser.cur;
        const char *saved_p = parser.lex.cur;
        int saved_line = parser.lex.line;
        /* Advance past '(' */
        advance_p();
        bool is_forin = false;
        if (match_p(TOK_LET) && parser.cur.kind == TOK_IDENT) {
            advance_p(); /* consume ident */
            if (check(TOK_IN)) is_forin = true;
        }
        /* Restore lexer state */
        parser.cur = saved_cur;
        parser.lex.cur = saved_p;
        parser.lex.line = saved_line;
        if (is_forin) { for_in_statement(c); return; }
    }
    for_cstyle(c);
}

static void return_statement(void) {
    if (parser.current->fntype == FN_SCRIPT) {
        error("cannot return from top-level");
    }
    if (match_p(TOK_SEMICOLON)) {
        emit(OP_RETURN_0);
    } else {
        expression(parser.current);
        consume(TOK_SEMICOLON, "expected ';' after return value");
        emit(OP_RETURN_1);
    }
}

/* Leave the loop body (break/continue): pop the locals declared inside it
 * and close any try blocks that were opened inside it.
 *
 * Only locals at depths >= loop_scope_depth are popped: for while-loops the
 * body block opens a scope at loop_scope_depth; for for-loops the init-scope
 * is one level shallower and must NOT be popped (end_scope after the loop
 * handles it). */
static void leave_loop_body(Compiler *c) {
    int npops = 0;
    for (int i = c->local_count - 1; i >= 0; i--) {
        if (c->locals[i].depth >= c->loop_scope_depth) {
            npops++;
        } else {
            break;
        }
    }
    for (int i = 0; i < npops; i++) emit(OP_POP);

    /* A handler pushed by a try inside the loop would otherwise stay on the
     * VM's handler stack and could catch an error raised long after the loop. */
    int nhandlers = c->try_depth - c->loop_try_depth;
    for (int i = 0; i < nhandlers; i++) emit(OP_POP_HANDLER);
}

static void break_statement(void) {
    if (parser.current->loop_start == -1) error("'break' outside loop");
    consume(TOK_SEMICOLON, "expected ';' after break");
    Compiler *c = parser.current;
    leave_loop_body(c);
    int jmp = emit_jump(OP_JUMP);
    add_break(jmp);
}

static void continue_statement(void) {
    if (parser.current->loop_start == -1) error("'continue' outside loop");
    consume(TOK_SEMICOLON, "expected ';' after continue");
    Compiler *c = parser.current;
    leave_loop_body(c);
    emit_loop(c->loop_start);
}

static void import_statement(void);

/* try { body } catch (errVar) { handler }
 *
 * Compiles to:
 *   OP_PUSH_HANDLER <catch-offset>     ; pushes handler
 *   <body block>
 *   OP_POP_HANDLER                     ; no error occurred
 *   OP_JUMP <end>
 * catch:
 *   OP_SET_LOCAL <errSlot>  (err var)
 *   <handler block>
 * end:
 */
static void try_statement(void) {
    Compiler *c = parser.current;
    consume(TOK_LBRACE, "expected '{' after 'try'");

    int catch_jump_pos = emit_jump(OP_PUSH_HANDLER);
    /* emit_jump emits op + u16 and returns the u16's position.
     * We repurpose it here because the operand is a forward offset
     * just like OP_JUMP. */
    c->try_depth++;

    /* Try body is a block. We don't use block_statement() directly
     * because we need to emit the block then add catch after. */
    begin_scope();
    block(); /* consumes closing '}' */
    end_scope();

    emit(OP_POP_HANDLER);
    c->try_depth--;
    int end_jump = emit_jump(OP_JUMP);

    /* Patch catch offset to point here. */
    patch_jump(catch_jump_pos);

    /* Parse 'catch (err)' */
    consume(TOK_CATCH, "expected 'catch' after try block");
    consume(TOK_LPAREN, "expected '(' after 'catch'");
    consume(TOK_IDENT, "expected error variable name");
    Token err_name = parser.prev;

    /* Declare the error variable as a local. */
    begin_scope();
    add_local(err_name);
    mark_local_initialized();
    int err_slot = c->local_count - 1;
    consume(TOK_RPAREN, "expected ')' after catch variable");

    /* The OP_PUSH_HANDLER jumped to here, with error string on top
     * occupying exactly the new local's slot. Just set-local to confirm
     * the binding and leave the value on the stack (it IS the local;
     * end_scope will pop it later). */
    emit(OP_SET_LOCAL); emit((uint8_t)err_slot);
    /* DO NOT pop — the error value must live in the slot for the catch body. */

    /* Catch body */
    consume(TOK_LBRACE, "expected '{' before catch body");
    begin_scope();
    block();
    end_scope();
    end_scope(); /* close error variable scope */

    patch_jump(end_jump);
}

static void statement(Compiler *c) {
    (void)c;
    if (match_p(TOK_IF)) if_statement();
    else if (match_p(TOK_WHILE)) while_statement();
    else if (match_p(TOK_FOR)) for_statement();
    else if (match_p(TOK_TRY)) try_statement();
    else if (match_p(TOK_RETURN)) return_statement();
    else if (match_p(TOK_BREAK)) break_statement();
    else if (match_p(TOK_CONTINUE)) continue_statement();
    else if (match_p(TOK_LBRACE)) block_statement();
    else if (match_p(TOK_IMPORT)) import_statement();
    else expression_statement();

    if (parser.panic) synchronize();
}

/* ---------------- Declarations ---------------- */

static void fn_declaration(void);
static void let_declaration(void) {
    consume(TOK_IDENT, "expected variable name");
    uint16_t global = declare_define_variable();
    if (match_p(TOK_ASSIGN)) {
        expression(parser.current);
    } else {
        emit(OP_NIL);
    }
    consume(TOK_SEMICOLON, "expected ';' after variable declaration");
    define_variable(global);
}

static void fn_body(Compiler *fn_c, const char *name) {
    (void)name;
    consume(TOK_LPAREN, "expected '(' after function name");
    uint8_t arity = 0;
    if (!check(TOK_RPAREN)) {
        do {
            consume(TOK_IDENT, "expected parameter name");
            declare_local();
            mark_local_initialized();
            arity++;
        } while (match_p(TOK_COMMA));
    }
    consume(TOK_RPAREN, "expected ')' after parameters");
    consume(TOK_LBRACE, "expected '{' before function body");
    fn_c->fn->arity = arity;
    block(); /* body is already a block; no extra scope needed */
}

static void fn_declaration(void) {
    /* fn is already consumed. */
    consume(TOK_IDENT, "expected function name");
    Token name_tok = parser.prev;
    bool global = in_global_scope();
    uint16_t gname = 0;
    if (global) {
        gname = identifier_const(&name_tok);
        /* Define eagerly (for recursion). */
        emit(OP_NIL);
        emit(OP_DEF_GLOBAL); emit_u16(gname);
    }

    Compiler fn_c;
    char *nm = nova_strndup(name_tok.start, name_tok.length);
    compiler_init(&fn_c, parser.current, FN_FUNCTION, nm);
    fn_body(&fn_c, nm);
    ObjFunction *fn = compiler_end();
    /* The function is not reachable from the enclosing function yet, so it
     * is rooted until it is in the enclosing chunk's constant pool. */
    gc_root_push(parser.vm, (Obj *)fn);
    uint16_t cidx = chunk_add_constant(cur_chunk(), nova_obj_val((Obj *)fn));
    gc_root_pop(parser.vm);
    emit(OP_CONSTANT); emit_u16(cidx);
    if (global) {
        emit(OP_SET_GLOBAL); emit_u16(gname);
        emit(OP_POP);
    } else {
        /* The function value is on top of the stack and that IS the local's
         * slot. It is declared only now, after the body was compiled, so the
         * body cannot refer to itself as a local: a local function that needs
         * recursion has to go through a global of the same name. */
        add_local(name_tok);
        mark_local_initialized();
    }
    free(nm);
}

static void import_statement(void) {
    /* import "name" ; */
    consume(TOK_STRING, "expected string after 'import'");
    Token str = parser.prev;
    /* Reuse string constants, but emit a special import op: */
    char *buf = (char *)nova_alloc(str.length - 1);
    int bi = 0;
    for (int i = 1; i < str.length - 1; i++) {
        char ch = str.start[i];
        if (ch == '\\' && i + 1 < str.length - 1) {
            char nx = str.start[++i];
            switch (nx) {
                case 'n': buf[bi++]='\n'; break;
                case 't': buf[bi++]='\t'; break;
                default:  buf[bi++] = nx; break;
            }
        } else buf[bi++] = ch;
    }
    ObjString *s = vm_make_string(parser.vm, buf, (size_t)bi);
    free(buf);
    uint16_t idx = chunk_add_constant(cur_chunk(), nova_obj_val((Obj *)s));
    emit(OP_IMPORT); emit_u16(idx);
    emit(OP_POP); /* discard the nil return from the module chunk */
    consume(TOK_SEMICOLON, "expected ';' after import");
}

static void declaration(Compiler *c) {
    /* Safe point for the garbage collector: between two statements every
     * live object is reachable from the function that is being compiled
     * (its constant pool) or from the enclosing functions. */
    gc_maybe_collect(parser.vm);
    if (match_p(TOK_LET)) let_declaration();
    else if (match_p(TOK_FN)) fn_declaration();
    else statement(c);
}

/* ---------------- Public API ---------------- */

int nova_compile_errors(void) { return parser.had_error ? 1 : 0; }

ObjFunction *nova_compile(NovaVM *vm, const char *file, const char *src) {
    lexer_init(&parser.lex, file, src);
    parser.vm = vm;
    parser.source = src;
    parser.had_error = false;
    parser.panic = false;
    parser.compiling = true;

    Compiler top;
    compiler_init(&top, NULL, FN_SCRIPT, "__main__");

    advance_p(); /* prime cur */
    while (!match_p(TOK_EOF)) {
        declaration(&top);
    }
    ObjFunction *fn = compiler_end();
    parser.compiling = false;
    if (parser.had_error) return NULL;
    /* The script function is not reachable from the VM yet. It stays rooted
     * until the caller puts it on the VM stack. */
    gc_root_push(vm, (Obj *)fn);
    return fn;
}

/* ---- Garbage collector hook ---- */

/* The functions that are still being compiled are only reachable from the
 * compiler's own chain, so the collector asks for them here. */
void compiler_gc_mark(NovaVM *vm) {
    if (!parser.compiling) return;
    for (Compiler *c = parser.current; c; c = c->enclosing)
        gc_mark_obj(vm, (Obj *)c->fn);
}
