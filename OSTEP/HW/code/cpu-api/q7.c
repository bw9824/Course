#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
int main(void) {
    int x = 100;
    int rc = fork();
    if (rc < 0) { perror("fork"); exit(1); }
    if (rc == 0) {                 // child
        printf("child: x = %d\n", x);
        x = 200;
        printf("child: x changed to %d\n", x);
    } else {                       // parent
        wait(NULL);
        printf("parent: x = %d\n", x);
        x = 300;
        printf("parent: x changed to %d\n", x);
    }
    return 0;
}
