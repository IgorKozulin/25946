#include <stdio.h>
#include <stdlib.h>       // exit, EXIT_FAILURE
#include <unistd.h>       // fork, execvp
#include <sys/types.h>    // pid_t
#include <sys/wait.h>     // waitpid, WIFEXITED, WEXITSTATUS
#include <string.h>       // strsignal

int main (int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <command> [args...]\n", argv[0]);
        return 1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork failed");
        return 1;
    }
    else if (pid == 0) {
        execvp(argv[1], &argv[1]);
        perror("execvp failed");
        exit(127);
    }
    else {
        int status;
        pid_t child_pid = waitpid(pid, &status, 0);
        if (WIFEXITED(status))
            printf("[PARENT] Command exited normally with code: %d\n", WEXITSTATUS(status));
        else if (WIFSIGNALED(status))
        {
            int sig = WTERMSIG(status);
            printf("[PARENT] Command terminated by signal: %d (%s)\n", sig, strsignal(sig));
        }
    }
    return 0;
}
