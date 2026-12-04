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
#include <limits.h>
#ifdef __CYGWIN__
#include <sys/cygwin.h>
#include <sys/wait.h>
#endif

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

/* Update checks use the public GitHub Releases API, never repository code. */
#ifdef __CYGWIN__
static int windows_updater(const char *mode) {
    char exe[4096], script[4096], winpath[4096];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (n < 0 || (size_t)n >= sizeof(exe) - 1) {
        fprintf(stderr, "Cannot locate the Nova executable.\n"); return 1;
    }
    exe[n] = '\0';
    char *slash = strrchr(exe, '/');
    if (!slash) { fprintf(stderr, "Cannot locate updater directory.\n"); return 1; }
    *slash = '\0';
    if (snprintf(script, sizeof script, "%s/nova-update.ps1", exe) >= (int)sizeof script ||
        access(script, R_OK) != 0 ||
        cygwin_conv_path(CCP_POSIX_TO_WIN_A, script, winpath, sizeof winpath) != 0) {
        fprintf(stderr, "Updater script is missing; reinstall Nova using the setup installer.\n"); return 1;
    }
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return 1; }
    if (pid == 0) {
        execlp("powershell.exe", "powershell.exe", "-NoLogo", "-NoProfile",
               "-ExecutionPolicy", "Bypass", "-File", winpath,
               "-Mode", mode, "-InstalledVersion", NOVA_VERSION, (char *)NULL);
        perror("powershell.exe"); _exit(127);
    }
    int status;
    if (waitpid(pid, &status, 0) < 0) { perror("waitpid"); return 1; }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}
#else
static void check_latest_version(void) {
    /* Fixed command and URL: no user input is interpolated into the shell. */
    FILE *p = popen("curl -fsSL --connect-timeout 2 --max-time 5 "
                    "-H 'Accept: application/vnd.github+json' "
                    "-H 'User-Agent: Nova-Update-Check' "
                    "https://api.github.com/repos/Amogrotex/Nova-Lang/releases/latest 2>/dev/null", "r");
    if (!p) { printf("GitHub release check unavailable.\n"); return; }
    char buf[65536], discard[4096];
    size_t n = fread(buf, 1, sizeof(buf) - 1, p); buf[n] = '\0';
    while (fread(discard, 1, sizeof discard, p) > 0) { /* drain response */ }
    int status = pclose(p);
    const char *key = strstr(buf, "\"tag_name\"");
    if (status != 0 || !key) { printf("GitHub release check unavailable (offline or no release).\n"); return; }
    key = strchr(key, ':');
    if (key) { key++; while (*key && isspace((unsigned char)*key)) key++; }
    if (!key || *key++ != '"') { printf("GitHub release response was invalid.\n"); return; }
    const char *end = strchr(key, '"');
    if (!end || end == key || end - key > 80 || memchr(key, '\\', (size_t)(end - key))) {
        printf("GitHub release response was invalid.\n"); return;
    }
    for (const char *c = key; c < end; c++) {
        if (!isalnum((unsigned char)*c) && *c != '.' && *c != '-' && *c != '_') {
            printf("GitHub release tag is not a supported version.\n"); return;
        }
    }
    printf("Latest GitHub release: %.*s\n", (int)(end - key), key);
}
#endif

static void usage(const char *prog) {
    printf("Usage:\n");
    printf("  %s                 start the REPL\n", prog);
    printf("  %s <file.nv> [args...]  run a Nova program (args are visible via args())\n", prog);
    printf("  %s -c <code>       run code from command line\n", prog);
    printf("  %s --version       show installed and latest GitHub release versions\n", prog);
    printf("  %s --update        download and run the latest Windows release installer\n", prog);
    printf("  %s --help          show this help\n", prog);
    printf("  %s --dump <file>   print the bytecode a file compiles to\n", prog);
    printf("  %s --gc-off        disable the garbage collector\n", prog);
    printf("  %s --gc-stress     collect at every safe point (for testing)\n", prog);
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
            version();
#ifdef __CYGWIN__
            (void)windows_updater("Check");
#else
            check_latest_version();
#endif
            vm_free(&vm); return 0;
        }
        if (strcmp(a, "--update") == 0) {
#ifdef __CYGWIN__
            int result = windows_updater("Update");
            vm_free(&vm); return result;
#else
            fprintf(stderr, "Automatic updates are currently available only for the Windows installer.\n");
            vm_free(&vm); return 1;
#endif
        }
        if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0) {
            usage(base); vm_free(&vm); return 0;
        }
        if (strcmp(a, "--trace") == 0) {
            vm.trace = true; argi++; continue;
        }
        if (strcmp(a, "--gc-off") == 0) {
            vm.gc_enabled = 0; argi++; continue;
        }
        if (strcmp(a, "--gc-stress") == 0) {
            vm.gc_stress = 1; argi++; continue;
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
