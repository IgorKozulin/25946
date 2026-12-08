#include <unistd.h>
#include <stdio.h>
#include "shell.h"

/* На этом этапе показываем, как оболочка разобрала ввод. */
static void show_job(const struct job *job)
{
    size_t i;
    for (i = 0; i < job->count; ++i) {
        char *const *arg = job->cmds[i].args;
        printf("Command %zu:", i + 1);
        while (*arg != NULL) {
            printf(" [%s]", *arg++);
        }
        putchar('\n');
    }
    if (job->infile) printf("Input: %s\n", job->infile);
    if (job->outfile) printf("Output (%s): %s\n", job->append ? "append" : "replace", job->outfile);
    printf("Mode: %s\n", job->background ? "background" : "foreground");
}

int main(void)
{
    char line[LINE_SIZE];
    const int interactive = isatty(STDIN_FILENO);
    int status;

    while ((status = promptline(line, interactive)) > 0) {
        char words[LINE_SIZE], *storage = words;
        const char *input = line;
        struct job job;

        while (parseline(&input, &storage, &job) > 0) {
            show_job(&job);
        }
    }
    if (status < 0) {
        perror("stdin");
        return 1;
    }
    return 0;
}
