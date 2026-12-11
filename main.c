#include <errno.h>
#include <error.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wchar.h>

#define MAX_ARG_LEN 32
#define MAX_LINE_LEN 512

// NOTE: returns -1 on error, return code of `cmd` otherwise
static int run(char* args[]) {
    pid_t pid = fork();
    if (pid == 0) {
        // if this *ever* returns, it means failure
        execvp(args[0], args);

        error(1, errno, "execvp failed: %s", args[0]);
        return -1;
    } else if (pid == -1) {
        return -1;
    }

    int status;
    waitpid(pid, &status, 0);

    if (WIFEXITED(status)) {
        if (WEXITSTATUS(status) != 0) {
            printf("%s exited with code %d\n", args[0], WEXITSTATUS(status));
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

static int install(char* argv[]) {
    char* file = argv[2];
    FILE* recipe = fopen(file, "r");

    if (recipe == NULL) {
        error(0, errno, "could not open file");
        return errno;
    }

    char line[MAX_LINE_LEN] = {0};
    char* url = NULL;
    while (fgets(line, MAX_LINE_LEN, recipe) != NULL) {
        char* src = "source=";
        if (!strncmp(src, line, strlen(src))) {
            url = line + strlen(src);
            url[strlen(url) - 1] = 0;  // trim the newline
            break;
        }
    }

    if (url == NULL) {
        printf("could not find the source URL in the recipe.\n");
        return -1;
    }

    printf("URL: %s\n", url);

    if (fetch(url)) {
        error(EXIT_FAILURE, errno, "could not fetch the tarball, aborting!");
    }

    return -1;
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
