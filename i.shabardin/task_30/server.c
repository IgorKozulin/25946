#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#include "local_socket.h"

/* У сервера один клиент. Читаем поток до закрытия соединения. */
static int receive_text(int client)
{
    while (!stopping) {
        char buffer[1024];
        ssize_t count = read(client, buffer, sizeof(buffer));
        if (count == 0) return 0;
        if (count == -1) {
            if (errno == EINTR) continue;
            perror("read");
            return -1;
        }
        if (print_upper(buffer, (size_t)count) == -1) return -1;
    }
    return 0;
}

int main(void)
{
    const char *path = socket_path();
    int server, client, result = 0;

    if (install_handlers() == -1) return 1;
    server = listen_local(path);
    if (server == -1) return 1;

    /* Короткое ожидание позволяет заметить Ctrl+C, даже до подключения. */
    while (!stopping) {
        struct pollfd listener = {server, POLLIN, 0};
        int ready = poll(&listener, 1, 200);

        if (ready == 0 || (ready == -1 && errno == EINTR)) continue;
        if (ready == -1) {
            perror("poll");
            result = 1;
            break;
        }
        client = accept(server, NULL, NULL);
        if (client == -1) {
            if (errno == EINTR) continue;
            perror("accept");
            result = 1;
        } else {
            result = receive_text(client) == -1;
            close(client);
        }
        break;
    }
    close(server);
    unlink(path);
    return result;
}
