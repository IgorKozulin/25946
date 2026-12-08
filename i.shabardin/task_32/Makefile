CC = gcc
CFLAGS = -std=c99 -O2 -Wall -Wextra -pedantic -D_POSIX_C_SOURCE=200809L
SOCKET_LIBS = -lsocket -lnsl
AIO_LIBS = -lrt

all: server client

server: server.c local_socket.c local_socket.h
	$(CC) $(CFLAGS) -o server server.c local_socket.c $(SOCKET_LIBS) $(AIO_LIBS)

client: client.c local_socket.c local_socket.h
	$(CC) $(CFLAGS) -o client client.c local_socket.c $(SOCKET_LIBS)

clean:
	rm -f server client

.PHONY: all clean
