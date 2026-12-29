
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

    const char *client_name = "CLIENT";

    if (argc > 1) {
        client_name = argv[1];
    }

    sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (sock_fd == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sun_family = AF_UNIX;

    strncpy(server_addr.sun_path, SOCKET_PATH,
            sizeof(server_addr.sun_path) - 1);

    if (connect(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("connect");
        close(sock_fd);
        return EXIT_FAILURE;
    }

    printf("[%s] Connection to the server has been established.\n", client_name);

    signal(SIGPIPE, SIG_IGN);

    const char *messages[] = {
        "Hello from client!\n",
        "This is a test message.\n",
        "Unix domain socket is working!\n",
        "Goodbye!\n"
    };

    int message_count = sizeof(messages) / sizeof(messages[0]);

    for (int i = 0; i < message_count; i++) {

        char buffer[256];

        int len = snprintf(buffer, sizeof(buffer), "[%s] %s", client_name, messages[i]);

        if (len < 0 || len >= (int)sizeof(buffer)) {
            break;
        }

        ssize_t sent = write(sock_fd, buffer, (size_t)len);

        if (sent == -1) {
            if (errno == EINTR) {
                i--;
                continue;
            }

            perror("write");
            break;
        }

        printf("[%s] Send: %s",
               client_name, messages[i]);

        sleep(3);
    }

    printf("[%s] Disconnecting from the server.\n", client_name);

    close(sock_fd);

    return EXIT_SUCCESS;
}

