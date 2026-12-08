#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "local_socket.h"

/* В терминале отправляем пример, из конвейера берём переданный текст. */
static int send_demo(int fd, const char *name)
{
    const char *messages[] = {"hello from client\n", "this is a test message\n", "local sockets work\n"};
    const struct timespec delay = {0, 300000000L};
    size_t i;

    for (i = 0; i < sizeof(messages) / sizeof(messages[0]); ++i) {
        if (name != NULL && (write_all(fd, "[", 1) == -1 ||
            write_all(fd, name, strlen(name)) == -1 || write_all(fd, "] ", 2) == -1)) {
            return -1;
        }
        if (write_all(fd, messages[i], strlen(messages[i])) == -1) {
            return -1;
        }
        nanosleep(&delay, NULL);
    }
    return 0;
}

static int send_input(int fd)
{
    char buffer[1024];

    for (;;) {
        ssize_t count = read(STDIN_FILENO, buffer, sizeof(buffer));
        if (count == -1 && errno == EINTR) continue;
        if (count == -1) return -1;
        if (count == 0) return 0;
        if (write_all(fd, buffer, (size_t)count) == -1) return -1;
    }
}

int main(int argc, char **argv)
{
    int fd, result;

    if (argc > 2) {
        fprintf(stderr, "Usage: %s [name]\n", argv[0]);
        return 1;
    }
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return 1;
    }
    fd = connect_local(socket_path());
    if (fd == -1) return 1;
    result = isatty(STDIN_FILENO) || argc == 2 ? send_demo(fd, argv[1]) : send_input(fd);
    if (result == -1) perror("send");
    close(fd); /* Сервер получает EOF, когда клиент закрывает соединение. */
    return result == -1;
}
