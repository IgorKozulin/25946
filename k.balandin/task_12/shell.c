#include <sys/types.h>
#include <stdio.h>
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

    

    (void)argc;
    sprintf(prompt, "[%s] ", argv[0]);

    while (promptline(prompt, line, sizeof(line)) > 0) {  
        if ((ncmds = parseline(line)) <= 0)
            continue;           

#ifdef DEBUG
        {
            int j;
            for (i = 0; i < ncmds; i++) {
                for (j = 0; cmds[i].cmdargs[j] != (char *) NULL; j++)
                    fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n",
                            i, j, cmds[i].cmdargs[j]);
                fprintf(stderr, "cmds[%d].cmdflag = %o\n", i,
                        cmds[i].cmdflag);
            }
            fprintf(stderr, "infile  = %s\n", infile ? infile : "(null)");
            fprintf(stderr, "outfile = %s\n", outfile ? outfile : "(null)");
            fprintf(stderr, "appfile = %s\n", appfile ? appfile : "(null)");
            fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
        }
#endif

        for (i = 0; i < ncmds; i++) {

           

        }

    }  

    return 0;
}



