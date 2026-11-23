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
    const char *name = (argc > 1) ? argv[1] : "Client";
    int sock_fd;
    struct sockaddr_un addr;

    /* Формируем сообщения с именем клиента */
    char msg1[256], msg2[256], msg3[256];
    snprintf(msg1, sizeof(msg1), "[%s] Hello from client!\n", name);
    snprintf(msg2, sizeof(msg2), "[%s] This is a test message.\n", name);
    snprintf(msg3, sizeof(msg3), "[%s] Unix domain sockets are awesome.\n", name);

    const char *messages[] = { msg1, msg2, msg3 };
    const size_t msg_count = sizeof(messages) / sizeof(messages[0]);

    /* Защита от SIGPIPE, если сервер закроет соединение */
    signal(SIGPIPE, SIG_IGN);

    /* 1. Создание и подключение */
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

    /* 2. Отправка данных с задержкой для наглядности мультиплексирования */
    for (size_t i = 0; i < msg_count; ++i) {
        printf("[%s] Отправляю: %s", name, messages[i]);
        if (write_all(sock_fd, messages[i], strlen(messages[i])) < 0) {
            perror("write");
            close(sock_fd);
            exit(EXIT_FAILURE);
        }
        /* Небольшая задержка, чтобы сервер успевал обрабатывать других клиентов */
        usleep(300 * 1000); /* 300 мс */
    }

    printf("[%s] Все сообщения отправлены. Закрытие соединения...\n", name);

    /* 3. Завершение */
    close(sock_fd);

    return 0;
}
