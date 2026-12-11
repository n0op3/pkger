#include <errno.h>
#include <error.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void help() {
    printf("packager use:\n");
    printf("    -i install\n");
}

int main(int argc, char* argv[]) {
    if (argc == 1) {
        help();
        exit(1);
    }

    pid_t pid = fork();
    if (pid == 0) {
        printf("Child\n");
        char* argv[] = {"ls", "-a", "-l", NULL};

        // if this returns, it means an error
        execvp(argv[0], argv);

        error(1, errno, "execvp failed: %s", argv[0]);
    } else if (pid == -1) {
        printf("Error: %i\n", errno);
    } else {
        printf("Child PID: %i\n", pid);
    }

    return EXIT_SUCCESS;
}
