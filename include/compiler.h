/* compiler.h - Single-pass recursive-descent parser + bytecode emitter. */
#ifndef NOVA_COMPILER_H
#define NOVA_COMPILER_H

#include "nova.h"
#include "lexer.h"
#include "chunk.h"
#include "value.h"

/* Compile source text into a function (the script's body).
 * Returns NULL on compile error (error messages are printed). */
ObjFunction *nova_compile(NovaVM *vm, const char *file, const char *src);

/* After compilation: how many compile errors occurred? */
int nova_compile_errors(void);

/* Get the column of parser.cur for diagnostics. */
int compiler_cur_col(void);
int compiler_prev_col(void);
const char *compiler_source(void);

#endif /* NOVA_COMPILER_H */
