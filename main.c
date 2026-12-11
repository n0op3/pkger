#include <errno.h>
#include <error.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

// NOTE: returns -1 on error, return code of `cmd` otherwise
static int run(char* argv[]) {
    pid_t pid = fork();
    if (pid == 0) {
        char* argv[] = {"ls", "-a", "-l", NULL};

        // if this *ever* returns, it means failure
        execvp(argv[0], argv);

        error(1, errno, "execvp failed: %s", argv[0]);
        return -1;
    } else if (pid == -1) {
        return -1;
    }

    int status;
    waitpid(pid, &status, 0);

    if (WIFEXITED(status)) {
        printf("%s exited with code %d\n", argv[0], WEXITSTATUS(status));
    } else {
        return -1;
    }

    return WEXITSTATUS(status);
}

int main(void) {
    char* cmd[] = {"ls", "-al"};
    run(cmd);
    return EXIT_SUCCESS;
}
