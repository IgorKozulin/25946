#include <stdio.h>
#include <stdlib.h>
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
#define LINE_SIZE 1024

volatile sig_atomic_t keep_running = 1;

struct client {
    int fd;
    int active;
    struct aiocb cb;
    char read_char;
    char line[LINE_SIZE];
    size_t line_len;
    int id;
};

struct client clients[MAX_CLIENTS];

int client_count = 0;
int next_client_id = 1;

void handle_signal(int sig)
{
    (void)sig;
    keep_running = 0;
}

void close_client(int index)
{
    if (clients[index].fd != -1) {
        close(clients[index].fd);
        clients[index].fd = -1;
        clients[index].active = 0;
        client_count--;
    }
}

int arm_read(int index)
{
    struct client *c = &clients[index];

    memset(&c->cb, 0, sizeof(c->cb));

    c->cb.aio_fildes = c->fd;
    c->cb.aio_buf = &c->read_char;
    c->cb.aio_nbytes = 1;
    c->cb.aio_offset = 0;
    c->cb.aio_sigevent.sigev_notify = SIGEV_NONE;

    if (aio_read(&c->cb) == -1) {
        perror("aio_read");
        return -1;
    }

    c->active = 1;

    return 0;
}

int main(void)
{
    int server_fd;
    struct sockaddr_un server_addr;

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));

    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);

    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    signal(SIGPIPE, SIG_IGN);

    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd = -1;
        clients[i].active = 0;
    }

    unlink(SOCKET_PATH);

    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (server_fd == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sun_family = AF_UNIX;

    strncpy(server_addr.sun_path, SOCKET_PATH,
            sizeof(server_addr.sun_path) - 1);

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("bind");
        close(server_fd);
        unlink(SOCKET_PATH);
        return EXIT_FAILURE;
    }

    if (listen(server_fd, MAX_CLIENTS) == -1) {
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        return EXIT_FAILURE;
    }

    int flags = fcntl(server_fd, F_GETFL, 0);

    if (flags == -1 || fcntl(server_fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        perror("fcntl");
        close(server_fd);
        unlink(SOCKET_PATH);
        return EXIT_FAILURE;
    }

    printf("[SERVER] AIO-server running on %s\n", SOCKET_PATH);
    printf("[SERVER] Ctrl+C for stopping.\n");
    fflush(stdout);

    while (keep_running) {

        while (keep_running) {

            int new_fd = accept(server_fd, NULL, NULL);

            if (new_fd == -1) {
                if (errno == EAGAIN || errno == EWOULDBLOCK)
                    break;

                if (errno == EINTR)
                    continue;

                perror("accept");
                break;
            }

            int cflags = fcntl(new_fd, F_GETFL, 0);

            if (cflags == -1 ||
                fcntl(new_fd, F_SETFL,
                      cflags & ~O_NONBLOCK) == -1) {

                perror("fcntl client");
                close(new_fd);
                continue;
            }

            int slot = -1;

            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (clients[i].fd == -1) {
                    slot = i;
                    break;
                }
            }

            if (slot == -1) {
                printf("[SERVER] Client limit reached.\n");
                close(new_fd);
                continue;
            }

            clients[slot].fd = new_fd;
            clients[slot].id = next_client_id++;
            clients[slot].active = 0;
            clients[slot].line_len = 0;

            client_count++;

            printf("[SERVER] Client %d connected (slot=%d fd=%d). Total: %d\n",
                   clients[slot].id, slot, new_fd, client_count);

            if (arm_read(slot) == -1) {
                close_client(slot);
                continue;
            }

            fflush(stdout);
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {

            if (clients[i].fd == -1 || !clients[i].active) {
                continue;
            }

            int error = aio_error(&clients[i].cb);

            if (error == EINPROGRESS || error == EAGAIN) {
                continue;
            }

            int client_id = clients[i].id;

            ssize_t bytes_read = aio_return(&clients[i].cb);

            clients[i].active = 0;

            if (error != 0) {

                if (error != ECANCELED) {
                    fprintf(stderr, "[SERVER] Client error %d: %s\n", client_id, strerror(error));
                }

                close_client(i);
                continue;
            }

            if (bytes_read == 0) {

                printf("[SERVER] Client %d disconnected (EOF). Remaining: %d\n", client_id, client_count - 1);

                close_client(i);
                fflush(stdout);
                continue;
            }

            if (bytes_read < 0) {
                printf("[SERVER] Client read error %d.\n", client_id);

                close_client(i);
                continue;
            }

            char ch = (char)toupper(
                (unsigned char)clients[i].read_char
            );

            if (ch == '\n' || clients[i].line_len >= LINE_SIZE - 1) {

                clients[i].line[clients[i].line_len] = '\0';

                printf("[Client %d] %s\n", clients[i].id, clients[i].line);

                fflush(stdout);

                clients[i].line_len = 0;

            } else {
                clients[i].line[clients[i].line_len++] = ch;
            }

            if (arm_read(i) == -1) {
                close_client(i);
            }
        }

        struct timespec delay;
        delay.tv_sec = 0;
        delay.tv_nsec = 10000000L;

        nanosleep(&delay, NULL);
    }

    printf("\n[SERVER] Shutting down...\n");

    for (int i = 0; i < MAX_CLIENTS; i++) {

        if (clients[i].fd == -1)
            continue;

        if (clients[i].active) {

            aio_cancel(clients[i].fd, &clients[i].cb);

            int error;
            do {
                error = aio_error(&clients[i].cb);

                if (error == EINPROGRESS || error == EAGAIN) {
                    struct timespec delay = {0, 10000000L};
                    nanosleep(&delay, NULL);
                }

            } while (error == EINPROGRESS || error == EAGAIN);

            aio_return(&clients[i].cb);
        }

        close(clients[i].fd);
        clients[i].fd = -1;
        clients[i].active = 0;
    }

    close(server_fd);
    unlink(SOCKET_PATH);

    printf("[SERVER] Server stopped.\n");

    return EXIT_SUCCESS;
}
