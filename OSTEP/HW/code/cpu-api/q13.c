#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
int main(void) {
    int rc = fork();
    if (rc == 0) {
        close(STDOUT_FILENO);
        int n = printf("child: can you see me?\n");
        fflush(stdout);
        fprintf(stderr, "child: printf returned %d, but stdout is closed\n", n);
        exit(0);
    }
    wait(NULL);
    printf("parent: stdout still works\n");
    return 0;
}
