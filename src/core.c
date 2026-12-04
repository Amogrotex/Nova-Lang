/* core.c - shared utilities: error reporting + safe allocation */
#include "nova.h"

/* Cumulative bytes handed out by nova_alloc/nova_realloc.
 *
 * The garbage collector uses this as a cheap "how much has been allocated
 * since the last collection" counter, so it never has to walk the object
 * list to decide when to collect. It also counts the buffers an array or a
 * dictionary grows into, which a per-object size field would miss. */
static size_t g_alloc_total = 0;

size_t nova_alloc_total(void) { return g_alloc_total; }

void *nova_alloc(size_t size) {
    void *p = malloc(size);
    if (!p) {
        fprintf(stderr, "nova: out of memory (tried to allocate %zu bytes)\n", size);
        exit(1);
    }
    memset(p, 0, size);
    g_alloc_total += size;
    return p;
}

void *nova_realloc(void *ptr, size_t old_sz, size_t new_sz) {
    void *p = realloc(ptr, new_sz);
    if (!p && new_sz > 0) {
        fprintf(stderr, "nova: out of memory (realloc to %zu bytes)\n", new_sz);
        exit(1);
    }
    if (new_sz > old_sz) g_alloc_total += new_sz - old_sz;
    return p;
}

char *nova_strdup(const char *s) {
    if (!s) return NULL;
    size_t n = strlen(s);
    char *p = (char *)nova_alloc(n + 1);
    memcpy(p, s, n + 1);
    return p;
}

char *nova_strndup(const char *s, size_t n) {
    char *p = (char *)nova_alloc(n + 1);
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

void nova_error(const char *file, int line, const char *fmt, ...) {
    fprintf(stderr, "\033[91m");
    if (file) fprintf(stderr, "%s", file);
    if (line > 0) fprintf(stderr, ":%d", line);
    if (file) fprintf(stderr, ": ");
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fprintf(stderr, "\033[0m\n");
}

void nova_warn(const char *fmt, ...) {
    fprintf(stderr, "\033[93mnova warning: ");
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fprintf(stderr, "\033[0m\n");
}
