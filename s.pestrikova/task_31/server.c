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
#define MAX_CLIENTS 10
#define BUFFER_SIZE 1024

volatile sig_atomic_t running = 1;

void handle_sigint(int sig)
{
    (void)sig;
    running = 0;
}

int main(void)
{
    int server_fd;
    struct sockaddr_un server_addr;

    struct pollfd fds[MAX_CLIENTS + 1];
    nfds_t nfds = 1;

    char buffer[BUFFER_SIZE];

    signal(SIGINT, handle_sigint);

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

    printf("[SERVER] Started. Waiting for connections on %s...\n", SOCKET_PATH);
    printf("[SERVER] Press Ctrl+C to stop.\n");

    for (int i = 0; i <= MAX_CLIENTS; i++) {
        fds[i].fd = -1;
        fds[i].events = POLLIN;
        fds[i].revents = 0;
    }

    fds[0].fd = server_fd;
    fds[0].events = POLLIN;

    int client_count = 0;

    while (running) {

        int poll_result = poll(fds, nfds, 1000);

        if (poll_result == -1) {
            if (errno == EINTR)
                continue;

            perror("poll");
            break;
        }

        if (poll_result == 0)
            continue;

        for (nfds_t i = 0; i < nfds; i++) {

            if (fds[i].fd == -1)
                continue;

            if (fds[i].revents == 0)
                continue;

            if (i == 0 && (fds[i].revents & POLLIN)) {

                int client_fd = accept(server_fd, NULL, NULL);

                if (client_fd == -1) {
                    if (errno == EINTR)
                        continue;

                    perror("accept");
                    continue;
                }

                int slot = -1;

                for (int j = 1; j <= MAX_CLIENTS; j++) {
                    if (fds[j].fd == -1) {
                        slot = j;
                        break;
                    }
                }

                if (slot == -1) {
                    printf("[SERVER] Client limit reached.\n");
                    close(client_fd);
                    continue;
                }

                fds[slot].fd = client_fd;
                fds[slot].events = POLLIN;
                fds[slot].revents = 0;

                if ((nfds_t)(slot + 1) > nfds)
                    nfds = slot + 1;

                client_count++;

                printf("[SERVER] New client connected (fd=%d). Total: %d\n",
                    client_fd, client_count);
            }

            else if (i > 0) {

                int client_fd = fds[i].fd;

                if (fds[i].revents & POLLIN) {

                    ssize_t bytes_read = read(
                        client_fd, buffer, sizeof(buffer) - 1
                    );

                    if (bytes_read > 0) {

                        buffer[bytes_read] = '\0';

                        for (ssize_t j = 0; j < bytes_read; j++) {
                            buffer[j] = (char)toupper(
                                (unsigned char)buffer[j]
                            );
                        }

                        printf("[Client %d]: %s", client_fd, buffer);

                        fflush(stdout);
                    }
                    else if (bytes_read == 0) {

                        printf("[SERVER] Client %d disconnected.\n", client_fd);

                        close(client_fd);
                        fds[i].fd = -1;
                        client_count--;

                        printf("[SERVER] Clients remaining: %d\n", client_count);
                    }
                    else if (errno != EINTR) {

                        perror("read");

                        close(client_fd);
                        fds[i].fd = -1;
                        client_count--;
                    }
                }

                if (fds[i].fd != -1 &&
                    (fds[i].revents & (POLLERR | POLLHUP | POLLNVAL))) {

                    printf("[SERVER] Connection with client %d has been terminated.\n", client_fd);

                    close(client_fd);
                    fds[i].fd = -1;
                    client_count--;

                    printf("[SERVER] Clients remaining: %d\n", client_count);
                }
            }
        }

        while (nfds > 1 && fds[nfds - 1].fd == -1) {
            nfds--;
        }
    }

    printf("\n[SERVER] Shutting down...\n");

    for (nfds_t i = 0; i < nfds; i++) {
        if (fds[i].fd != -1) {
            close(fds[i].fd);
        }
    }

    close(server_fd);

    unlink(SOCKET_PATH);

    printf("[SERVER] Server stopped.\n");

    return EXIT_SUCCESS;
}
