#include <sys/types.h>
#include <stdio.h>
#include <unistd.h>
#include <wait.h>
#include "shell.h"

char *infile, *outfile, *appfile;
struct command cmds[MAXCMDS];
char bkgrnd;

int main(int argc, char *argv[]) {
    register int i;
    char line[1024]; /*  allow large command lines  */
    int ncmds;
    char prompt[50]; /* shell prompt */

    pid_t pid;
    int status;
    int exit_status;

    (void)argc;

    sprintf(prompt, "[%s] ", argv[0]);

    while (promptline(prompt, line, sizeof(line)) > 0) {
        if ((ncmds = parseline(line)) <= 0) {
            continue;
        }

#ifdef DEBUG

        {
            int d, j;

            for (d = 0; d < ncmds; d++) {
                for (j = 0; cmds[d].cmdargs[j] != NULL; j++) {
                    fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n", d, j, cmds[d].cmdargs[j]);
                }

                fprintf(stderr, "cmds[%d].cmdflag = %o\n", d, cmds[d].cmdflag);
            }

            if (infile != NULL) {
                fprintf(stderr, "infile = %s\n", infile);
            }

            if (outfile != NULL) {
                fprintf(stderr, "outfile = %s\n", outfile);
            }

            if (appfile != NULL) {
                fprintf(stderr, "appfile = %s\n", appfile);
            }

            fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
        }
#endif

        for (i = 0; i < ncmds; i++) {

            pid = fork();

            if (pid < 0) {
                perror("fork");
                continue;
            }

            if (pid == 0) {
                execvp(cmds[i].cmdargs[0], cmds[i].cmdargs);

                perror(cmds[i].cmdargs[0]);
                _exit(127);
            }

            if (waitpid(pid, &status, 0) == -1) {
                perror("waitpid");
                continue;
            }

            if (WIFEXITED(status)) {
                exit_status = WEXITSTATUS(status);

                if (exit_status != 0) {
                    fprintf(stderr, "Command exited with status %d.\n", exit_status);
                }
            }
            else if (WIFSIGNALED(status)) {
                fprintf(stderr, "Command terminated by signal.\n");
            }
        }
    }

    return 0;
}

