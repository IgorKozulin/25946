#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <fcntl.h>
#include <aio.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "./socket"
#define MAX_CLIENTS 100

static volatile sig_atomic_t keep_running = 1;

static void on_signal(int sig) {
    (void)sig;
    keep_running = 0;
}

/* Структура клиента: fd + заявка AIO + однобайтовый буфер */
struct client {
    int fd;               /* -1 = слот свободен */
    struct aiocb cb;
    char byte;
    int active;
    int id;
};

/* Постановка заявки на чтение 1 байта */
static int arm_read(struct client *c) {
    memset(&c->cb, 0, sizeof(c->cb));
    c->cb.aio_fildes = c->fd;
    c->cb.aio_buf = &c->byte;
    c->cb.aio_nbytes = 1;       /* Solaris: иначе aio_read ждёт полного буфера */
    c->cb.aio_offset = 0;
    c->cb.aio_sigevent.sigev_notify = SIGEV_NONE; /* опрос через aio_error() */

    if (aio_read(&c->cb) == -1) {
        /* EAGAIN / EINPROGRESS — это НЕ ошибка, заявка поставлена */
        if (errno == EAGAIN || errno == EINPROGRESS)
            return 0;
        return -1;
    }
    return 0;
}

/* Освобождение слота клиента */
static void release_client(struct client *c, int *active_count) {
    if (c->fd >= 0) {
        aio_cancel(c->fd, &c->cb);
        close(c->fd);
        c->fd = -1;
    }
    c->active = 0;
    (*active_count)--;
}

int main(void) {
    int server_fd;
    struct sockaddr_un addr;
    struct client clients[MAX_CLIENTS];
    int active_count = 0;
    int next_id = 1;
    int cflags;

    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    /* Инициализация слотов */
    for (int i = 0; i < MAX_CLIENTS; ++i) {
        clients[i].fd = -1;
        clients[i].active = 0;
        clients[i].id = 0;
        memset(&clients[i].cb, 0, sizeof(clients[i].cb));
    }

    /* Удаляем старый файл сокета */
    unlink(SOCKET_PATH);

    /* Создаём сокет */
    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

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

    /* Слушающий сокет — неблокирующий, чтобы accept не висел в цикле */
    cflags = fcntl(server_fd, F_GETFL, 0);
    if (cflags >= 0)
        fcntl(server_fd, F_SETFL, cflags | O_NONBLOCK);

    printf("[СЕРВЕР] AIO-сервер запущен на %s\n", SOCKET_PATH);
    printf("[СЕРВЕР] Ctrl+C для остановки.\n");
    fflush(stdout);

    /* Главный цикл */
    while (keep_running) {
        /* --- 1. Приём подключений --- */
        for (;;) {
            int new_fd = accept(server_fd, NULL, NULL);
            if (new_fd < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK)
                    break;          /* больше нет ожидающих подключений */
                if (errno == EINTR)
                    continue;
                perror("accept");
                break;
            }

            /* Ищем свободный слот */
            int slot = -1;
            for (int i = 0; i < MAX_CLIENTS; ++i) {
                if (clients[i].fd == -1) { slot = i; break; }
            }
            if (slot < 0) {
                fprintf(stderr, "[СЕРВЕР] Нет свободных слотов. Отклоняем fd=%d\n", new_fd);
                close(new_fd);
                continue;
            }

            /* КРИТИЧЕСКИЙ ШАГ: сбрасываем O_NONBLOCK у клиентского fd.
             * POSIX AIO на Solaris работает только с блокирующими сокетами. */
            int cf = fcntl(new_fd, F_GETFL, 0);
            if (cf >= 0)
                fcntl(new_fd, F_SETFL, cf & ~O_NONBLOCK);

            struct client *c = &clients[slot];
            c->fd = new_fd;
            c->id = next_id++;
            c->active = 1;
            active_count++;

            if (arm_read(c) < 0) {
                perror("arm_read");
                close(c->fd);
                c->fd = -1;
                c->active = 0;
                active_count--;
                continue;
            }

            printf("[СЕРВЕР] Клиент %d подключён (slot=%d fd=%d). Всего: %d\n",
                   c->id, slot, new_fd, active_count);
            fflush(stdout);
        }

        /* --- 2. Опрос завершения заявок AIO --- */
        for (int i = 0; i < MAX_CLIENTS; ++i) {
            struct client *c = &clients[i];
            if (!c->active || c->fd < 0)
                continue;

            int err = aio_error(&c->cb);

            if (err == EINPROGRESS || err == EAGAIN)
                continue;                    /* заявка ещё не готова */

            if (err == ECANCELED) {
                /* Отменена нами же при завершении — просто освобождаем */
                release_client(c, &active_count);
                continue;
            }

            if (err != 0) {
                fprintf(stderr, "[СЕРВЕР] Ошибка AIO у клиента %d: %s\n",
                        c->id, strerror(err));
                printf("[СЕРВЕР] Клиент %d отключён (ошибка). Осталось: %d\n",
                       c->id, active_count - 1);
                fflush(stdout);
                release_client(c, &active_count);
                continue;
            }

            /* Успешное завершение */
            ssize_t n = aio_return(&c->cb);
            if (n > 0) {
                char ch = (char)toupper((unsigned char)c->byte);
                if (write(STDOUT_FILENO, &ch, 1) < 0) {
                    perror("write");
                }
                /* Перевзводим заявку на следующий байт */
                if (arm_read(c) < 0) {
                    perror("arm_read");
                    printf("[СЕРВЕР] Клиент %d отключён (ошибка arm_read). Осталось: %d\n",
                           c->id, active_count - 1);
                    fflush(stdout);
                    release_client(c, &active_count);
                }
            } else if (n == 0) {
                /* EOF — клиент закрыл соединение */
                printf("\n[СЕРВЕР] Клиент %d отключился (EOF). Осталось: %d\n",
                       c->id, active_count - 1);
                fflush(stdout);
                release_client(c, &active_count);
            } else {
                /* n == -1: ошибка чтения */
                fprintf(stderr, "[СЕРВЕР] read error у клиента %d: %s\n",
                        c->id, strerror(errno));
                printf("[СЕРВЕР] Клиент %d отключён (read error). Осталось: %d\n",
                       c->id, active_count - 1);
                fflush(stdout);
                release_client(c, &active_count);
            }
        }

        /* Пауза, чтобы не крутить CPU вхолостую */
        usleep(10000); /* 10 мс */
    }

    /* --- Завершение --- */
    printf("\n[СЕРВЕР] Завершение работы...\n");
    for (int i = 0; i < MAX_CLIENTS; ++i) {
        if (clients[i].fd >= 0) {
            aio_cancel(clients[i].fd, &clients[i].cb);
            close(clients[i].fd);
            clients[i].fd = -1;
        }
    }
    close(server_fd);
    unlink(SOCKET_PATH);
    printf("[СЕРВЕР] Файл сокета удалён. Выход.\n");

    return 0;
}
