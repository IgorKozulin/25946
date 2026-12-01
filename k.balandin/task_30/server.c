#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <signal.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "./socket"
#define OUTPUT_PATH "./output.txt"
#define BUF_SIZE 4096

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

int main(void) {
    int server_fd, client_fd;
    struct sockaddr_un addr;
    char buffer[BUF_SIZE];
    FILE *out;

    signal(SIGPIPE, SIG_IGN);

    /* 1. Удаляем старый файл сокета */
    unlink(SOCKET_PATH);

    /* 2. Создаём сокет */
    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd < 0) { perror("socket"); exit(EXIT_FAILURE); }

    /* 3. Адрес */
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    /* 4. bind */
    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); close(server_fd); exit(EXIT_FAILURE);
    }

    /* 5. listen */
    if (listen(server_fd, 5) < 0) {
        perror("listen"); close(server_fd); unlink(SOCKET_PATH); exit(EXIT_FAILURE);
    }

    printf("Сервер запущен. Ожидание подключений на %s...\n", SOCKET_PATH);
    fflush(stdout);

    /* 6. accept */
    client_fd = accept(server_fd, NULL, NULL);
    if (client_fd < 0) {
        perror("accept"); close(server_fd); unlink(SOCKET_PATH); exit(EXIT_FAILURE);
    }

    printf("Клиент подключился! Принимаю файл, результат -> %s\n", OUTPUT_PATH);
    fflush(stdout);

    /* Открываем выходной файл на запись (перезаписываем) */
    out = fopen(OUTPUT_PATH, "wb");
    if (!out) {
        perror("fopen output.txt");
        close(client_fd); close(server_fd); unlink(SOCKET_PATH);
        exit(EXIT_FAILURE);
    }

    /* 7. Читаем данные из сокета, переводим в верхний регистр,
     *    пишем в output.txt и дублируем в stdout */
    for (;;) {
        ssize_t n = read(client_fd, buffer, sizeof(buffer));
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("read");
            break;
        }
        if (n == 0) break; /* EOF — клиент закрыл соединение */

        for (ssize_t i = 0; i < n; ++i)
            buffer[i] = (char)toupper((unsigned char)buffer[i]);

        /* В файл */
        if (fwrite(buffer, 1, (size_t)n, out) != (size_t)n) {
            perror("fwrite");
            break;
        }
        /* В stdout (для наглядности) */
        if (write_all(STDOUT_FILENO, buffer, (size_t)n) < 0) {
            perror("write");
            break;
        }
    }

    fclose(out);
    printf("\nКлиент отключился. Результат сохранён в %s. Завершение.\n", OUTPUT_PATH);

    /* 8. Завершение */
    close(client_fd);
    close(server_fd);
    unlink(SOCKET_PATH);

    return 0;
}
