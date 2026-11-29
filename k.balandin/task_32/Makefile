CC = gcc
CFLAGS = -O2 -Wall -Wextra -D_POSIX_C_SOURCE=200112L
LDFLAGS = -lsocket -lnsl -lrt
TARGETS = server client_file client_upper

all: $(TARGETS)

server: server.c
	$(CC) $(CFLAGS) -o server server.c $(LDFLAGS)

client_file: client_file.c
	$(CC) $(CFLAGS) -o client_file client_file.c $(LDFLAGS)

client_upper: client_upper.c
	$(CC) $(CFLAGS) -o client_upper client_upper.c $(LDFLAGS)

clean:
	rm -f $(TARGETS) *.o socket

.PHONY: all clean
