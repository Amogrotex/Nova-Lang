/* main.c - Entry point for the Nova language and the `niv` package manager.
 *
 * If the binary is invoked as 'niv' (or the first arg is 'niv'),
 * we act as the package manager. Otherwise we run Nova (file or REPL).
 */
#include "nova.h"
#include "vm.h"
#include "niv.h"
#include "diag.h"
#include <string.h>
#include <unistd.h>
#include <signal.h>

static void repl(NovaVM *vm) {
    char line[2048];
    printf("🪐 Nova v%s REPL (type 'exit' or Ctrl-D to quit)\n", NOVA_VERSION);
    while (1) {
        printf(">>> ");
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) { printf("\n"); break; }
        /* strip newline */
        size_t n = strlen(line);
        while (n > 0 && (line[n-1] == '\n' || line[n-1] == '\r')) line[--n] = '\0';
        if (strcmp(line, "exit") == 0 || strcmp(line, "quit") == 0) break;
        if (n == 0) continue;
        nova_interpret_source(vm, "<repl>", line);
    }
}

static void version(void) {
    printf("Nova v%s (from scratch, bytecode VM in C)\n", NOVA_VERSION);
    printf("  📦 niv package manager built-in\n");
}

static void usage(const char *prog) {
    printf("Usage:\n");
    printf("  %s                 start the REPL\n", prog);
    printf("  %s <file.nv> [args...]  run a Nova program (args are visible via args())\n", prog);
    printf("  %s -c <code>       run code from command line\n", prog);
    printf("  %s --version       show version\n", prog);
    printf("  %s --help          show this help\n", prog);
    printf("  %s --dump <file>   print the bytecode a file compiles to\n", prog);
    printf("  %s niv [...]       run the package manager (same as running `niv`)\n", prog);
}

/* Defined in builtin.c — exposes argv to Nova programs via args(). */
extern char **nova_argv_storage;
extern int    nova_argc_storage;

int main(int argc, char **argv) {
    nova_argv_storage = argv;
    nova_argc_storage = argc;
    /* If invoked as 'niv', or subcommand 'niv' is given, dispatch to niv. */
    const char *prog = argv[0];
    const char *bsd = strrchr(prog, '/');
    const char *base = bsd ? bsd + 1 : prog;
    if (strcmp(base, "niv") == 0) return niv_main(argc, argv);
    if (argc >= 2 && strcmp(argv[1], "niv") == 0) {
        return niv_main(argc - 1, argv + 1);
    }

    diag_init_colors();
    NovaVM vm;
    vm_init(&vm);

    int argi = 1;
    const char *file = NULL;
    const char *code = NULL;
    bool do_repl = true;
    bool dump = false;

    while (argi < argc) {
        const char *a = argv[argi];
        if (file || code) {
            /* The script (or -c code) is settled: everything that follows is
             * a program argument. The program sees it through args(). */
            break;
        }
        if (strcmp(a, "--version") == 0 || strcmp(a, "-v") == 0) {
            version(); vm_free(&vm); return 0;
        }
        if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0) {
            usage(base); vm_free(&vm); return 0;
        }
        if (strcmp(a, "--trace") == 0) {
            vm.trace = true; argi++; continue;
        }
        if (strcmp(a, "--dump") == 0) {
            dump = true; argi++; continue;
        }
        if (strcmp(a, "-c") == 0) {
            argi++;
            if (argi >= argc) { fprintf(stderr, "-c needs an argument\n"); return 1; }
            code = argv[argi++];
            do_repl = false;
            continue;
        }
        if (a[0] != '-') {
            file = a; do_repl = false; argi++; continue;
        }
        fprintf(stderr, "Unknown option: %s\n", a);
        usage(base); vm_free(&vm); return 1;
    }

    int rc = 0;
    if (dump) {
        if (!file) {
            fprintf(stderr, "--dump needs a file\n");
            vm_free(&vm);
            return 1;
        }
        rc = nova_dump_file(&vm, file);
    } else if (code) {
        InterpretResult r = nova_interpret_source(&vm, "<cmdline>", code);
        if (r != INTERP_OK) rc = 1;
    } else if (file) {
        InterpretResult r = nova_interpret_file(&vm, file);
        if (r != INTERP_OK) rc = 1;
    } else if (do_repl) {
        repl(&vm);
    }

    vm_free(&vm);
    return rc;
}
