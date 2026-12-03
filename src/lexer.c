/* lexer.c - Nova tokenizer */
#include "lexer.h"

void lexer_init(Lexer *l, const char *file, const char *src) {
    l->src = src;
    l->start = src;
    l->cur = src;
    l->line = 1;
    l->file = file;
}

static bool at_end(Lexer *l) { return *l->cur == '\0'; }
static char peek(Lexer *l) { return *l->cur; }
static char peek_next(Lexer *l) { return at_end(l) ? '\0' : l->cur[1]; }

static char advance(Lexer *l) {
    char c = *l->cur++;
    if (c == '\n') l->line++;
    return c;
}

static bool match(Lexer *l, char c) {
    if (at_end(l) || *l->cur != c) return false;
    l->cur++;
    return true;
}

/* 1-based column of a source position. */
static int col_of(Lexer *l, const char *p) {
    const char *s = p;
    while (s > l->src && *(s - 1) != '\n') s--;
    return (int)(p - s) + 1;
}

/* 1-based line of a source position. */
static int line_of(Lexer *l, const char *p) {
    int line = 1;
    for (const char *q = l->src; q < p; q++) if (*q == '\n') line++;
    return line;
}

static Token make_tok(Lexer *l, TokKind k) {
    Token t;
    t.kind = k;
    t.start = l->start;
    t.length = (int)(l->cur - l->start);
    t.line = l->line;
    t.col = col_of(l, l->start);
    t.num = 0;
    return t;
}

/* A lexer error, reported at the source position that caused it. */
static Token err_tok(Lexer *l, const char *pos, const char *msg) {
    Token t;
    t.kind = TOK_ERROR;
    t.start = msg;
    t.length = (int)strlen(msg);
    t.line = line_of(l, pos);
    t.col = col_of(l, pos);
    t.num = 0;
    return t;
}

/* Returns false when a block comment is never closed; *open then points at
   the slash-star that opened it. */
static bool skip_whitespace_and_comments(Lexer *l, const char **open) {
    while (!at_end(l)) {
        char c = peek(l);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance(l);
        } else if (c == '/' && peek_next(l) == '/') {
            while (!at_end(l) && peek(l) != '\n') advance(l);
        } else if (c == '/' && peek_next(l) == '*') {
            *open = l->cur;
            advance(l); advance(l);
            while (!at_end(l) && !(peek(l) == '*' && peek_next(l) == '/')) {
                advance(l);
            }
            if (at_end(l)) return false;
            advance(l); advance(l);
        } else {
            break;
        }
    }
    return true;
}

static bool is_ident_start(char c) { return isalpha((unsigned char)c) || c == '_'; }
static bool is_ident_cont(char c)  { return isalnum((unsigned char)c) || c == '_'; }

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

static Token number(Lexer *l) {
    while (is_digit(peek(l))) advance(l);
    if (peek(l) == '.' && is_digit(peek_next(l))) {
        advance(l);
        while (is_digit(peek(l))) advance(l);
    }
    Token t = make_tok(l, TOK_NUM);
    char buf[64];
    int n = t.length < (int)sizeof(buf)-1 ? t.length : (int)sizeof(buf)-1;
    memcpy(buf, t.start, n); buf[n] = '\0';
    t.num = strtod(buf, NULL);
    return t;
}

static Token string(Lexer *l) {
    /* opening quote already consumed */
    while (!at_end(l) && peek(l) != '"') {
        if (peek(l) == '\\' && !at_end(l)) advance(l); /* skip escape */
        advance(l);
    }
    if (at_end(l)) return err_tok(l, l->start, "unterminated string");
    advance(l); /* closing quote */
    return make_tok(l, TOK_STRING);
}

/* Keyword table. */
typedef struct { const char *word; TokKind k; } Kw;
static const Kw keywords[] = {
    {"let", TOK_LET}, {"if", TOK_IF}, {"else", TOK_ELSE},
    {"while", TOK_WHILE}, {"for", TOK_FOR}, {"fn", TOK_FN},
    {"return", TOK_RETURN},
    {"and", TOK_AND}, {"or", TOK_OR}, {"in", TOK_IN},
    {"true", TOK_TRUE}, {"false", TOK_FALSE}, {"nil", TOK_NIL},
    {"break", TOK_BREAK}, {"continue", TOK_CONTINUE},
    {"try", TOK_TRY}, {"catch", TOK_CATCH},
    {"import", TOK_IMPORT},
    {NULL, TOK_ERROR}
};

static TokKind ident_kind(Lexer *l, int len) {
    for (const Kw *kw = keywords; kw->word; kw++) {
        if ((int)strlen(kw->word) == len &&
            memcmp(l->start, kw->word, len) == 0) return kw->k;
    }
    return TOK_IDENT;
}

static Token ident(Lexer *l) {
    while (is_ident_cont(peek(l))) advance(l);
    int len = (int)(l->cur - l->start);
    return make_tok(l, ident_kind(l, len));
}

Token lexer_next(Lexer *l) {
    const char *open = NULL;
    if (!skip_whitespace_and_comments(l, &open)) return err_tok(l, open, "unterminated comment");
    l->start = l->cur;
    if (at_end(l)) return make_tok(l, TOK_EOF);

    char c = advance(l);

    if (is_ident_start(c)) return ident(l);
    if (is_digit(c)) return number(l);

    switch (c) {
        case '"': return string(l);
        case '(': return make_tok(l, TOK_LPAREN);
        case ')': return make_tok(l, TOK_RPAREN);
        case '[': return make_tok(l, TOK_LBRACKET);
        case ']': return make_tok(l, TOK_RBRACKET);
        case '{': return make_tok(l, TOK_LBRACE);
        case '}': return make_tok(l, TOK_RBRACE);
        case ',': return make_tok(l, TOK_COMMA);
        case ';': return make_tok(l, TOK_SEMICOLON);
        case ':': return make_tok(l, TOK_COLON);
        case '.': return make_tok(l, TOK_DOT);
        case '+':
            if (match(l, '=')) return make_tok(l, TOK_PLUS_ASSIGN);
            if (match(l, '+')) return make_tok(l, TOK_INCREMENT);
            return make_tok(l, TOK_PLUS);
        case '-':
            if (match(l, '=')) return make_tok(l, TOK_MINUS_ASSIGN);
            if (match(l, '-')) return make_tok(l, TOK_DECREMENT);
            return make_tok(l, TOK_MINUS);
        case '*':
            if (match(l, '=')) return make_tok(l, TOK_STAR_ASSIGN);
            return make_tok(l, TOK_STAR);
        case '/':
            if (match(l, '=')) return make_tok(l, TOK_SLASH_ASSIGN);
            return make_tok(l, TOK_SLASH);
        case '%': return make_tok(l, TOK_PERCENT);
        case '=': return make_tok(l, match(l, '=') ? TOK_EQ : TOK_ASSIGN);
        case '!': return make_tok(l, match(l, '=') ? TOK_NEQ : TOK_BANG);
        case '<': return make_tok(l, match(l, '=') ? TOK_LTE : TOK_LT);
        case '>': return make_tok(l, match(l, '=') ? TOK_GTE : TOK_GT);
    }
    return err_tok(l, l->start, "unexpected character");
}

const char *tok_kind_name(TokKind k) {
    switch (k) {
        case TOK_NUM: return "number";
        case TOK_IDENT: return "identifier";
        case TOK_STRING: return "string";
        case TOK_TRUE: return "true";
        case TOK_FALSE: return "false";
        case TOK_NIL: return "nil";
        case TOK_LET: return "let";
        case TOK_IF: return "if";
        case TOK_ELSE: return "else";
        case TOK_WHILE: return "while";
        case TOK_FOR: return "for";
        case TOK_FN: return "fn";
        case TOK_RETURN: return "return";
        case TOK_PRINT: return "print";
        case TOK_AND: return "and";
        case TOK_OR: return "or";
        case TOK_IN: return "in";
        case TOK_BREAK: return "break";
        case TOK_CONTINUE: return "continue";
        case TOK_TRY: return "try";
        case TOK_CATCH: return "catch";
        case TOK_IMPORT: return "import";
        case TOK_PLUS: return "+";
        case TOK_MINUS: return "-";
        case TOK_STAR: return "*";
        case TOK_SLASH: return "/";
        case TOK_PERCENT: return "%";
        case TOK_ASSIGN: return "=";
        case TOK_BANG: return "!";
        case TOK_LT: return "<";
        case TOK_GT: return ">";
        case TOK_DOT: return ".";
        case TOK_COMMA: return ",";
        case TOK_SEMICOLON: return ";";
        case TOK_COLON: return ":";
        case TOK_LPAREN: return "(";
        case TOK_RPAREN: return ")";
        case TOK_LBRACKET: return "[";
        case TOK_RBRACKET: return "]";
        case TOK_LBRACE: return "{";
        case TOK_RBRACE: return "}";
        case TOK_EQ: return "==";
        case TOK_NEQ: return "!=";
        case TOK_LTE: return "<=";
        case TOK_GTE: return ">=";
        case TOK_PLUS_ASSIGN: return "+=";
        case TOK_MINUS_ASSIGN: return "-=";
        case TOK_STAR_ASSIGN: return "*=";
        case TOK_SLASH_ASSIGN: return "/=";
        case TOK_INCREMENT: return "++";
        case TOK_DECREMENT: return "--";
        case TOK_EOF: return "end of file";
        case TOK_ERROR: return "error";
    }
    return "?";
}
