#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>
#include <termios.h>

volatile sig_atomic_t beep_count = 0;

struct termios original_termios;
int termios_saved = 0;

void restore_terminal() {
    if (termios_saved) {
        tcsetattr(STDIN_FILENO, TCSANOW, &original_termios);
    }
}

void sigint_handler() {
    beep_count++;
    if(beep_count <= 3)
        write(STDOUT_FILENO, "\a", 1);
}

void sigquit_handler() {
    char buffer[128];
    
    int len = snprintf(buffer, sizeof(buffer),
		 "Total number of signals sounded: %d\nProgram terminated via SIGQUIT\n", beep_count);
    
    write(STDOUT_FILENO, buffer, len);
    
    restore_terminal();
    
    _exit(EXIT_SUCCESS);
}

int main() {
    if (tcgetattr(STDIN_FILENO, &original_termios) == 0) {
        struct termios new_termios = original_termios;
        new_termios.c_lflag &= ~ECHOCTL;
        
        if (tcsetattr(STDIN_FILENO, TCSANOW, &new_termios) == 0) {
            termios_saved = 1;
        }
    }

    struct sigaction sa_int;
    sa_int.sa_handler = sigint_handler;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa_int, NULL);

    struct sigaction sa_quit;
    sa_quit.sa_handler = sigquit_handler;
    sigemptyset(&sa_quit.sa_mask);
    sa_quit.sa_flags = 0;
    sigaction(SIGQUIT, &sa_quit, NULL);

    printf("The beeper has been activated!\n");
    printf("Press Ctrl” there will be an audible signal");
    printf("Press Ctrl+\\ the program will terminate, with a count of the signals provided.");
    printf("I am awaiting signals...\n");

    while (1) {
        pause();
    }

    return 0;
}
