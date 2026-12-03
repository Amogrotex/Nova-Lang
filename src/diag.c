/* diag.c - Pretty colored diagnostics */
#include "diag.h"
#include "lexer.h"
#include <unistd.h>

const char *C_RED, *C_GREEN, *C_YELLOW, *C_BLUE, *C_MAGENTA, *C_CYAN;
const char *C_BOLD, *C_DIM, *C_RESET;
bool use_colors = false;

void diag_init_colors(void) {
    use_colors = isatty(STDERR_FILENO) && isatty(STDOUT_FILENO);
    if (use_colors) {
        C_RED     = "\033[91m";
        C_GREEN   = "\033[92m";
        C_YELLOW  = "\033[93m";
        C_BLUE    = "\033[94m";
        C_MAGENTA = "\033[95m";
        C_CYAN    = "\033[96m";
        C_BOLD    = "\033[1m";
        C_DIM     = "\033[2m";
        C_RESET   = "\033[0m";
    } else {
        C_RED = C_GREEN = C_YELLOW = C_BLUE = C_MAGENTA = C_CYAN = "";
        C_BOLD = C_DIM = C_RESET = "";
    }
}

/* Print one source line, syntax-highlighted. */
void diag_print_highlighted_line(const char *src_start, const char *src_end) {
    /* Quick-and-dirty syntax highlighting using a mini lexer. */
    const char *p = src_start;
    while (p < src_end) {
        char c = *p;
        /* Newline */
        if (c == '\n' || c == '\r') break;

        /* Whitespace */
        if (c == ' ' || c == '\t') { fputc(c, stderr); p++; continue; }

        /* Comments // ... */
        if (c == '/' && p+1 < src_end && p[1] == '/') {
            fputs(C_DIM, stderr);
            while (p < src_end && *p != '\n') { fputc(*p, stderr); p++; }
            fputs(C_RESET, stderr);
            continue;
        }

        /* Numbers */
        if (isdigit((unsigned char)c)) {
            fputs(C_MAGENTA, stderr);
            while (p < src_end && (isdigit((unsigned char)*p) || *p == '.')) {
                fputc(*p, stderr); p++;
            }
            fputs(C_RESET, stderr);
            continue;
        }

        /* Strings */
        if (c == '"') {
            fputs(C_GREEN, stderr);
            fputc(*p++, stderr);
            while (p < src_end && *p != '"' && *p != '\n') {
                if (*p == '\\' && p+1 < src_end) { fputc(*p++, stderr); }
                fputc(*p++, stderr);
            }
            if (p < src_end) fputc(*p++, stderr);
            fputs(C_RESET, stderr);
            continue;
        }

        /* Identifiers / keywords */
        if (isalpha((unsigned char)c) || c == '_') {
            const char *wstart = p;
            while (p < src_end && (isalnum((unsigned char)*p) || *p == '_')) p++;
            size_t wlen = p - wstart;

            /* Check keyword list (subset) */
            static const char *const keywords[] = {
                "let","if","else","while","for","fn","return","true","false",
                "nil","and","or","in","break","continue","import","print", NULL
            };
            bool is_kw = false;
            for (const char *const *k = keywords; *k; k++) {
                if (strlen(*k) == wlen && memcmp(wstart, *k, wlen) == 0) {
                    is_kw = true; break;
                }
            }
            if (is_kw) { fputs(C_CYAN, stderr); fputs(C_BOLD, stderr); }
            else if (wlen > 0 && !(wstart[0] >= 'A' && wstart[0] <= 'Z')) {
                /* normal ident - default color */
            }
            fwrite(wstart, 1, wlen, stderr);
            if (is_kw) fputs(C_RESET, stderr);
            continue;
        }

        /* Punctuation/operators */
        if (strchr("(){}[];,:.", c)) {
            fputc(c, stderr); p++; continue;
        }
        if (strchr("=+-*/%<>!&|", c)) {
            fputs(C_YELLOW, stderr);
            while (p < src_end && strchr("=+-*/%<>!&|", *p)) { fputc(*p, stderr); p++; }
            fputs(C_RESET, stderr);
            continue;
        }

        fputc(c, stderr);
        p++;
    }
}

/* Given the full source and a line number, return pointer to start of line and end. */
static const char *find_line(const char *src, int target_line, const char **out_end) {
    int line = 1;
    const char *p = src;
    const char *start = src;
    while (*p) {
        if (line == target_line) {
            const char *e = p;
            while (*e && *e != '\n') e++;
            *out_end = e;
            return start;
        }
        if (*p == '\n') { line++; start = p+1; }
        p++;
    }
    /* fallback: last line */
    if (line == target_line) { *out_end = p; return start; }
    *out_end = start;
    return start;
}

void diag_show_source(const char *file, int line, int col, const char *source,
                      int hl_start, int hl_len,
                      const char *severity, const char *color_code,
                      const char *message) {
    const char *line_end;
    const char *line_start = find_line(source, line, &line_end);
    size_t line_len = line_end - line_start;

    /* Header: file:line: severity: message */
    fprintf(stderr, "%s%s%s%s:%d: %s%s:%s %s\n",
            C_BOLD, file ? file : "<input>", C_RESET,
            C_BOLD, line,
            color_code, severity, C_RESET,
            message);

    /* Line number gutter */
    fprintf(stderr, " %s%4d |%s ", C_BLUE, line, C_RESET);
    diag_print_highlighted_line(line_start, line_end);
    fputc('\n', stderr);

    /* Gutter + caret */
    fprintf(stderr, "      | ");
    int caret_col = col - 1;
    if (hl_start >= 0) {
        for (int i = 0; i < hl_start; i++) fputc(' ', stderr);
        fprintf(stderr, "%s", color_code);
        int w = hl_len > 0 ? hl_len : 1;
        for (int i = 0; i < w; i++) fputc('^', stderr);
        fprintf(stderr, "%s\n", C_RESET);
    } else {
        for (int i = 0; i < caret_col; i++) fputc(' ', stderr);
        fprintf(stderr, "%s^%s\n", color_code, C_RESET);
    }
    (void)line_len;
}
