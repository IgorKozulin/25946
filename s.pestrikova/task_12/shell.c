
#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "shell.h"

char *infile, *outfile, *appfile;
struct command cmds[MAXCMDS];
char bkgrnd;

int main(int argc, char *argv[])
{
    register int i;
    char line[1024];
    int ncmds;
    char prompt[50];

    sprintf(prompt, "[%s] ", argv[0]);

    while (promptline(prompt, line, sizeof(line)) > 0) {

        if ((ncmds = parseline(line)) <= 0)
            continue;

#ifdef DEBUG
{
    int i, j;

    for (i = 0; i < ncmds; i++) {
        for (j = 0; cmds[i].cmdargs[j] != NULL; j++) {
            fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n", i, j, cmds[i].cmdargs[j]);
        }

        fprintf(stderr, "cmds[%d].cmdflag = %o\n", i, cmds[i].cmdflag);
    }

    /* Print input redirection */
    if (infile != NULL)
        fprintf(stderr, "infile = %s\n", infile);

    /* Print output redirection */
    if (outfile != NULL)
        fprintf(stderr, "outfile = %s\n", outfile);

    /* Print append redirection */
    if (appfile != NULL)
        fprintf(stderr, "appfile = %s\n", appfile);

    /* Print background flag */
    fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
}
#endif

        for (i = 0; i < ncmds; i++) {

            /* FORK AND EXECUTE */

        }
    }

    return 0;
}
