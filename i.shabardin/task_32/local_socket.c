#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include "local_socket.h"

volatile sig_atomic_t stopping = 0;

static void stop_server(int sig)
{
    (void)sig;
    stopping = 1;
}

int install_handlers(void)
{
    struct sigaction action = {0};

    sigemptyset(&action.sa_mask);
    action.sa_handler = stop_server;
    if (sigaction(SIGINT, &action, NULL) == -1 || sigaction(SIGTERM, &action, NULL) == -1) {
        perror("sigaction");
        return -1;
    }
    return 0;
}

const char *socket_path(void)
{
    const char *path = getenv("SOCKET_PATH");
    return path != NULL && *path != '\0' ? path : "./socket";
}

static int fill_address(struct sockaddr_un *address, const char *path)
{
    size_t length = strlen(path);

    if (length >= sizeof(address->sun_path)) {
        fputs("Socket path is too long\n", stderr);
        return -1;
    }
    memset(address, 0, sizeof(*address));
    address->sun_family = AF_UNIX;
    memcpy(address->sun_path, path, length + 1);
    return 0;
}

/* Адрес сокета — имя в файловой системе. Убираем его после остановки. */
int listen_local(const char *path)
{
    struct sockaddr_un address;
    int fd, result;
    mode_t mask;

    if (fill_address(&address, path) == -1) return -1;
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket");
        return -1;
    }
    mask = umask(077);
    result = bind(fd, (struct sockaddr *)&address, sizeof(address));
    umask(mask);
    if (result == -1) {
        perror(path);
        close(fd);
        return -1;
    }
    if (listen(fd, 16) == -1) {
        perror("listen");
        close(fd);
        unlink(path);
        return -1;
    }
    fprintf(stderr, "Listening on %s\n", path);
    return fd;
}

int connect_local(const char *path)
{
    struct sockaddr_un address;
    int fd;

    if (fill_address(&address, path) == -1) return -1;
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket");
        return -1;
    }
    if (connect(fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror(path);
        close(fd);
        return -1;
    }
    return fd;
}

int set_blocking(int fd, int blocking)
{
    int flags = fcntl(fd, F_GETFL);
    if (flags == -1 ||
        fcntl(fd, F_SETFL, blocking ? flags & ~O_NONBLOCK : flags | O_NONBLOCK) == -1) {
        perror("fcntl");
        return -1;
    }
    return 0;
}

/* Повторяем запись, если ОС приняла только часть данных. */
int write_all(int fd, const void *buf, size_t count)
{
    const char *bytes = buf;

    while (count != 0) {
        ssize_t written = write(fd, bytes, count);
        if (written == -1 && errno == EINTR) continue;
        if (written <= 0) {
            if (written == 0) errno = EIO;
            return -1;
        }
        bytes += written;
        count -= (size_t)written;
    }
    return 0;
}

int print_upper(char *buf, size_t count)
{
    size_t i;
    for (i = 0; i < count; ++i) {
        buf[i] = (char)toupper((unsigned char)buf[i]);
    }
    if (write_all(STDOUT_FILENO, buf, count) == -1) {
        perror("stdout");
        return -1;
    }
    return 0;
}
