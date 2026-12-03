/* lexer.h - Nova lexer: source -> tokens */
#ifndef NOVA_LEXER_H
#define NOVA_LEXER_H

#include "nova.h"

typedef enum {
    /* Literals */
    TOK_NUM, TOK_IDENT, TOK_STRING,
    TOK_TRUE, TOK_FALSE, TOK_NIL,
    /* Keywords */
    TOK_LET, TOK_IF, TOK_ELSE, TOK_WHILE, TOK_FOR, TOK_FN,
    TOK_RETURN, TOK_PRINT, TOK_AND, TOK_OR, TOK_IN, TOK_BREAK, TOK_CONTINUE,
    TOK_TRY, TOK_CATCH,
    /* Operators (single-char) */
    TOK_PLUS, TOK_MINUS, TOK_STAR, TOK_SLASH, TOK_PERCENT,
    TOK_ASSIGN, TOK_BANG,
    TOK_LT, TOK_GT,
    TOK_DOT, TOK_COMMA, TOK_SEMICOLON, TOK_COLON,
    TOK_LPAREN, TOK_RPAREN, TOK_LBRACKET, TOK_RBRACKET, TOK_LBRACE, TOK_RBRACE,
    /* Operators (multi-char) */
    TOK_EQ, TOK_NEQ, TOK_LTE, TOK_GTE,
    TOK_PLUS_ASSIGN, TOK_MINUS_ASSIGN, TOK_STAR_ASSIGN, TOK_SLASH_ASSIGN,
    TOK_INCREMENT, TOK_DECREMENT,
    /* Special */
    TOK_IMPORT,
    TOK_EOF, TOK_ERROR
} TokKind;

typedef struct {
    TokKind kind;
    const char *start;   /* pointer into source */
    int length;
    int line;
    int col;             /* 1-based column on line */
    double num;          /* if TOK_NUM */
} Token;

typedef struct {
    const char *src;
    const char *start;
    const char *cur;
    int line;
    const char *file;
} Lexer;

void  lexer_init(Lexer *l, const char *file, const char *src);
Token lexer_next(Lexer *l);

const char *tok_kind_name(TokKind k);  /* for debug/error messages */

#endif /* NOVA_LEXER_H */
