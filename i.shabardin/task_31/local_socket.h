#ifndef LOCAL_SOCKET_H
#define LOCAL_SOCKET_H

#include <signal.h>
#include <stddef.h>

extern volatile sig_atomic_t stopping;
const char *socket_path(void);
int listen_local(const char *path);
int connect_local(const char *path);
int set_blocking(int fd, int blocking);
int install_handlers(void);
int write_all(int fd, const void *buf, size_t count);
int print_upper(char *buf, size_t count);

#endif
