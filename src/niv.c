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

static void niv_help(void) {
    printf(
        "🪐 Niv - the Nova package manager\n"
        "\n"
        "Usage:\n"
        "  niv init                      Create a nova.json in current dir\n"
        "  niv install <user/repo>       Install package from GitHub\n"
        "  niv install <git-url>         Install package from any git URL\n"
        "  niv list                      List installed packages\n"
        "  niv remove <name>             Uninstall a package\n"
        "  niv help                      Show this help\n"
        "\n"
        "Packages are stored in ./nova_pkg/ so that `import \"name\"` works.\n"
        "No server, no registration, no API key — just Git + GitHub.\n"
    );
}

static int run_cmd(const char *cmd) {
    printf("  $ %s\n", cmd);
    return system(cmd);
}

static int file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static void ensure_nova_pkg(void) {
    mkdir("nova_pkg", 0755);
}

static int niv_init(void) {
    if (file_exists("nova.json")) {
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

/* Extract the short package name from "user/repo" or a URL. */
static void pkg_short_name(const char *spec, char *out, size_t outsz) {
    const char *slash = strrchr(spec, '/');
    const char *start = slash ? slash + 1 : spec;
    /* Strip trailing .git */
    size_t len = strlen(start);
    if (len > 4 && strcmp(start + len - 4, ".git") == 0) len -= 4;
    if (len >= outsz) len = outsz - 1;
    memcpy(out, start, len);
    out[len] = '\0';
}

static int niv_install(const char *spec) {
    ensure_nova_pkg();
    char name[256];
    pkg_short_name(spec, name, sizeof name);

    char dest[512];
    snprintf(dest, sizeof dest, "nova_pkg/%s", name);
    if (file_exists(dest)) {
        printf("Package '%s' is already installed at %s.\n", name, dest);
        printf("To update: (cd %s && git pull)\n", dest);
        return 0;
    }

    char url[1024];
    if (strstr(spec, "://") || strstr(spec, "git@")) {
        snprintf(url, sizeof url, "%s", spec);
    } else {
        /* Interpret as GitHub user/repo */
        if (!strchr(spec, '/')) {
            fprintf(stderr, "Error: package spec must be 'user/repo' or a full git URL\n");
            return 1;
        }
        snprintf(url, sizeof url, "https://github.com/%s.git", spec);
    }

    char cmd[2048];
    snprintf(cmd, sizeof cmd, "git clone --depth 1 %s %s", url, dest);
    int rc = run_cmd(cmd);
    if (rc != 0) {
        fprintf(stderr, "Error: failed to clone %s\n", url);
        return 1;
    }
    printf("✅ Installed '%s' → %s\n", name, dest);
    return 0;
}

static int niv_list(void) {
    ensure_nova_pkg();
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
    char path[512];
    snprintf(path, sizeof path, "nova_pkg/%s", name);
    if (!file_exists(path)) {
        fprintf(stderr, "Package '%s' is not installed.\n", name);
        return 1;
    }
    char cmd[1024];
    snprintf(cmd, sizeof cmd, "rm -rf %s", path);
    int rc = run_cmd(cmd);
    if (rc == 0) printf("🗑  Removed '%s'\n", name);
    return rc;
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
