#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#include "local_socket.h"

#define MAX_CLIENTS 32

static void add_client(struct pollfd fds[])
{
    int i, client = accept(fds[0].fd, NULL, NULL);

    if (client == -1) {
        if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) perror("accept");
        return;
    }
    for (i = 1; i <= MAX_CLIENTS; ++i) {
        if (fds[i].fd == -1) {
            fds[i].fd = client;
            fds[i].events = POLLIN;
            fds[i].revents = 0;
            return;
        }
    }
    fputs("Too many clients\n", stderr);
    close(client);
}

static int receive_ready(struct pollfd *client)
{
    char buffer[1024];
    ssize_t count = read(client->fd, buffer, sizeof(buffer));

    if (count > 0) return print_upper(buffer, (size_t)count);
    if (count == -1) {
        if (errno == EINTR) return 0;
        perror("read client");
    }
    close(client->fd);
    client->fd = -1;
    return 0;
}

int main(void)
{
    const char *path = socket_path();
    struct pollfd fds[MAX_CLIENTS + 1];
    int i, result = 0;

    if (install_handlers() == -1) return 1;
    fds[0].fd = listen_local(path);
    if (fds[0].fd == -1) return 1;
    fds[0].events = POLLIN;
    for (i = 1; i <= MAX_CLIENTS; ++i) {
        fds[i].fd = -1;
        fds[i].events = 0;
    }

    /* poll ждёт общую готовность. Тихий клиент не задерживает остальных. */
    while (!stopping) {
        int ready = poll(fds, MAX_CLIENTS + 1, 200);
        if (ready == -1) {
            if (errno == EINTR) continue;
            perror("poll");
            result = 1;
            break;
        }
        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fputs("Listener stopped\n", stderr);
            result = 1;
            break;
        }
        for (i = 1; i <= MAX_CLIENTS; ++i) {
            if (fds[i].fd != -1 && fds[i].revents && receive_ready(&fds[i]) == -1) {
                result = 1;
                stopping = 1;
                break;
            }
        }
        if (!stopping && (fds[0].revents & POLLIN)) add_client(fds);
    }
    for (i = 0; i <= MAX_CLIENTS; ++i) {
        if (fds[i].fd != -1) close(fds[i].fd);
    }
    unlink(path);
    return result;
}
