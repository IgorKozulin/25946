#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "./socket"
#define BUF_SIZE 4096

static ssize_t write_all(int fd, const void *buf, size_t count) {
    const char *p = (const char *)buf;
    size_t left = count;
    while (left > 0) {
        ssize_t n = write(fd, p, left);
        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno == EPIPE) fprintf(stderr, "Сервер закрыл соединение (EPIPE)\n");
            return -1;
        }
        p += n;
        left -= (size_t)n;
    }
    return (ssize_t)count;
}

int main(int argc, char *argv[]) {
    const char *input_path = (argc > 1) ? argv[1] : "input.txt";
    int sock_fd;
    struct sockaddr_un addr;
    char buffer[BUF_SIZE];
    FILE *in;
    ssize_t n;

    signal(SIGPIPE, SIG_IGN);

    /* Открываем входной файл */
    in = fopen(input_path, "rb");
    if (!in) {
        perror("fopen input");
        exit(EXIT_FAILURE);
    }

    /* 1. Создаём сокет */
    sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock_fd < 0) { perror("socket"); fclose(in); exit(EXIT_FAILURE); }

    /* 2. Адрес сервера */
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    /* 3. connect */
    if (connect(sock_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect"); close(sock_fd); fclose(in); exit(EXIT_FAILURE);
    }

    printf("Подключено к серверу. Отправляю файл %s...\n", input_path);

    /* 4. Читаем файл блоками и шлём в сокет */
    while ((n = fread(buffer, 1, sizeof(buffer), in)) > 0) {
        if (write_all(sock_fd, buffer, (size_t)n) < 0) {
            perror("write"); fclose(in); close(sock_fd); exit(EXIT_FAILURE);
        }
    }
    if (ferror(in)) perror("fread");

    fclose(in);
    printf("Файл отправлен. Закрытие соединения...\n");

    /* 5. Закрываем сокет — сервер получит EOF и сохранит output.txt */
    close(sock_fd);

    return 0;
}
