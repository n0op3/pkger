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

static int install(char* argv[]) {
    char* recipe_file = argv[2];

    if (!confirm_recipe(recipe_file)) {
        printf("installation aborted.\n");
        return 0;
    }

    FILE* recipe = fopen(recipe_file, "r");

    if (recipe == NULL) {
        error(0, errno, "could not open file");
        return errno;
    }

    char line[MAX_LINE_LEN] = {0};
    char url[MAX_LINE_LEN] = {0};
    char hash[MAX_LINE_LEN] = {0};
    while (fgets(line, MAX_LINE_LEN, recipe) != NULL) {
        char* src = "source=";
        char* sha256 = "sha256=";
        if (!strncmp(src, line, strlen(src))) {
            strcpy(url, line + strlen(src));
            url[strlen(url) - 1] = 0;  // trim the newline
        } else if (!strncmp(sha256, line, strlen(sha256))) {
            strcpy(hash, line + strlen(sha256));
            hash[strlen(hash) - 1] = 0;  // trim the newline
        }
    }
    fclose(recipe);

    if (url[0] == 0) {
        printf("could not find the source URL in the recipe.\n");
        return -1;
    }
    if (hash[0] == 0) {
        printf("could not find the SHA-256 in the recipe.\n");
        return -1;
    }

    printf("URL: %s\n", url);
    printf("SHA-256: %s\n", hash);

    if (fetch(url)) {
        error(EXIT_FAILURE, errno, "could not fetch the tarball, aborting!");
    }
    printf("done\n");

    char* archive = NULL;
    char* token = strtok(url, "/");
    while (token != NULL) {
        archive = token;
        token = strtok(NULL, "/");
    }

    if (archive == NULL) {
        printf("could not get the archive name, aborting!\n");
        exit(EXIT_FAILURE);
    }

    char* sha = sha256(archive);
    if (strcmp(sha, hash)) {
        printf(
            "the sha is mismatched!\n"
            "expected: %s\n"
            "got:      %s\n",
            hash, sha);
        if (!confirm("proceed anyway?")) {
            printf("installation aborted.\n");
            exit(EXIT_FAILURE);
        }
    }
    free(sha);

    extract(archive);
    printf("done\n");

    archive[strlen(archive) - 7] = '\0';
    run_recipe(recipe_file, archive);
    printf("installation complete.\n");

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
