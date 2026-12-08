#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
int main(void) {
    int fd = open("q8.out", O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (fd < 0) { perror("open"); exit(1); }
    int rc = fork();
    const char *msg = (rc == 0) ? "child\n" : "parent\n";
    for (int i = 0; i < 3; i++)
        write(fd, msg, strlen(msg));   // both share one open-file entry (one offset)
    if (rc > 0) wait(NULL);
    close(fd);
    return 0;
}
