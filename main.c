#include <assert.h>
#include <errno.h>
#include <error.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wchar.h>

#define WORKDIR "$HOME/.local/share/pkger/"
#define PKG_DIR WORKDIR "pkgs/"
#define DB_FILE WORKDIR "pkgs.txt"

#define MAX_ARG_LEN 32
#define MAX_LINE_LEN 512
#define MAX_CMD_LEN 512
#define MAX_NAME_LEN 32
#define MAX_VERSION_LEN 32
#define MAX_URL_LEN 256
#define MAX_FILE_NAME_LEN 256

typedef struct {
    char name[MAX_NAME_LEN];
    char version[MAX_VERSION_LEN];
    char sha256[65];
    char source[MAX_URL_LEN];
    char archive[MAX_FILE_NAME_LEN];
} package_t;

static int run(char* cmd[]) {
    pid_t pid = fork();
    if (pid == 0) {
        // if this *ever* returns, it means failure
        execvp(cmd[0], cmd);

        error(EXIT_FAILURE, errno, "execvp failed: %s", cmd[0]);
    } else if (pid == -1) {
        error(EXIT_FAILURE, errno, "fork failed: %s", cmd[0]);
    }

    int status;
    waitpid(pid, &status, 0);

    if (WIFEXITED(status)) {
        if (WEXITSTATUS(status) != 0) {
            printf("%s exited with code %d\n", cmd[0], WEXITSTATUS(status));
        }
    } else {
        return -1;
    }

    return WEXITSTATUS(status);
}

static int fetch(char* recipe_file, package_t* pkg) {
    char cmd[MAX_CMD_LEN];
    snprintf(cmd, MAX_CMD_LEN,
             "source %s && echo Fetching from url $url... && curl -L -o %s/%s %s",
             recipe_file, PKG_DIR, pkg->archive, pkg->source);
    return system(cmd);
}

static int extract(char* recipe_file, char* filename) {
    printf("extracting the tarball...\n");
    char cmd[MAX_CMD_LEN];
    snprintf(cmd, MAX_CMD_LEN, "source %s && tar xf %s%s", recipe_file, PKG_DIR,
             filename);
    return system(cmd);
}

static bool confirm(char* prompt) {
    printf("%s [Y/n]: ", prompt);
    char in[2];
    fgets(in, 2, stdin);

    return (in[0] == '\n' || !strncmp("y", in, 2));
}

static bool confirm_recipe(char* recipe_file) {
    if (access(recipe_file, R_OK)) {
        printf("the recipe file doesn't exist or you're lacking privileges.\n");
        return false;
    }

    printf("recipe contents:\n\n");
    char* display_contents[] = {"cat", recipe_file, NULL};
    if (run(display_contents)) {
        return confirm("\ncould not display the recipe, proceed anyway?");
    } else {
        return confirm("\nproceed?");
    }
}

static int install_from_recipe(char* recipe_file) {
    char cmd[MAX_CMD_LEN] = {0};
    sprintf(cmd, "source ./%s && prepare; install", recipe_file);
    return system(cmd);
}

static int remove_from_recipe(char* recipe_file) {
    char cmd[MAX_CMD_LEN] = {0};
    sprintf(cmd, "source %s && prepare; cleanup; remove", recipe_file);
    return system(cmd);
}

// WARN: allocates 65 bytes of memory, remember to free!
static char* sha256(char* recipe_file, char* filename) {
    char cmd[MAX_CMD_LEN];
    sprintf(cmd, "source %s && sha256sum " PKG_DIR "/%s", recipe_file, filename);

    FILE* sha256sum = popen(cmd, "r");
    if (sha256sum == NULL) {
        return NULL;
    }

    char line[MAX_LINE_LEN];
    while (fgets(line, MAX_LINE_LEN, sha256sum) != NULL);
    pclose(sha256sum);

    char* hash = calloc(1, 65);
    if (hash == NULL) {
        printf("failed to allocate the space for the SHA256 hash\n");
        return NULL;
    }

    strncpy(hash, line, 64);

    return hash;
}

// WARN: allocates a package_t
static package_t* parse_package(char* recipe_file) {
    FILE* recipe = fopen(recipe_file, "r");

    if (recipe == NULL) {
        error(0, errno, "could not open file");
        return NULL;
    }

    package_t* pkg = calloc(1, sizeof(package_t));

    char line[MAX_LINE_LEN];

#define QUOTE(name) #name
#define PARSE_FIELD(field_name, len)                                            \
    if (!strncmp(QUOTE(field_name) "=", line, strlen(QUOTE(field_name)) + 1)) { \
        strncpy(pkg->field_name, line + strlen(QUOTE(field_name) "="), len);    \
    }
    // pkg->field_name[strlen(pkg->field_name) - 1] = '\0';

    while (fgets(line, MAX_LINE_LEN, recipe) != NULL) {
        line[strlen(line) - 1] = '\0';
        // clang-format off
        PARSE_FIELD(name, MAX_NAME_LEN)
        PARSE_FIELD(version, MAX_VERSION_LEN)
        PARSE_FIELD(sha256, 65)
        PARSE_FIELD(source, MAX_URL_LEN)
        // clang-format on
    }
    fclose(recipe);

#define CHECK_FIELD(field_name)                                                      \
    if (pkg->field_name[0] == 0) {                                                   \
        printf("could not find the package " QUOTE(field_name) " in the recipe.\n"); \
        return NULL;                                                                 \
    }

    CHECK_FIELD(name)
    CHECK_FIELD(version)
    CHECK_FIELD(sha256)
    CHECK_FIELD(source)

    char* source_copy = strdup(pkg->source);
    char* token = strtok(source_copy, "/");
    while (token != NULL) {
        strncpy(pkg->archive, token, strlen(token));
        token = strtok(NULL, "/");
    }

    if (pkg->archive[0] == '\0') {
        printf("could not get the archive name from the url.\n");
        return NULL;
    }

    return pkg;
}

static int install(char* argv[]) {
    char* recipe_file = argv[2];

    if (!confirm_recipe(recipe_file)) {
        printf("installation aborted.\n");
        return 0;
    }

    package_t* pkg = parse_package(recipe_file);
    if (pkg == NULL) {
        printf("failed to parse the package recipe, aborting!\n");
        exit(EXIT_FAILURE);
    }

    printf("package name: %s\n", pkg->name);
    printf("package version: %s\n", pkg->name);
    printf("package hash: %s\n", pkg->sha256);

    if (fetch(recipe_file, pkg)) {
        error(EXIT_FAILURE, errno, "could not fetch the tarball, aborting!");
    }
    printf("done\n");

    char* sha = sha256(recipe_file, pkg->archive);
    if (sha == NULL) {
        if (!confirm("could not get the file hash, proceed anyway?")) {
            return 1;
        }
    } else {
        if (strcmp(sha, pkg->sha256)) {
            printf(
                "the sha is mismatched!\n"
                "expected: %s\n"
                "got:      %s\n",
                pkg->sha256, sha);
            if (!confirm("proceed anyway?")) {
                return 1;
            }
        }
        free(sha);
    }

    extract(recipe_file, pkg->archive);
    printf("done\n");

    install_from_recipe(recipe_file);
    printf("installation complete.\n");
    free(pkg);

    return 0;
}

static int remove_pkg(char* argv[]) {
    char* recipe_file = argv[2];

    if (!confirm_recipe(recipe_file)) {
        return 1;
    }

    int status = remove_from_recipe(recipe_file);
    if (status != 0) {
        printf("removal failed with code %i\n", status);
        return status;
    }

    printf("package removal complete.\n");
    return 0;
}

void print_help(void) {
    printf(
        "usage:\n"
        "    install <recipe> - installs a package from a recipe file\n"
        "    remove  <recipe> - removes a package from a recipe file\n");
    exit(EXIT_FAILURE);
}

int main(int argc, char* argv[]) {
    if (argc == 1) {
        print_help();
    }

    if (access(PKG_DIR, R_OK | W_OK)) {
        system("mkdir -p " PKG_DIR);
    }

    if (!strncmp("install", argv[1], MAX_ARG_LEN)) {
        if (argc != 3) {
            print_help();
        }
        if (install(argv)) {
            printf("installation aborted.\n");
        }
    } else if (!strncmp("remove", argv[1], MAX_ARG_LEN)) {
        if (argc != 3) {
            print_help();
        }
        if (remove_pkg(argv)) {
            printf("package removal aborted.\n");
        }
    } else {
        print_help();
    }
    return EXIT_SUCCESS;
}
