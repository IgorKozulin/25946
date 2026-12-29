#include <stdio.h>        // printf, scanf, fflush, fwrite
#include <stdlib.h>       // malloc, realloc, free, exit
#include <unistd.h>       // close, alarm, _exit, write
#include <fcntl.h>        // open, O_RDONLY
#include <signal.h>       // signal, SIGALRM
#include <sys/mman.h>     // mmap, munmap, MAP_FAILED
#include <sys/stat.h>     // fstat, struct stat
#include <string.h>       // strlen

static char *g_mapped_file = NULL;
static size_t g_file_size = 0;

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
    const char *msg = "\nTime is up! Printing full file content...\n";
    write(STDOUT_FILENO, msg, strlen(msg));
    
    write(STDOUT_FILENO, g_mapped_file, g_file_size);
    write(STDOUT_FILENO, "\n", 1);
    
    _exit(0);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    int num_lines = 0, capacity = 10;
    LineInfo *arr = malloc(sizeof(*arr) * capacity);
    if (arr == NULL) {
       printf("Initial memory allocation failed\n");
       return 1;
    }
    
    int fd = open(argv[1], O_RDONLY);
    if (fd == -1) {
        printf("Error opening file.\n");
        free(arr);
        return 1;
    }

    struct stat stat_buf;
    if (fstat(fd, &stat_buf) == -1) {
        printf("Error getting file stats.\n");
        close(fd);
        free(arr);
        return 1;
    }
    if (stat_buf.st_size == 0) {
        printf("File is empty\n");
        close(fd);
        free(arr);
        return 0;
    }

    g_file_size = stat_buf.st_size;

    g_mapped_file = mmap(NULL, stat_buf.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (g_mapped_file == MAP_FAILED) {
        printf("mmap failed.\n");
        close(fd);
        free(arr);
        return 1;
    }
    
    close(fd);

    long line_start = 0;
    for (size_t i = 0; i < g_file_size; i++) {
        if (g_mapped_file[i] == '\n') {
            int line_length = i - line_start + 1;
            arr = add_LineInfo(arr, &num_lines, &capacity, line_start, line_length);
            line_start = i + 1;
        }
    }

    if (g_file_size > line_start) {
        int line_length = g_file_size - line_start;
        arr = add_LineInfo(arr, &num_lines, &capacity, line_start, line_length);
    }

    printf("Debug: Line Table\n");
    for (int i = 0; i < num_lines; i++) {
        printf("Line %d: Offset = %ld, Length = %d\n", i + 1, arr[i].offset, arr[i].length);
    }
    printf("\n");

    signal(SIGALRM, alarm_handler);

    int target_line;
    while (1) {
        printf("Enter line number (0 to quit): ");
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

        write(STDOUT_FILENO, g_mapped_file + offset, length);
    }

    munmap(g_mapped_file, g_file_size);
    free(arr);
    return 0;
}
