/* niv.c - The Nova package manager.
 * Uses plain `git` under the hood to avoid any server-side dependency.
 * Packages land in ./nova_pkg/<name>/ which Nova's import resolves.
 */
#include "niv.h"
#include "nova.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>

static void niv_help(void) {
    printf(
        "🪐 Niv - the Nova package manager\n"
        "\n"
        "Usage:\n"
        "  niv init                      Create a nova.json in current dir\n"
        "  niv install <user/repo>       Install package from GitHub\n"
        "  niv install <git-url>         Install from a supported Git URL\n"
        "  niv list                      List installed packages\n"
        "  niv remove <name>             Uninstall a package\n"
        "  niv help                      Show this help\n"
        "\n"
        "Packages are stored in ./nova_pkg/ so that `import \"name\"` works.\n"
        "No server, no registration, no API key — just Git + GitHub.\n"
    );
}

/* Pass arguments directly: repository URLs and names must never become shell code. */
static int run_program(char *const argv[]) {
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return 1; }
    if (pid == 0) {
        execvp(argv[0], argv);
        perror(argv[0]);
        _exit(127);
    }
    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) continue;
        perror("waitpid"); return 1;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : 1;
}

static int path_exists(const char *path) {
    struct stat st;
    return lstat(path, &st) == 0;
}

static int ensure_nova_pkg(void) {
    struct stat st;
    if (lstat("nova_pkg", &st) == 0) {
        if (S_ISDIR(st.st_mode)) return 0;
        fprintf(stderr, "Error: nova_pkg must be a real directory, not a file or symlink\n");
        return 1;
    }
    if (errno != ENOENT || mkdir("nova_pkg", 0755) != 0) {
        perror("nova_pkg"); return 1;
    }
    return 0;
}

/* Names are single, portable path components, never options or dot paths. */
static int valid_name(const char *name) {
    size_t len = strlen(name);
    if (!len || len > 200 || name[0] == '.' || name[0] == '-') return 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.')) return 0;
    }
    return 1;
}

static int niv_init(void) {
    if (path_exists("nova.json")) {
        printf("nova.json already exists.\n");
        return 0;
    }
    FILE *f = fopen("nova.json", "w");
    if (!f) { perror("nova.json"); return 1; }
    fprintf(f,
        "{\n"
        "  \"name\": \"my-nova-project\",\n"
        "  \"version\": \"0.1.0\",\n"
        "  \"dependencies\": {}\n"
        "}\n");
    fclose(f);
    printf("Created nova.json 🎉\n");
    return 0;
}

/* Supported sources: GitHub owner/repository and ordinary Git transports.
 * Reject Git remote-helper syntax and option-like inputs. */
static int niv_install(const char *spec) {
    if (strlen(spec) >= 1000) { fprintf(stderr, "Error: package source is too long\n"); return 1; }
    const char *start = strrchr(spec, '/');
    start = start ? start + 1 : spec;
    if (strncmp(spec, "git@", 4) == 0) {
        const char *colon = strrchr(spec, ':');
        if (colon && colon + 1 > start) start = colon + 1;
    }
    size_t len = strlen(start);
    if (len > 4 && strcmp(start + len - 4, ".git") == 0) len -= 4;
    if (len == 0 || len > 200) { fprintf(stderr, "Error: invalid package name\n"); return 1; }
    char name[201];
    memcpy(name, start, len); name[len] = '\0';
    if (!valid_name(name)) { fprintf(stderr, "Error: invalid package name\n"); return 1; }

    char url[1024];
    if (strncmp(spec, "https://", 8) == 0 || strncmp(spec, "http://", 7) == 0 ||
        strncmp(spec, "ssh://", 6) == 0 || strncmp(spec, "git://", 6) == 0 ||
        strncmp(spec, "file://", 7) == 0 || strncmp(spec, "git@", 4) == 0) {
        snprintf(url, sizeof url, "%s", spec);
    } else {
        const char *slash = strchr(spec, '/');
        if (!slash || slash == spec || strchr(slash + 1, '/')) {
            fprintf(stderr, "Error: use owner/repo or a supported Git URL\n"); return 1;
        }
        size_t owner_len = (size_t)(slash - spec);
        if (owner_len > 200) { fprintf(stderr, "Error: invalid owner name\n"); return 1; }
        char owner[201]; memcpy(owner, spec, owner_len); owner[owner_len] = '\0';
        if (!valid_name(owner)) { fprintf(stderr, "Error: invalid owner name\n"); return 1; }
        snprintf(url, sizeof url, "https://github.com/%s%s", spec,
                 len + 4 == strlen(start) ? "" : ".git");
    }
    if (ensure_nova_pkg()) return 1;
    char dest[256];
    snprintf(dest, sizeof dest, "nova_pkg/%s", name);
    if (path_exists(dest)) {
        printf("Package '%s' already exists at %s; not overwriting.\n", name, dest);
        return 0;
    }
    printf("Cloning package '%s' into %s...\n", name, dest);
    char *args[] = {"git", "clone", "--depth", "1", "--", url, dest, NULL};
    if (run_program(args)) { fprintf(stderr, "Error: Git clone failed for '%s'\n", name); return 1; }
    printf("Installed '%s' -> %s\n", name, dest);
    return 0;
}

static int niv_list(void) {
    if (ensure_nova_pkg()) return 1;
    DIR *d = opendir("nova_pkg");
    if (!d) { printf("(no packages installed yet — try `niv install user/repo`)\n"); return 0; }
    struct dirent *ent;
    int count = 0;
    printf("Installed packages (in ./nova_pkg/):\n\n");
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.') continue;
        char path[512];
        snprintf(path, sizeof path, "nova_pkg/%s", ent->d_name);
        struct stat st;
        if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
            printf("  📦 %s\n", ent->d_name);
            count++;
        }
    }
    closedir(d);
    if (count == 0) printf("  (none)\n");
    return 0;
}

static int niv_remove(const char *name) {
    if (!valid_name(name)) { fprintf(stderr, "Error: invalid package name\n"); return 1; }
    if (ensure_nova_pkg()) return 1;
    char path[256];
    snprintf(path, sizeof path, "nova_pkg/%s", name);
    if (!path_exists(path)) { fprintf(stderr, "Package '%s' is not installed.\n", name); return 1; }
    char *args[] = {"rm", "-rf", "--", path, NULL};
    if (run_program(args)) { fprintf(stderr, "Error removing '%s'\n", name); return 1; }
    printf("Removed '%s'\n", name);
    return 0;
}

int niv_main(int argc, char **argv) {
    if (argc < 2) { niv_help(); return 0; }
    const char *cmd = argv[1];
    if (strcmp(cmd, "help") == 0 || strcmp(cmd, "--help") == 0 || strcmp(cmd, "-h") == 0) {
        niv_help(); return 0;
    }
    if (strcmp(cmd, "init") == 0) return niv_init();
    if (strcmp(cmd, "list") == 0 || strcmp(cmd, "ls") == 0) return niv_list();
    if (strcmp(cmd, "install") == 0 || strcmp(cmd, "i") == 0) {
        if (argc < 3) { fprintf(stderr, "Usage: niv install <user/repo|url>\n"); return 1; }
        int rc = 0;
        for (int i = 2; i < argc; i++) rc |= niv_install(argv[i]);
        return rc;
    }
    if (strcmp(cmd, "remove") == 0 || strcmp(cmd, "uninstall") == 0 || strcmp(cmd, "rm") == 0) {
        if (argc < 3) { fprintf(stderr, "Usage: niv remove <name>\n"); return 1; }
        return niv_remove(argv[2]);
    }
    fprintf(stderr, "Unknown niv command: %s\n\n", cmd);
    niv_help();
    return 1;
}
