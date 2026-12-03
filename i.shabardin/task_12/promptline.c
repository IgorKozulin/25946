#include <stdio.h>
#include <string.h>
#include "shell.h"

/* Получаем одну командную строку. Слишком длинную строку пропускаем целиком. */
int promptline(char line[LINE_SIZE], int interactive)
{
    int ch;

    if (interactive) {
        fputs("ossh> ", stdout);
        fflush(stdout);
    }
    if (fgets(line, LINE_SIZE, stdin) == NULL) {
        return ferror(stdin) ? -1 : 0;
    }
    if (strchr(line, '\n') != NULL) {
        return 1;
    }
    ch = getchar();
    if (ch == EOF || ch == '\n') {
        return ferror(stdin) ? -1 : 1;
    }
    while ((ch = getchar()) != EOF && ch != '\n') {
    }
    fputs("Input line is too long\n", stderr);
    line[0] = '\0';
    return 1;
}
