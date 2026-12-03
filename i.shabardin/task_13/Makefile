CC = gcc
CFLAGS = -std=c99 -O2 -Wall -Wextra -pedantic -D_POSIX_C_SOURCE=200809L
SRC = shell.c parseline.c promptline.c

all: shell

shell: $(SRC) shell.h
	$(CC) $(CFLAGS) -o shell $(SRC)

clean:
	rm -f shell

.PHONY: all clean
