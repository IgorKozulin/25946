#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <signal.h>

#define SOCKET_PATH "./socket"

static int write_all(int fd, const void *buf, size_t count) {
    size_t total_written = 0;
    const char *ptr = (const char *)buf;
    
    while (total_written < count) {
        ssize_t n = write(fd, ptr + total_written, count - total_written);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (n == 0) return -1;
        total_written += (size_t)n;
    }
    return 0;
}

int main(void) {
    signal(SIGPIPE, SIG_IGN);

    int sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock_fd < 0) {
        perror("socket");
        return 1;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(struct sockaddr_un));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (connect(sock_fd, (struct sockaddr *)&addr, sizeof(struct sockaddr_un)) < 0) {
        perror("connect");
        printf("Ensure that the server is running.\n");
        close(sock_fd);
        return 1;
    }

    printf("Connected to the server. Sending messages...\n");

    const char *messages[] = {
        "Hello World!\n",
        "This is a Test Message!!!\n",
        "Unix domain sockets are awesome.\n"
    };
    int num_messages = sizeof(messages) / sizeof(messages[0]);

    for (int i = 0; i < num_messages; i++) {
        printf("[CLIENT] Send: %s", messages[i]);
        
        size_t len = strlen(messages[i]);
        if (write_all(sock_fd, messages[i], len) < 0) {
            if (errno == EPIPE) {
                printf("[CLIENT] The server closed the connection (EPIPE).\n");
            } else {
                perror("[CLIENT] write_all");
            }
            break;
        }
        
        usleep(300000); 
    }

    printf("[CLIENT] All messages have been sent. Closing connection...\n");
    close(sock_fd);

    return 0;
}
