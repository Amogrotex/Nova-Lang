/*
 * nova.h - Core types, constants, and shared declarations for Nova.
 *
 * Nova is a C-style imperative language with a bytecode VM.
 *
 * File layout:
 *   nova.h     - this file
 *   value.h/c  - tagged values (num, bool, nil, string, array, fn)
 *   lexer.h/c  - source text -> tokens
 *   parser.h/c - tokens -> AST
 *   compiler.h/c - AST -> bytecode chunks
 *   vm.h/c     - bytecode interpreter
 *   builtin.h/c - built-in functions (print, len, input, str, ...)
 *   niv.h/c    - package manager CLI
 *   main.c     - entry point, REPL, file runner
 */
#ifndef NOVA_H
#define NOVA_H

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>

#define NOVA_VERSION "0.2.0"

/* Forward-declared so all modules can pass them around. */
typedef struct NovaVM NovaVM;
/* Chunk is declared in chunk.h (included where needed). */

/* Error reporting used throughout. */
void nova_error(const char *file, int line, const char *fmt, ...);
void nova_warn(const char *fmt, ...);

/* Safe allocation helpers (never return NULL). */
void *nova_alloc(size_t size);
void *nova_realloc(void *ptr, size_t old_sz, size_t new_sz);
char *nova_strdup(const char *s);
char *nova_strndup(const char *s, size_t n);

/* Total bytes handed out by nova_alloc/nova_realloc so far. The garbage
 * collector uses it to decide when to collect. */
size_t nova_alloc_total(void);

#endif /* NOVA_H */
