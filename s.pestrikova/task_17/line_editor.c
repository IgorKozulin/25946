#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <ctype.h>
#define MAX_BUF 4096
#define MAX_HISTORY 256

char history_buf[MAX_HISTORY][MAX_BUF];
size_t history_len[MAX_HISTORY];
int history_top = -1;

struct termios orig_termios;

void save_state(const char *buf, size_t pos) {
    if (history_top >= MAX_HISTORY - 1) {
        for (int i = 0; i < MAX_HISTORY - 1; i++) {
            memcpy(history_buf[i], history_buf[i + 1], MAX_BUF);
            history_len[i] = history_len[i + 1];
        }
        history_top = MAX_HISTORY - 2;
    }
    history_top++;
    memcpy(history_buf[history_top], buf, pos);
    history_len[history_top] = pos;
}

int undo(char *buf, size_t *pos) {
    if (history_top < 0) {
        return 0;
    }
    memcpy(buf, history_buf[history_top], history_len[history_top]);
    *pos = history_len[history_top];
    history_top--;
    return 1;
}

void disable_raw_mode() {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
    printf("\n");
}

void redraw(const char *buf, size_t len) {
    // Возвращаем курсор в начало строки и очищаем строку до конца
    printf("\r\033[K");

    int col = 0;
    size_t i = 0;

    while (i < len) {
        size_t start = i;
        while (i < len && !(isspace(buf[i]))) {
            i++;
        }
        size_t word_len = i - start;

        // Находим пробелы после слова
        size_t space_start = i;
        while (i < len && (buf[i] == ' ' || buf[i] == '\t')) {
            i++;
        }
        size_t space_len = i - space_start;
        
        // Если в буфере оказался символ новой строки
        if (i < len && (buf[i] == '\n' || buf[i] == '\r')) {
            i++;
            printf("\n\033[K");
            col = 0;
            continue;
        }
        
        // Проверяем, поместится ли слово в текущую строку
        if (col + word_len > 40) {
            printf("\n\033[K");
            col = 0;
        }
        
        // Выводим слово
        if (word_len > 0) {
            printf("%.*s", (int)word_len, &buf[start]);
            col += word_len;
        }
        
        // Выводим пробелы, перенося строку, если достигли лимита в 40 символов
        for (size_t j = 0; j < space_len; j++) {
            if (col >= 40) {
                printf("\n\033[K");
                col = 0;
            }
            printf(" ");
            col++;
        }
    }
    fflush(stdout);
}


int main () {
    struct termios raw;

    if (tcgetattr(STDIN_FILENO, &orig_termios) == -1) {
        perror("tcgetattr failed");
        return EXIT_FAILURE;
    }
    
    raw = orig_termios;

    atexit(disable_raw_mode);

    raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) {
        perror("tcsetattr failed");
        return EXIT_FAILURE;
    }
    char buffer[4096];
    size_t pos = 0;
    char c;

    char erase_char = orig_termios.c_cc[VERASE];
    char kill_char = orig_termios.c_cc[VKILL];

    while (1) {
        if (read(STDIN_FILENO, &c, 1) != 1)
            break;

        if (c == 4) {
            if (pos == 0)
                break;
            else {
                printf("\a");
                fflush(stdout);
            }
        }
	else if (c == 26) {
	    if (undo(buffer, &pos)) {
            }
	    else {
                printf("\a");
            }
	}
        else if (c == erase_char) {
            if (pos > 0) {
                save_state(buffer, pos);
                pos--;
                buffer[pos] = '\0';
            }
        }
        else if (c == kill_char) {

            pos = 0;
            buffer[0] = '\0';
        }
        else if (c == 23) {
	    size_t old_pos = pos;

            // Удаляем пробелы в конце буфера
            while (pos > 0 && (buffer[pos-1] == ' ' || buffer[pos-1] == '\t')) {
                pos--;
            }
            // Удалем последнее слово
            while (pos > 0 && buffer[pos-1] != ' ' && buffer[pos-1] != '\t') {
                pos--;
            }
            if (pos != old_pos) {
                save_state(buffer, old_pos);
                buffer[pos] = '\0';
            }
        }
        else if (c == '\n' || c == '\r') {
            printf("\n> ");
            pos = 0;
            buffer[0] = '\0';
        }
        else {
            unsigned char uc = (unsigned char)c;
            if (uc >= 32 && uc != 127) {
                if (pos < 4096)
                    buffer[pos++] = c;
                    buffer[pos] = '\0';
            }
            else
                printf("\a");
        }
        // Перерисовываем экран после любого изменения
        redraw(buffer, pos);
    }

    return 0;
}
