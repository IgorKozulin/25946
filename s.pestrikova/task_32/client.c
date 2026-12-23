
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "./socket"

int main(int argc, char *argv[])
{
    int sock_fd;
    struct sockaddr_un server_addr;

    const char *name = "client";

    if (argc > 1) {
        name = argv[1];
    }

    signal(SIGPIPE, SIG_IGN);

    sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (sock_fd == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sun_family = AF_UNIX;

    strncpy(server_addr.sun_path, SOCKET_PATH, sizeof(server_addr.sun_path) - 1);

    if (connect(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("connect");
        close(sock_fd);
        return EXIT_FAILURE;
    }

    printf("[%s] Connection established.\n", name);

    const char *messages[] = {
        "hello from client\n",
        "this is a test message\n",
        "asynchronous io is awesome\n"
    };

    int count = sizeof(messages) / sizeof(messages[0]);

    for (int i = 0; i < count; i++) {
        char buffer[256];

        int len = snprintf(buffer, sizeof(buffer), "[%s] %s", name, messages[i]);

        if (len < 0 || len >= (int)sizeof(buffer)) {
            break;
        }

        size_t total = 0;

        while (total < (size_t)len) {

            ssize_t sent = write(sock_fd, buffer + total, (size_t)len - total);

            if (sent == -1) {
                if (errno == EINTR)
                    continue;

                perror("write");
                close(sock_fd);
                return EXIT_FAILURE;
            }

            if (sent == 0)
                break;

            total += (size_t)sent;
        }

        printf("[%s] Send: %s", name, messages[i]);

        usleep(500000);
        sleep(1);
    }

    printf("[%s] Disconnecting from the server.\n", name);

    close(sock_fd);

    return EXIT_SUCCESS;
}
