#include <errno.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
#include "shell.h"

/* Потомок запускает команду, оболочка ждёт и снова читает ввод. */
static void run_job(const struct job *job)
{
    char *const *args = job->cmds[0].args;
    pid_t pid;

    if (job->count != 1 || job->infile || job->outfile || job->background) {
        fputs("Only simple foreground commands are supported\n", stderr);
        return;
    }
    pid = fork();
    if (pid == -1) {
        perror("fork");
        return;
    }
    if (pid == 0) {
        execvp(args[0], args);
        perror(args[0]);
        _exit(127);
    }
    while (waitpid(pid, NULL, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            break;
        }
    }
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
            run_job(&job);
        }
    }
    if (status < 0) {
        perror("stdin");
        return 1;
    }
    return 0;
}
