#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include "shell.h"

int promptline(char *prompt, char *line, int sizline)
{
    int n = 0;
    int r;
    char ch;

    write(1, prompt, strlen(prompt));

    while (n < sizline - 1) {

        r = read(0, &ch, 1);

        if (r == 0) {
            if (n == 0)
                return 0;

            if (line[n - 1] != '\n' && n < sizline - 1)
                line[n++] = '\n';

            break;
        }

        if (r < 0) {
            if (errno == EINTR)
                continue;

            return -1;
        }

        line[n++] = ch;

        if (ch == '\n') {

            /* Handle multiline commands */
            if (n >= 2 && line[n - 2] == '\\') {
                line[n - 2] = ' ';
                line[n - 1] = ' ';
                continue;
            }

            break;
        }
    }

    line[n] = '\0';

    return n;
}
