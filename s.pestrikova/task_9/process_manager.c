#include <stdio.h>        // printf, fprintf
#include <stdlib.h>       // exit, EXIT_FAILURE
#include <unistd.h>       // fork, execlp, getpid
#include <sys/types.h>    // pid_t
#include <sys/wait.h>     // waitpid, WIFEXITED, WEXITSTATUS

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork failed");
        return 1;
    }
    else if (pid == 0) {
        printf("Child process is starting\n");
        
        execlp("cat", "cat", argv[1], NULL);

        perror("Error calling execlp");
        exit(EXIT_FAILURE);
    }
    else {
        printf("Parent is working...\n");

        int status;
        pid_t child_pid = waitpid(pid, &status, 0);
        if (WIFEXITED(status)) {
            printf("Child process %d end with %d code\n", child_pid, WEXITSTATUS(status));
        }
        printf("This is the last line...\n");
    }
    return 0;
}
