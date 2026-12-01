#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <poll.h>

#define SOCKET_PATH "./socket"
#define MAX_CLIENTS 64
#define BUF_SIZE 4096

static volatile sig_atomic_t stop = 0;

static void on_sigint(int sig) {
    (void)sig;
    stop = 1;
}

/* Надёжная запись в stdout: дописывает остаток */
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

/* Вывод префикса и данных, преобразованных в верхний регистр */
static void print_upper(int client_fd, const char *buf, ssize_t n) {
    char out[BUF_SIZE + 64];
    int len = snprintf(out, sizeof(out), "[Клиент %d]: ", client_fd);
    if (len < 0) return;

    /* Копируем данные с переводом в верхний регистр */
    for (ssize_t i = 0; i < n && (size_t)(len + i) < sizeof(out) - 1; ++i)
        out[len + i] = (char)toupper((unsigned char)buf[i]);
    len += (int)n;

    /* Добавляем перевод строки, если его нет */
    if (len > 0 && out[len - 1] != '\n' && (size_t)len < sizeof(out) - 1)
        out[len++] = '\n';

    if (write_all(STDOUT_FILENO, out, (size_t)len) < 0)
        perror("write");
}

int main(void) {
    int server_fd;
    struct sockaddr_un addr;
    struct pollfd fds[MAX_CLIENTS + 1];
    int nfds = 1;      /* количество активных элементов в fds */
    int active = 0;    /* количество подключённых клиентов */
    char buffer[BUF_SIZE];

    signal(SIGPIPE, SIG_IGN);   /* не падаем при записи в закрытый сокет */
    signal(SIGINT, on_sigint);  /* корректное завершение по Ctrl+C */

    /* 1. Удаляем старый файл сокета */
    unlink(SOCKET_PATH);

    /* 2. Создаём сокет */
    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    /* 3. Привязка и прослушивание */
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    if (listen(server_fd, 5) < 0) {
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        exit(EXIT_FAILURE);
    }

    /* 4. Инициализация массива poll */
    for (int i = 0; i <= MAX_CLIENTS; ++i) {
        fds[i].fd = -1;
        fds[i].events = 0;
        fds[i].revents = 0;
    }
    fds[0].fd = server_fd;
    fds[0].events = POLLIN;

    printf("[СЕРВЕР] Запущен. Ожидание подключений на %s...\n", SOCKET_PATH);
    printf("[СЕРВЕР] Нажмите Ctrl+C для остановки.\n");
    fflush(stdout);

    /* 5. Главный цикл мультиплексирования */
    while (!stop) {
        int ready = poll(fds, (nfds_t)nfds, 1000); /* timeout 1 сек для проверки stop */
        if (ready < 0) {
            if (errno == EINTR) continue; /* прервано сигналом */
            perror("poll");
            break;
        }
        if (ready == 0) continue; /* таймаут — проверяем stop и продолжаем */

        for (int i = 0; i < nfds; ++i) {
            if (fds[i].fd == -1) continue;
            if (!(fds[i].revents & POLLIN)) continue;

            if (fds[i].fd == server_fd) {
                /* --- Новое подключение --- */
                int client_fd = accept(server_fd, NULL, NULL);
                if (client_fd < 0) {
                    if (errno == EINTR) continue;
                    perror("accept");
                    continue;
                }

                /* Ищем свободный слот */
                int slot = -1;
                for (int j = 1; j <= MAX_CLIENTS; ++j) {
                    if (fds[j].fd == -1) { slot = j; break; }
                }
                if (slot < 0) {
                    fprintf(stderr, "[СЕРВЕР] Достигнут лимит клиентов (%d). Отклоняем fd=%d\n",
                            MAX_CLIENTS, client_fd);
                    close(client_fd);
                    continue;
                }

                fds[slot].fd = client_fd;
                fds[slot].events = POLLIN;
                if (slot >= nfds) nfds = slot + 1;
                active++;

                printf("[СЕРВЕР] Новый клиент подключен (fd=%d). Всего: %d\n",
                       client_fd, active);
                fflush(stdout);
            } else {
                /* --- Данные от клиента --- */
                int client_fd = fds[i].fd;
                ssize_t n = read(client_fd, buffer, sizeof(buffer));
                if (n > 0) {
                    print_upper(client_fd, buffer, n);
                } else if (n == 0) {
                    /* EOF — клиент отключился */
                    printf("[СЕРВЕР] Клиент %d отключился.\n", client_fd);
                    close(client_fd);
                    fds[i].fd = -1;
                    fds[i].events = 0;
                    active--;
                    printf("[СЕРВЕР] Осталось клиентов: %d\n", active);
                    fflush(stdout);
                } else {
                    /* Ошибка read */
                    if (errno == EINTR) continue;
                    perror("read");
                    printf("[СЕРВЕР] Ошибка чтения от клиента %d. Отключаем.\n", client_fd);
                    close(client_fd);
                    fds[i].fd = -1;
                    fds[i].events = 0;
                    active--;
                }
            }
        }

        /* Оптимизация nfds: сдвигаем границу влево, если хвост пуст */
        while (nfds > 1 && fds[nfds - 1].fd == -1)
            nfds--;
    }

    /* 6. Завершение */
    printf("\n[СЕРВЕР] Завершение работы...\n");
    for (int i = 0; i < nfds; ++i) {
        if (fds[i].fd != -1)
            close(fds[i].fd);
    }
    unlink(SOCKET_PATH);
    printf("[СЕРВЕР] Файл сокета удалён. Выход.\n");

    return 0;
}
