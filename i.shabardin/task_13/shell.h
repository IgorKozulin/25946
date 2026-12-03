#ifndef SHELL_H
#define SHELL_H

#include <stddef.h>

#define LINE_SIZE 4096
#define MAX_WORDS 64
#define MAX_COMMANDS 16

struct command {
    char *args[MAX_WORDS];
};

struct job {
    struct command cmds[MAX_COMMANDS];
    size_t count;
    char *infile;
    char *outfile;
    int append;
    int background;
};

int promptline(char line[LINE_SIZE], int interactive);
int parseline(const char **input, char **storage, struct job *job);

#endif
