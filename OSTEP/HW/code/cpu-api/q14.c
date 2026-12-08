#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
int main(void) {
    int p[2];
    if (pipe(p) < 0) { perror("pipe"); exit(1); }
    if (fork() == 0) {                 // child 1: writer  (like "echo")
        dup2(p[1], STDOUT_FILENO);
        close(p[0]); close(p[1]);
        execlp("echo", "echo", "hello through a pipe", (char *) NULL);
        exit(1);
    }
    if (fork() == 0) {                 // child 2: reader  (like "wc -w")
        dup2(p[0], STDIN_FILENO);
        close(p[0]); close(p[1]);
        execlp("wc", "wc", "-w", (char *) NULL);
        exit(1);
    }
    close(p[0]); close(p[1]);          // parent must close both ends, or wc never sees EOF
    wait(NULL); wait(NULL);
    return 0;
}
