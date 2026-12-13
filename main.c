#include <errno.h>
#include <error.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wchar.h>

#define MAX_ARG_LEN 32
#define MAX_LINE_LEN 512
#define MAX_CMD_LEN 512

typedef struct {
    char name[MAX_LINE_LEN];
    char version[MAX_LINE_LEN];
    char sha256[MAX_LINE_LEN];
    char source[MAX_LINE_LEN];
    char archive[MAX_LINE_LEN];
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

static int fetch(char* url) {
    printf("fetching from URL %s...\n", url);
    char* cmd[] = {"curl", "-L", "-O", url, NULL};
    return run(cmd);
}

static int extract(char* filename) {
    printf("extracting the tarball %s...\n", filename);
    char* cmd[] = {"tar", "xf", filename, NULL};
    return run(cmd);
}

static bool confirm(char* prompt) {
    printf("%s [Y/n]: ", prompt);
    char in[2];
    fgets(in, 2, stdin);

    return (in[0] == '\n' || !strncmp("y", in, 2));
}

static bool confirm_recipe(char* recipe_file) {
    printf("recipe contents:\n\n");
    char* display_contents[] = {"cat", recipe_file, NULL};
    if (run(display_contents)) {
        return confirm("could not display the recipe, proceed anyway?");
    } else {
        return confirm("proceed?");
    }
}

static int run_recipe(char* recipe_file, char* pkgname) {
    char cmd[MAX_CMD_LEN] = {0};
    sprintf(cmd, "source ./%s && cd %s && build && install", recipe_file, pkgname);
    return system(cmd);
}

// WARN: allocates 257 bytes of memory, remember to free!
static char* sha256(char* filename) {
    char cmd[MAX_CMD_LEN];
    sprintf(cmd, "sha256sum %s", filename);

    FILE* sha256sum = popen(cmd, "r");
    char line[MAX_LINE_LEN];
    while (fgets(line, MAX_LINE_LEN, sha256sum) != NULL);
    pclose(sha256sum);

    char* hash = calloc(1, 65);
    printf("%s\n", hash);
    strncpy(hash, line, 64);
    printf("%s\n", hash);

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
#define PARSE_FIELD(field_name)                                                       \
    if (!strncmp(QUOTE(field_name) "=", line, strlen(QUOTE(field_name)) + 1)) {       \
        strncpy(pkg->field_name, line + strlen(QUOTE(field_name) "="), MAX_LINE_LEN); \
        pkg->field_name[strlen(pkg->field_name) - 1] = 0;                             \
    }

    while (fgets(line, MAX_LINE_LEN, recipe) != NULL) {
        // clang-format off
        PARSE_FIELD(name)
        PARSE_FIELD(version)
        PARSE_FIELD(sha256)
        PARSE_FIELD(source)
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

    char* archive = NULL;
    char* token = strtok(pkg->source, "/");
    while (token != NULL) {
        archive = token;
        token = strtok(NULL, "/");
    }

    if (archive == NULL) {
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

    if (fetch(pkg->source)) {
        error(EXIT_FAILURE, errno, "could not fetch the tarball, aborting!");
    }
    printf("done\n");

    char* sha = sha256(pkg->archive);
    if (strcmp(sha, pkg->sha256)) {
        printf(
            "the sha is mismatched!\n"
            "expected: %s\n"
            "got:      %s\n",
            pkg->sha256, sha);
        if (!confirm("proceed anyway?")) {
            printf("installation aborted.\n");
            exit(EXIT_FAILURE);
        }
    }
    free(sha);

    extract(pkg->archive);
    printf("done\n");

    run_recipe(recipe_file, pkg->name);
    printf("installation complete.\n");
    free(pkg);

    return 0;
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        printf("install <recipe>\n");
        return EXIT_FAILURE;
    }

    if (!strncmp("install", argv[1], MAX_ARG_LEN)) {
        if (argc != 3) {
            printf("install requires recipe file\n");
            return EXIT_FAILURE;
        }
        install(argv);
    } else {
        printf("no such functionality, refer to --help.\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
