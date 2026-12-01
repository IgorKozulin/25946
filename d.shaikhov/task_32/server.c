#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <fcntl.h>
#include <aio.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "./socket"
#define MAX_CLIENTS 100

struct client {
    int fd;
    struct aiocb cb;
    char byte;
    int active;
    int id;
};

volatile sig_atomic_t keep_running = 1;

void stop_handler(int sig) {
    (void)sig;
    keep_running = 0;
}

int start_read(struct client *c) {
    memset(&c->cb, 0, sizeof(c->cb));

    c->cb.aio_fildes = c->fd;
    c->cb.aio_buf = &c->byte;
    c->cb.aio_nbytes = 1;
    c->cb.aio_offset = 0;
    c->cb.aio_sigevent.sigev_notify = SIGEV_NONE;

    if (aio_read(&c->cb) == -1) {
        if (errno == EAGAIN) {
            return 0;
        }
        return -1;
    }

    c->active = 1;
    return 1;
}

void close_client(struct client *c) {
    struct timespec delay = {0, 10000000};
    int error;

    if (c->fd == -1) {
        return;
    }

    if (c->active) {
        aio_cancel(c->fd, &c->cb);
        shutdown(c->fd, SHUT_RD);

        while ((error = aio_error(&c->cb)) == EINPROGRESS || error == EAGAIN) {
            nanosleep(&delay, NULL);
        }

        aio_return(&c->cb);
        c->active = 0;
    }

    close(c->fd);
    c->fd = -1;
}

int main() {
    int server_fd;
    int new_fd;
    int flags;
    int slot;
    int error;
    int connected = 0;
    int next_id = 1;
    int result = 0;

    ssize_t bytes_read;

    struct sockaddr_un addr;
    struct sigaction sa;
    struct client clients[MAX_CLIENTS];
    struct timespec delay = {0, 10000000};

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = stop_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGINT, &sa, NULL) == -1 || sigaction(SIGTERM, &sa, NULL) == -1) {
        printf("Sigaction error\n");
        return 1;
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd = -1;
        clients[i].active = 0;
    }

    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (server_fd == -1) {
        printf("Socket error\n");
        return 1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, SOCKET_PATH);

    unlink(SOCKET_PATH);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        printf("Bind error\n");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 5) == -1) {
        printf("Listen error\n");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    flags = fcntl(server_fd, F_GETFL, 0);

    if (flags == -1 || fcntl(server_fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        printf("Fcntl error\n");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    printf("[SERVER] AIO server started on %s\n", SOCKET_PATH);
    printf("[SERVER] Press Ctrl+C to stop.\n");
    fflush(stdout);

    while (keep_running) {
        while (keep_running) {
            new_fd = accept(server_fd, NULL, NULL);

            if (new_fd == -1) {
                if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                    printf("Accept error\n");
                }
                break;
            }

            slot = -1;

            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (clients[i].fd == -1) {
                    slot = i;
                    break;
                }
            }

            if (slot == -1) {
                printf("[SERVER] Too many clients\n");
                close(new_fd);
                continue;
            }

            flags = fcntl(new_fd, F_GETFL, 0);

            if (flags == -1 || fcntl(new_fd, F_SETFL, flags & ~O_NONBLOCK) == -1) {
                printf("Client fcntl error\n");
                close(new_fd);
                continue;
            }

            clients[slot].fd = new_fd;
            clients[slot].active = 0;
            clients[slot].id = next_id++;
            connected++;

            printf("\n[SERVER] Client %d connected (slot=%d, fd=%d). Total: %d\n", clients[slot].id, slot, new_fd, connected);
            fflush(stdout);
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].fd == -1) {
                continue;
            }

            if (!clients[i].active) {
                if (start_read(&clients[i]) == -1) {
                    printf("\n[SERVER] AIO read start error for client %d\n", clients[i].id);
                    close_client(&clients[i]);
                    connected--;
                }
                continue;
            }

            error = aio_error(&clients[i].cb);

            if (error == EINPROGRESS || error == EAGAIN) {
                continue;
            }

            bytes_read = aio_return(&clients[i].cb);
            clients[i].active = 0;

            if (error != 0 || bytes_read == -1) {
                printf("\n[SERVER] Read error for client %d\n", clients[i].id);
                close_client(&clients[i]);
                connected--;
                continue;
            }

            if (bytes_read == 0) {
                printf("\n[SERVER] Client %d disconnected (EOF). Remaining: %d\n", clients[i].id, connected - 1);
                close_client(&clients[i]);
                connected--;
                continue;
            }

            clients[i].byte = toupper((unsigned char)clients[i].byte);

            if (write(STDOUT_FILENO, &clients[i].byte, 1) != 1) {
                printf("\nWrite error\n");
                keep_running = 0;
                result = 1;
                break;
            }
        }

        if (keep_running) {
            nanosleep(&delay, NULL);
        }
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        close_client(&clients[i]);
    }

    close(server_fd);
    unlink(SOCKET_PATH);

    printf("\n[SERVER] Server stopped.\n");

    return result;
}

