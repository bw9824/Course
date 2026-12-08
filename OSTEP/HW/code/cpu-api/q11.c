#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
int main(void) {
    int rc = fork();
    if (rc == 0) {
        int w = wait(NULL);        // child has no children
        printf("child (pid %d): wait() returned %d\n", getpid(), w);
        exit(7);
    }
    int status;
    int w = wait(&status);
    printf("parent: wait() returned %d (child pid %d), exit status %d\n", w, rc, WEXITSTATUS(status));
    return 0;
}
