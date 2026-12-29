#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <sys/wait.h>
#include <sys/types.h>

#define BUFFER_SIZE 1024

int main() {
    int pipefd[2];
    pid_t pid;
    char buffer[BUFFER_SIZE];
    ssize_t bytes_read;

    if (pipe(pipefd) == -1) {
        perror("Error creating channel (pipe)");
        exit(EXIT_FAILURE);
    }

    printf("[PARENT] Connection via the channel has been established!\n");
    printf("[PARENT] Enter text (empty line or Ctrl+D to  exit):\n");
    fflush(stdout);
    pid = fork();

    if (pid == -1) {
        perror("Error creating subprocess (fork)");
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        close(pipefd[0]); 

        printf("[CHILD] Enter text (an empty line or Ctrl+D to exit):\n");
        fflush(stdout);

        while (fgets(buffer, sizeof(buffer), stdin) != NULL) {
            if (buffer[0] == '\n') {
                printf("[CHILD] An empty line. I am finishing the input.\n");
                break;
            }

            write(pipefd[1], buffer, strlen(buffer));
        }

        close(pipefd[1]); 
        exit(EXIT_SUCCESS);

    }
    else {
        close(pipefd[1]); 

        printf("[PARENT] Launched. Awaiting data from the descendant...\n");
        fflush(stdout);

        while ((bytes_read = read(pipefd[0], buffer, sizeof(buffer) - 1)) > 0) {
            buffer[bytes_read] = '\0';

            for (int i = 0; i < bytes_read; i++) {
                buffer[i] = toupper((unsigned char)buffer[i]);
            }

            printf("[PARENT] Received and transformed: %s", buffer);
            fflush(stdout);
        }

        close(pipefd[0]);
        wait(NULL); 
        
        printf("[PARENT] The child process has finished. The parent process is also finishing its work.\n");
    }

    return 0;
}
