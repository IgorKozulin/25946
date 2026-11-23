#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "./socket"

/* Надёжная запись: дописывает остаток, если write записал меньше */
static ssize_t write_all(int fd, const void *buf, size_t count) {
    const char *p = (const char *)buf;
    size_t left = count;
    while (left > 0) {
        ssize_t n = write(fd, p, left);
        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno == EPIPE) {
                fprintf(stderr, "Сервер закрыл соединение (EPIPE)\n");
            }
            return -1;
        }
        p += n;
        left -= (size_t)n;
    }
    return (ssize_t)count;
}

int main(void) {
    int sock_fd;
    struct sockaddr_un addr;

    const char *messages[] = {
        "Hello World!\n",
        "This is a Test Message!!!\n",
        "Unix domain sockets are awesome.\n"
    };
    const size_t msg_count = sizeof(messages) / sizeof(messages[0]);

    /* На случай, если сервер закроет соединение раньше */
    signal(SIGPIPE, SIG_IGN);

    /* 1. Создаём сокет */
    sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    /* 2. Настраиваем адрес сервера */
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    /* 3. Подключаемся */
    if (connect(sock_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        close(sock_fd);
        exit(EXIT_FAILURE);
    }

    printf("Подключено к серверу. Отправка сообщений...\n");

    /* 4. Отправляем данные */
    for (size_t i = 0; i < msg_count; ++i) {
        printf("[CLIENT] Отправляю: %s", messages[i]);
        if (write_all(sock_fd, messages[i], strlen(messages[i])) < 0) {
            perror("write");
            close(sock_fd);
            exit(EXIT_FAILURE);
        }
    }

    printf("[CLIENT] Все сообщения отправлены. Закрытие соединения...\n");

    /* 5. Закрываем сокет — сервер получит EOF и завершится */
    close(sock_fd);

    return 0;
}
