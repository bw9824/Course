// wish.c - the Wisconsin Shell (OSTEP processes-shell project)
//   interactive:  ./wish            (prints "wish> ", reads stdin)
//   batch:        ./wish script     (no prompt)
// Built-ins: exit, cd <dir>, path [dir ...]
// Features: search path, "> file" redirection (stdout+stderr), parallel "cmd & cmd".
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>

#define MAX_PATHS 64

static char *paths[MAX_PATHS] = { "/bin" };   // initial search path
static int npaths = 1;

// the one and only error message
static void error(void) {
    static const char msg[] = "An error has occurred\n";
    if (write(STDERR_FILENO, msg, strlen(msg)) < 0) { /* nothing else we can do */ }
}

// split s on whitespace into argv[]; returns argc (argv is NULL-terminated)
static int tokenize(char *s, char **argv, int max) {
    int argc = 0;
    char *tok;
    while ((tok = strsep(&s, " \t\n")) != NULL) {
        if (*tok == '\0') continue;               // skip repeated whitespace
        if (argc < max - 1) argv[argc++] = tok;
    }
    argv[argc] = NULL;
    return argc;
}

// find an executable for cmd in the search path (malloc'd), or NULL
static char *search_path(const char *cmd) {
    for (int i = 0; i < npaths; i++) {
        char *full;
        if (asprintf(&full, "%s/%s", paths[i], cmd) < 0) return NULL;
        if (access(full, X_OK) == 0) return full;
        free(full);
    }
    return NULL;
}

static void set_path(char **argv, int argc) {
    for (int i = 0; i < npaths; i++)
        if (paths[i] != NULL && strcmp(paths[i], "/bin") != 0) free(paths[i]);
    npaths = 0;                                   // "path" with no args = empty path
    for (int i = 1; i < argc && npaths < MAX_PATHS; i++)
        paths[npaths++] = strdup(argv[i]);
}

// Parse and launch one command (no '&' inside). Returns child pid, 0 if a
// built-in or empty command was handled in-process, -1 on error.
static pid_t run_command(char *cmdline) {
    // 1. split off redirection: at most one '>' followed by exactly one file
    char *outfile = NULL;
    char *gt = strchr(cmdline, '>');
    if (gt != NULL) {
        *gt = '\0';
        char *rhs = gt + 1;
        if (strchr(rhs, '>') != NULL) { error(); return -1; }     // multiple '>'
        char *files[4];
        if (tokenize(rhs, files, 4) != 1) { error(); return -1; } // need exactly one file
        outfile = files[0];
    }

    char *argv[256];
    int argc = tokenize(cmdline, argv, 256);
    if (argc == 0) {
        if (outfile != NULL) error();             // "> file" with no command
        return 0;
    }

    // 2. built-ins (run in the shell process itself)
    if (strcmp(argv[0], "exit") == 0) {
        if (argc != 1) { error(); return 0; }
        exit(0);
    }
    if (strcmp(argv[0], "cd") == 0) {
        if (argc != 2 || chdir(argv[1]) != 0) error();
        return 0;
    }
    if (strcmp(argv[0], "path") == 0) {
        set_path(argv, argc);
        return 0;
    }

    // 3. external command
    char *prog = search_path(argv[0]);
    if (prog == NULL) { error(); return -1; }

    pid_t pid = fork();
    if (pid < 0) { error(); free(prog); return -1; }
    if (pid == 0) {
        if (outfile != NULL) {
            int fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd < 0) { error(); _exit(1); }
            dup2(fd, STDOUT_FILENO);              // both stdout and stderr
            dup2(fd, STDERR_FILENO);
            close(fd);
        }
        execv(prog, argv);
        error();                                  // only reached if exec fails
        _exit(1);
    }
    free(prog);
    return pid;
}

// handle one input line: split on '&', start everything, then wait for all
static void run_line(char *line) {
    pid_t pids[256];
    int n = 0;
    char *rest = line, *cmd;
    while ((cmd = strsep(&rest, "&")) != NULL) {
        pid_t p = run_command(cmd);
        if (p > 0 && n < 256) pids[n++] = p;
    }
    for (int i = 0; i < n; i++)
        waitpid(pids[i], NULL, 0);
}

int main(int argc, char *argv[]) {
    FILE *in = stdin;
    int interactive = 1;

    if (argc > 2) { error(); exit(1); }
    if (argc == 2) {
        in = fopen(argv[1], "r");
        if (in == NULL) { error(); exit(1); }
        interactive = 0;
    }

    char *line = NULL;
    size_t cap = 0;
    for (;;) {
        if (interactive) { printf("wish> "); fflush(stdout); }
        if (getline(&line, &cap, in) == -1) break;   // EOF -> exit(0)
        run_line(line);
    }
    free(line);
    return 0;
}
