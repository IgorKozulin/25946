#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "shell.h"

enum { END = 0, WORD = 256, APPEND, BAD_QUOTE };

static int special(char ch)
{
    return ch != '\0' && strchr(";&|<>", ch) != NULL;
}

/* Читаем слово или отдельный оператор. Кавычки сохраняют пробелы в аргументе. */
static int next_token(const char **input, char **storage)
{
    const char *p = *input;
    char quote = '\0';

    while (isspace((unsigned char)*p)) {
        ++p;
    }
    *input = p;
    if (*p == '\0') {
        return END;
    }
    if (special(*p)) {
        if (p[0] == '>' && p[1] == '>') {
            *input += 2;
            return APPEND;
        }
        ++*input;
        return (unsigned char)*p;
    }
    while (*p != '\0') {
        if (quote == '\0' && (isspace((unsigned char)*p) || special(*p))) {
            break;
        }
        if (*p == '\\' && quote != '\'') {
            if (p[1] == '\0' || p[1] == '\n') {
                return BAD_QUOTE;
            }
            ++p;
        } else if (*p == quote || (quote == '\0' && (*p == '\'' || *p == '"'))) {
            quote = quote == '\0' ? *p : '\0';
            ++p;
            continue;
        }
        *(*storage)++ = *p++;
    }
    if (quote != '\0') {
        return BAD_QUOTE;
    }
    *(*storage)++ = '\0';
    *input = p;
    return WORD;
}

/* Собираем аргументы, конвейер и перенаправления одной группы команд. */
int parseline(const char **input, char **storage, struct job *job)
{
    size_t argc = 0;

    memset(job, 0, sizeof(*job));
    job->count = 1;
    for (;;) {
        char *word = *storage;
        int token = next_token(input, storage);

        if (token == END || token == ';' || token == '&') {
            if (argc != 0) {
                job->background = token == '&';
                return 1;
            }
            if (token == END && job->count == 1 && !job->infile && !job->outfile) {
                return 0;
            }
            break;
        }
        if (token == WORD) {
            if (argc == MAX_WORDS - 1) {
                break;
            }
            job->cmds[job->count - 1].args[argc++] = word;
        } else if (token == '|') {
            if (argc == 0 || job->outfile || job->count == MAX_COMMANDS) {
                break;
            }
            ++job->count;
            argc = 0;
        } else if (token == '<' || token == '>' || token == APPEND) {
            if ((token == '<' && (job->infile || job->count != 1)) ||
                (token != '<' && job->outfile) || next_token(input, storage) != WORD) {
                break;
            }
            if (token == '<') {
                job->infile = word;
            } else {
                job->outfile = word;
                job->append = token == APPEND;
            }
        } else {
            break;
        }
    }
    fputs("Syntax error\n", stderr);
    return -1;
}
