#include <stdio.h>        // printf, scanf, fflush
#include <stdlib.h>       // malloc, free, exit
#include <unistd.h>       // read, write, alarm, _exit
#include <fcntl.h>        // open
#include <signal.h>       // signal, SIGALRM
#include <string.h>       // strlen

static const char *g_filename = NULL;

typedef struct {
    long offset;   // Позиция начала строки в файле (байт от начала)
    int length;    // Длина строки (количество символов)
} LineInfo;

enum { buf_size = 4096 };

static LineInfo* add_LineInfo(LineInfo *arr, int *num_lines, int *capacity, long new_offset, int new_length) {
    if (*num_lines >= *capacity) {
        *capacity *= 2;
        LineInfo *temp = realloc(arr, (*capacity) * sizeof(*arr));
        if (temp == NULL) {
            exit(1);
        }
        arr = temp;
    }

    arr[*num_lines].offset = new_offset;
    arr[*num_lines].length = new_length;
    (*num_lines)++;
    
    return arr;
}

void alarm_handler(int signum) {
    // Открываем файл заново
    char buf[buf_size];
    int r;
    int fd = open(g_filename, O_RDONLY);
    if (fd == -1) {
        const char *msg = "Error opening file\n";
        write(STDOUT_FILENO, msg, sizeof(msg) - 1);
        _exit(1);
    }

    const char *timeout_msg = "\nTime is up! Printing full file content...\n";
    write(STDOUT_FILENO, timeout_msg, strlen(timeout_msg));

    r = read(fd, buf, buf_size);
    while (r  > 0) {
        write(STDOUT_FILENO, buf, r);
        r = read(fd, buf, buf_size);
    }
    
    write(STDOUT_FILENO, "\n", 1);

    close(fd);

    // Вызываем _exit() для немедленного завершения
    _exit(0);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    char buf[buf_size];
    int num_lines = 0, capacity = 10;
    LineInfo *arr = malloc(sizeof(*arr) * capacity);
    if (arr == NULL) {
       printf("Initial memory allocation failed\n");
       return 1;
    }

    int fd = open(argv[1], O_RDONLY);
    int r;
    if (fd == -1) {
        printf("Error opening file.\n");
        free(arr);
        return 1;
    }

    long current_pos = 0;
    long line_start = 0;

    r = read(fd, buf, buf_size);
    while(r > 0) {
        for (int i = 0; i < r; i++) {
            if (buf[i] == '\n') {
                int line_length = (current_pos + i) - line_start + 1;
                arr = add_LineInfo(arr, &num_lines, &capacity, line_start, line_length);
                line_start = current_pos + i + 1;
            }
        }
        current_pos += r;
        r = read(fd, buf, buf_size);
    }

    if (current_pos > line_start) {
        int line_length = current_pos - line_start;
        arr = add_LineInfo(arr, &num_lines, &capacity, line_start, line_length);
    }

    printf("Debug: Line Table\n");
    for (int i = 0; i < num_lines; i++) {
        printf("Line %d: Offset = %ld, Length = %d\n", i + 1, arr[i].offset, arr[i].length);
    }
    printf("\n");

    g_filename = argv[1];
    signal(SIGALRM, alarm_handler);

    int target_line;
    while (1) {
        printf("Enter line number (0 to quit, 5 sec timeout): ");
        fflush(stdout);

        alarm(5);

        if (scanf("%d", &target_line) != 1) {
            while (getchar() != '\n');
            alarm(0);
            continue;
        }
        alarm(0);
        if (target_line == 0) {
            break;
        }

        if (target_line < 1 || target_line > num_lines) {
            printf("Error: Line number out of range (1-%d)\n", num_lines);
            continue;
        }

        int idx = target_line - 1;
        long offset = arr[idx].offset;
        int length = arr[idx].length;

        int ls = lseek(fd, offset, SEEK_SET);
        if (ls == -1) {
            printf("lseek failed\n");
            continue;
        }


        char *line_buf = malloc(length + 1);
        if (line_buf == NULL) {
            printf("Memory allocation failed for line buffer\n");
            continue;
        }

        int bytes_read = read(fd, line_buf, length);
        if (bytes_read == -1) {
            printf("read failed");
            free(line_buf);
            continue;
        }
        line_buf[length] = '\0';

        printf("%s", line_buf);
        free(line_buf);
    }

    close(fd);
    free(arr);
    return 0;
}
