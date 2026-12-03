#include <aio.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "local_socket.h"

#define MAX_CLIENTS 32

struct client {
    int fd;
    int pending;
    struct aiocb read;
    char byte;
    char line[512];
    size_t used;
};

static const struct timespec idle = {0, 1000000L};

/* Для каждого клиента держим одну заявку. Один байт достаточен для завершения. */
static int start_read(struct client *client)
{
    memset(&client->read, 0, sizeof(client->read));
    client->read.aio_fildes = client->fd;
    client->read.aio_buf = &client->byte;
    client->read.aio_nbytes = 1;
    client->read.aio_sigevent.sigev_notify = SIGEV_NONE;
    if (aio_read(&client->read) == -1) {
        if (errno == EAGAIN || errno == EINTR) return 0;
        perror("aio_read");
        return -1;
    }
    client->pending = 1;
    return 1;
}

static int flush_line(struct client *client)
{
    int result = print_upper(client->line, client->used);
    client->used = 0;
    return result;
}

static void close_client(struct client *client)
{
    if (client->pending) {
        /* shutdown будит чтение, если уже начатую заявку нельзя отменить. */
        shutdown(client->fd, SHUT_RDWR);
        aio_cancel(client->fd, &client->read);
        while (aio_error(&client->read) == EINPROGRESS) {
            nanosleep(&idle, NULL);
        }
        aio_return(&client->read);
    }
    close(client->fd);
    client->fd = -1;
    client->pending = 0;
}

/* Забираем результат ровно один раз и отправляем следующую заявку на чтение. */
static int complete_read(struct client *client)
{
    int error;
    ssize_t count;

    if (!client->pending) {
        int queued = start_read(client);
        if (queued == -1) {
            close_client(client);
            return 1;
        }
        return queued;
    }
    error = aio_error(&client->read);
    if (error == EINPROGRESS) return 0;
    count = aio_return(&client->read);
    client->pending = 0;
    if (count > 0 && error == 0) {
        client->line[client->used++] = client->byte;
        if ((client->byte == '\n' || client->used == sizeof(client->line)) &&
            flush_line(client) == -1) return -1;
        if (start_read(client) == -1) close_client(client);
        return 1;
    }
    if (error == EAGAIN || error == EINTR) return 0;
    if (error != 0 || count == -1) {
        if (error > 0) errno = error;
        perror("aio read result");
    }
    if (client->used != 0 && flush_line(client) == -1) return -1;
    close_client(client);
    return 1;
}

static int add_client(int server, struct client clients[])
{
    int i, fd = accept(server, NULL, NULL);

    if (fd == -1) {
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) return 0;
        perror("accept");
        return -1;
    }
    for (i = 0; i < MAX_CLIENTS; ++i) {
        if (clients[i].fd == -1) {
            if (set_blocking(fd, 1) == -1) {
                close(fd);
                return 0;
            }
            clients[i].fd = fd;
            clients[i].used = 0;
            return 1;
        }
    }
    fputs("Too many clients\n", stderr);
    close(fd);
    return 0;
}

int main(void)
{
    const char *path = socket_path();
    struct client clients[MAX_CLIENTS] = {{0}};
    int server, i, result = 0;

    if (install_handlers() == -1) return 1;
    server = listen_local(path);
    if (server == -1) return 1;
    for (i = 0; i < MAX_CLIENTS; ++i) clients[i].fd = -1;
    if (set_blocking(server, 0) == -1) result = 1;

    /* Чтение выполняет AIO. В цикле проверяем только результаты заявок. */
    while (!stopping && !result) {
        int progress = add_client(server, clients);
        if (progress == -1) {
            result = 1;
            break;
        }
        for (i = 0; i < MAX_CLIENTS; ++i) {
            int done;
            if (clients[i].fd == -1) continue;
            done = complete_read(&clients[i]);
            if (done == -1) {
                result = 1;
                break;
            }
            progress |= done;
        }
        if (!progress) nanosleep(&idle, NULL);
    }
    for (i = 0; i < MAX_CLIENTS; ++i) {
        if (clients[i].fd != -1) close_client(&clients[i]);
    }
    close(server);
    unlink(path);
    return result;
}
