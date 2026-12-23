#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <signal.h>

#define SOCKET_PATH "./socket"
#define BUFFER_SIZE 1024

static int write_all(int fd, const void *buf, size_t count) {
    size_t total_written = 0;
    const char *ptr = (const char *)buf;
    
    while (total_written < count) {
        ssize_t n = write(fd, ptr + total_written, count - total_written);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        total_written += (size_t)n;
    }
    return 0;
}

int main(void) {
    signal(SIGPIPE, SIG_IGN);

    unlink(SOCKET_PATH);

    int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        return 1;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(struct sockaddr_un));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(struct sockaddr_un)) < 0) {
        perror("bind");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 5) < 0) {
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    printf("The server is running. Waiting for connections on %s...\n", SOCKET_PATH);

    int client_fd = accept(server_fd, NULL, NULL);
    if (client_fd < 0) {
        perror("accept");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    printf("The client has connected!\n");

    char *buffer = (char *)malloc(BUFFER_SIZE);
    if (!buffer) {
        perror("malloc");
        close(client_fd);
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    ssize_t bytes_read;
    while ((bytes_read = read(client_fd, buffer, BUFFER_SIZE)) > 0) {
        if (bytes_read < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("read");
            break;
        }
        for (ssize_t i = 0; i < bytes_read; i++) {
            buffer[i] = toupper((unsigned char)buffer[i]);
        }

        if (write_all(STDOUT_FILENO, buffer, (size_t)bytes_read) < 0) {
            perror("write_all to stdout");
            break;
        }
    }

    if (bytes_read == 0) {
        printf("\nClient disconnected (EOF).\n");
    }

    free(buffer);
    close(client_fd);
    close(server_fd);
    unlink(SOCKET_PATH);
    printf("Server shutdown. Socket file deleted.\n");

    return 0;
}
