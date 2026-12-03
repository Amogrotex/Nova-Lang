/* diag.h - Pretty, colored diagnostics (syntax-highlighted error output). */
#ifndef NOVA_DIAG_H
#define NOVA_DIAG_H

#include "nova.h"

/* Print a nicely formatted error message showing the offending line
 * with a caret pointing at the column. Colors are used if output is a TTY. */
void diag_show_source(const char *file, int line, int col, const char *source,
                      int highlight_start, int highlight_len,
                      const char *severity, const char *color_code,
                      const char *message);

/* Terminal color codes (empty if not a TTY). */
extern const char *C_RED, *C_GREEN, *C_YELLOW, *C_BLUE, *C_MAGENTA, *C_CYAN;
extern const char *C_BOLD, *C_DIM, *C_RESET;
extern bool use_colors;

void diag_init_colors(void); /* call at startup; detects TTY */

/* Simple syntax highlighter: tokenize and print a line with colors. */
void diag_print_highlighted_line(const char *src_start, const char *src_end);

#endif
