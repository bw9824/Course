#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
extern char **environ;
int main(void) {
    char *argv[] = { "ls", "-d", "/tmp", NULL };
    char *envp[] = { "PATH=/bin:/usr/bin", NULL };
    for (int v = 0; v < 6; v++) {
        if (fork() == 0) {
            switch (v) {
            case 0: execl("/bin/ls", "ls", "-d", "/tmp", (char *) NULL); break;
            case 1: execle("/bin/ls", "ls", "-d", "/tmp", (char *) NULL, envp); break;
            case 2: execlp("ls", "ls", "-d", "/tmp", (char *) NULL); break;   // searches PATH
            case 3: execv("/bin/ls", argv); break;
            case 4: execvp("ls", argv); break;                               // searches PATH
            case 5: execvpe("ls", argv, envp); break;                        // GNU extension
            }
            perror("exec"); exit(1);
        }
        wait(NULL);
    }
    return 0;
}
