#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int main(void) {
    int p[2];
    pipe(p);                       // child signals the parent through a pipe
    int rc = fork();
    if (rc == 0) {
        printf("hello\n");
        fflush(stdout);
        write(p[1], "x", 1);       // tell parent we're done
        exit(0);
    }
    char c;
    read(p[0], &c, 1);             // blocks until the child writes
    printf("goodbye\n");
    return 0;
}
