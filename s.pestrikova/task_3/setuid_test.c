#include <stdio.h>        // printf, perror
#include <stdlib.h>       // exit, EXIT_FAILURE
#include <unistd.h>       // getuid(), geteuid(), setuid()
#include <sys/types.h>    // data type for UID

void print_uids(void) {
    uid_t ruid = getuid();
    uid_t euid = geteuid();
    printf("Real UID: %d, Effective UID: %d\n", ruid, euid);
}

void test_file_access(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (file != 0) {
        printf("The file '%s' has been successfully opened for reading.\n", filename);
        fclose(file);
    } else {
        printf("Could not open the file '%s': ", filename);
        perror("");
    }
}

int main(void) {
    print_uids();

    const char *filename = "data.txt";

    printf("First attempt to open the file\n");
    test_file_access(filename);

    printf("\nDropping privileges\n");
    if (setuid(getuid()) != 0) {
        perror("Error during call setuid()");
        return EXIT_FAILURE;
    }
    printf("Privileges successfully reset.\n");
    print_uids();

    printf("\nSecond attempt to open the file\n");
    test_file_access(filename);

    return 0;
}
