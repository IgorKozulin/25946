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

#define MODE_UNKNOWN     0
#define MODE_COUNT_DOTS  1
#define MODE_UPPER       2

static volatile sig_atomic_t keep_running = 1;

static void on_signal(int sig) { (void)sig; keep_running = 0; }

struct client {
    int fd;
    struct aiocb cb;
    char byte;
    int active;
    int id;
    int mode;
    long dot_count;
};

static int arm_read(struct client *c) {
    memset(&c->cb, 0, sizeof(c->cb));
    c->cb.aio_fildes = c->fd;
    c->cb.aio_buf    = &c->byte;
    c->cb.aio_nbytes = 1;           /* Solaris: иначе aio_read ждёт полный буфер */
    c->cb.aio_offset = 0;
    c->cb.aio_sigevent.sigev_notify = SIGEV_NONE;

    if (aio_read(&c->cb) == -1) {
        if (errno == EAGAIN || errno == EINPROGRESS) return 0;
        return -1;
    }
    return 0;
}

static void release_client(struct client *c, int *active_count, const char *reason) {
    if (c->fd >= 0) {
        aio_cancel(c->fd, &c->cb);
        close(c->fd);
        c->fd = -1;
    }
    c->active = 0;
    (*active_count)--;
    printf("[СЕРВЕР] Клиент %d отключён (%s). Осталось: %d\n",
           c->id, reason, *active_count);
    fflush(stdout);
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

    for (int i = 0; i < MAX_CLIENTS; ++i) {
        clients[i].fd = -1;
        clients[i].active = 0;
        clients[i].id = 0;
        clients[i].mode = MODE_UNKNOWN;
        clients[i].dot_count = 0;
        memset(&clients[i].cb, 0, sizeof(clients[i].cb));
    }

    unlink(SOCKET_PATH);

    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd < 0) { perror("socket"); exit(EXIT_FAILURE); }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); close(server_fd); exit(EXIT_FAILURE);
    }
    if (listen(server_fd, 5) < 0) {
        perror("listen"); close(server_fd); unlink(SOCKET_PATH); exit(EXIT_FAILURE);
    }

    /* Слушающий сокет неблокирующий — чтобы accept не висел */
    cflags = fcntl(server_fd, F_GETFL, 0);
    if (cflags >= 0) fcntl(server_fd, F_SETFL, cflags | O_NONBLOCK);

    printf("[СЕРВЕР] AIO-сервер запущен на %s\n", SOCKET_PATH);
    printf("[СЕРВЕР] Режимы: 'C' = подсчёт точек, 'U' = upper-case. Ctrl+C — стоп.\n");
    fflush(stdout);

    while (keep_running) {
        /* --- 1. Приём подключений --- */
        for (;;) {
            int new_fd = accept(server_fd, NULL, NULL);
            if (new_fd < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                if (errno == EINTR) continue;
                perror("accept"); break;
            }

            int slot = -1;
            for (int i = 0; i < MAX_CLIENTS; ++i)
                if (clients[i].fd == -1) { slot = i; break; }
            if (slot < 0) {
                fprintf(stderr, "[СЕРВЕР] Нет слотов. Отклоняем fd=%d\n", new_fd);
                close(new_fd); continue;
            }

            /* КРИТИЧНО: клиентский fd должен быть блокирующим для Solaris AIO */
            int cf = fcntl(new_fd, F_GETFL, 0);
            if (cf >= 0) fcntl(new_fd, F_SETFL, cf & ~O_NONBLOCK);

            struct client *c = &clients[slot];
            c->fd = new_fd;
            c->id = next_id++;
            c->active = 1;
            c->mode = MODE_UNKNOWN;
            c->dot_count = 0;
            active_count++;

            if (arm_read(c) < 0) {
                perror("arm_read");
                close(c->fd); c->fd = -1; c->active = 0; active_count--;
                continue;
            }

            printf("[СЕРВЕР] Клиент %d подключён (slot=%d fd=%d). Всего: %d\n",
                   c->id, slot, new_fd, active_count);
            fflush(stdout);
        }

        /* --- 2. Опрос AIO --- */
        for (int i = 0; i < MAX_CLIENTS; ++i) {
            struct client *c = &clients[i];
            if (!c->active || c->fd < 0) continue;

            int err = aio_error(&c->cb);
            if (err == EINPROGRESS || err == EAGAIN) continue;

            if (err == ECANCELED) { release_client(c, &active_count, "canceled"); continue; }

            if (err != 0) {
                fprintf(stderr, "[СЕРВЕР] AIO error у клиента %d: %s\n",
                        c->id, strerror(err));
                release_client(c, &active_count, "aio error");
                continue;
            }

            ssize_t n = aio_return(&c->cb);
            if (n > 0) {
                unsigned char ch = (unsigned char)c->byte;

                /* Первый байт задаёт режим */
                if (c->mode == MODE_UNKNOWN) {
                    if (ch == 'C') {
                        c->mode = MODE_COUNT_DOTS;
                        printf("[СЕРВЕР] Клиент %d: режим COUNT_DOTS\n", c->id);
                    } else if (ch == 'U') {
                        c->mode = MODE_UPPER;
                        printf("[СЕРВЕР] Клиент %d: режим UPPER\n", c->id);
                    } else {
                        fprintf(stderr, "[СЕРВЕР] Клиент %d: неизвестный режим '%c', отключаем\n",
                                c->id, ch);
                        release_client(c, &active_count, "bad mode");
                        continue;
                    }
                    fflush(stdout);
                } else if (c->mode == MODE_COUNT_DOTS) {
                    if (ch == '.') c->dot_count++;
                } else if (c->mode == MODE_UPPER) {
                    char up = (char)toupper(ch);
                    if (write(STDOUT_FILENO, &up, 1) < 0) perror("write");
                }

                if (arm_read(c) < 0) {
                    perror("arm_read");
                    release_client(c, &active_count, "arm_read error");
                }
            } else if (n == 0) {
                /* EOF */
                if (c->mode == MODE_COUNT_DOTS) {
                    printf("\n[СЕРВЕР] Клиент %d: точек в файле = %ld\n",
                           c->id, c->dot_count);
                }
                release_client(c, &active_count, "EOF");
            } else {
                release_client(c, &active_count, "read error");
            }
        }

        usleep(10000); /* 10 мс — не грузим CPU */
    }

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
