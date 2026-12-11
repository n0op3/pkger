#include <errno.h>
#include <error.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_ARG_LEN 32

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
        printf("%s exited with code %d\n", args[0], WEXITSTATUS(status));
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
    if (!strncmp("git", argv[2], MAX_ARG_LEN)) {
        printf("installing %s with git...\n", argv[3]);
        return fetch(argv[3]);
    } else {
        printf("'%s' is not a provider", argv[2]);
    }

    return -1;
}

int main(int argc, char* argv[]) {
    if (argc != 4) {
        printf("install <protocol> <url>\n");
        return EXIT_FAILURE;
    }

    if (!strncmp("install", argv[1], MAX_ARG_LEN)) {
        if (argc != 4) {
            printf("install requires a protocol and a URL\n");
            return EXIT_FAILURE;
        }
        install(argv);
    } else {
        printf("no such functionality, refer to --help.\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
