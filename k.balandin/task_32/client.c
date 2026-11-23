#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "./socket"

/* Надёжная запись: дописывает остаток */
static ssize_t write_all(int fd, const void *buf, size_t count) {
    const char *p = (const char *)buf;
    size_t left = count;
    while (left > 0) {
        ssize_t n = write(fd, p, left);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        p += n;
        left -= (size_t)n;
    }
    return (ssize_t)count;
}

int main(int argc, char *argv[]) {
    const char *name = (argc > 1) ? argv[1] : "client";
    int sock_fd;
    struct sockaddr_un addr;

    const char *messages[] = {
        "hello from client\n",
        "this is a test message\n",
        "asynchronous io is awesome\n"
    };
    const size_t msg_count = sizeof(messages) / sizeof(messages[0]);

    /* Не падаем, если сервер закроет соединение раньше */
    signal(SIGPIPE, SIG_IGN);

    sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (connect(sock_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        close(sock_fd);
        exit(EXIT_FAILURE);
    }

    printf("[%s] Подключено к серверу. Отправка сообщений...\n", name);

    for (size_t i = 0; i < msg_count; ++i) {
        char buf[512];
        int len = snprintf(buf, sizeof(buf), "[%s] %s", name, messages[i]);
        if (len < 0 || (size_t)len >= sizeof(buf)) {
            fprintf(stderr, "Сообщение слишком длинное\n");
            continue;
        }

        printf("[%s] Отправляю: %s", name, buf);
        if (write_all(sock_fd, buf, (size_t)len) < 0) {
            perror("write");
            close(sock_fd);
            exit(EXIT_FAILURE);
        }

        /* Задержка, чтобы наглядно показать параллельную обработку */
        usleep(500000); /* 0.5 сек */
    }

    printf("[%s] Все сообщения отправлены. Закрытие соединения...\n", name);

    close(sock_fd);

    return 0;
}
