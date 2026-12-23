#include <stdio.h>        // printf, fprintf
#include <stdlib.h>       // exit
#include <sys/stat.h>     // lstat, struct stat, мак�^`о�^a�^k п�^`ав
#include <unistd.h>       // �^a�^bанда�^`�^bн�^kе в�^kзов�^k
#include <pwd.h>          // getpwuid
#include <grp.h>          // getgrgid
#include <time.h>         // localtime, strftime, time
#include <string.h>       // strncpy
#include <libgen.h>       // basename

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Using: %s <file1> [file2] ...\n", argv[0]);
        return 1;
    }

    time_t now = time(NULL);

    for (int i = 1; i < argc; i++) {
        struct stat st;

        if (lstat(argv[i], &st) == -1) {
            perror(argv[i]);
            continue;
        }

        char perms[11];
        perms[0] = S_ISDIR(st.st_mode) ? 'd' : (S_ISREG(st.st_mode) ? '-' : '?');
        perms[1] = (st.st_mode & S_IRUSR) ? 'r' : '-';
        perms[2] = (st.st_mode & S_IWUSR) ? 'w' : '-';
        perms[3] = (st.st_mode & S_IXUSR) ? 'x' : '-';
        perms[4] = (st.st_mode & S_IRGRP) ? 'r' : '-';
        perms[5] = (st.st_mode & S_IWGRP) ? 'w' : '-';
        perms[6] = (st.st_mode & S_IXGRP) ? 'x' : '-';
        perms[7] = (st.st_mode & S_IROTH) ? 'r' : '-';
        perms[8] = (st.st_mode & S_IWOTH) ? 'w' : '-';
        perms[9] = (st.st_mode & S_IXOTH) ? 'x' : '-';
        perms[10] = '\0';

        unsigned long nlink = (unsigned long)st.st_nlink;

        struct passwd *pw = getpwuid(st.st_uid);
        const char *owner = pw ? pw->pw_name : "?";

        struct group *gr = getgrgid(st.st_gid);
        const char *group = gr ? gr->gr_name : "?";

        char size_str[32];
        if (S_ISREG(st.st_mode)) {
            snprintf(size_str, sizeof(size_str), "%lld", (long long)st.st_size);
        }
        else {
            size_str[0] = '\0';
        }

        char date_str[32];
        struct tm *tm_info = localtime(&st.st_mtime);
        long long diff = (long long)difftime(now, st.st_mtime);

        if (diff > 180L * 24 * 60 * 60) {
            strftime(date_str, sizeof(date_str), "%b %e %Y", tm_info);
        }
        else {
            strftime(date_str, sizeof(date_str), "%b %e %H:%M", tm_info);
        }
    
        const char *filename = basename(argv[i]);

        printf("%-10s %4lu %-8s %-8s %8s %-12s %s\n", perms, nlink, owner,
                group, size_str, date_str, filename);
    }
    return 0;
}
