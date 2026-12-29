#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>
#include "shell.h"

/* Global variables */
char *infile, *outfile, *appfile;
struct command cmds[MAXCMDS];
char bkgrnd;

int main(int argc, char *argv[])
{
    int i;
    int ncmds;
    int status;
    pid_t pid;

    char line[1024];
    char prompt[50];

    /* Create shell prompt */
    snprintf(prompt, sizeof(prompt), "[%s] ", argv[0]);

    /* Main shell loop */
    while (promptline(prompt, line, sizeof(line)) > 0) {

        /* Parse input line */
        ncmds = parseline(line);

        if (ncmds <= 0)
            continue;

#ifdef DEBUG
        /* Debug information */
        {
            int j;

            for (i = 0; i < ncmds; i++) {

                for (j = 0;
                     cmds[i].cmdargs[j] != NULL;
                     j++) {

                    fprintf(stderr,
                            "cmd[%d].cmdargs[%d] = %s\n",
                            i, j, cmds[i].cmdargs[j]);
                }

                fprintf(stderr,
                        "cmds[%d].cmdflag = %o\n",
                        i, cmds[i].cmdflag);
            }

            fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
        }
#endif

        /* Execute commands */
        for (i = 0; i < ncmds; i++) {

            /* Create child process */
            pid = fork();

            if (pid < 0) {
                perror("fork");
                continue;
            }

            /* Child process */
            if (pid == 0) {

                execvp(cmds[i].cmdargs[0],
                       cmds[i].cmdargs);

                /* Executed only if execvp fails */
                perror(cmds[i].cmdargs[0]);

                _exit(127);
            }

            /* Parent process */

            if (bkgrnd != 0) {

                /* Background execution */
                printf("[%ld]\n", (long)pid);
                fflush(stdout);

                /* Do not wait for child */
            }
            else {

                /* Foreground execution */
                while (waitpid(pid, &status, 0) < 0) {

                    if (errno == EINTR)
                        continue;

                    perror("waitpid");
                    break;
                }
            }
        }
    }

    return 0;
}
