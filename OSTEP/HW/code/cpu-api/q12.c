#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
int main(void) {
    int c1 = fork();
    if (c1 == 0) { sleep(1); exit(1); }
    int c2 = fork();
    if (c2 == 0) { exit(2); }
    int status;
    int w = waitpid(c1, &status, 0);   // wait for a SPECIFIC child (the slow one)
    printf("waitpid(%d) returned %d, status %d\n", c1, w, WEXITSTATUS(status));
    w = waitpid(c2, &status, WNOHANG); // non-blocking; c2 is already a zombie
    printf("waitpid(%d, WNOHANG) returned %d, status %d\n", c2, w, WEXITSTATUS(status));
    return 0;
}
