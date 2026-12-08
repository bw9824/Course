# Lab 4 – Unix Shell (`wish`)

> **Context.** OSTEP project `processes-shell`: write **wish**, the Wisconsin Shell. It exercises `fork()`, `execv()`, `waitpid()`, `dup2()` and `chdir()` from CH05 (Process API). Built with `gcc -Wall -Werror -O2`; **passes all 22 official tests**. Source: `Lab/code/processes-shell/wish.c`.

![OSTEP_LAB_wish|800](../Picture/OSTEP_LAB_wish.png)

---

## 1. The assignment (the "question")

### 1.1 Rules
| Feature | Spec |
|---|---|
| Modes | `./wish` → **interactive**: print `wish> `, read stdin. `./wish batch.txt` → **batch**: no prompt. More than 1 arg → error + exit 1 |
| Exit | EOF or the built-in `exit` → `exit(0)` |
| Built-ins | `exit` (no args), `cd dir` (exactly 1 arg, uses `chdir`), `path [dir …]` (replaces the search path; empty path = only built-ins work) |
| Path | Initial path = `/bin`. Look for `dir/cmd` with `access(X_OK)` in each path dir, in order |
| Redirection | `cmd args > file`: **stdout and stderr** both go to `file` (truncate). Errors: more than one `>`, or ≠ 1 file after `>` |
| Parallel | `cmd1 & cmd2 args & cmd3`: start all of them, **then** wait for all |
| Errors | Always exactly `An error has occurred\n` on **stderr**, then continue (exit only for bad shell args or a bad batch file) |
| Whitespace | Any amount of spaces/tabs; `>` and `&` need not have spaces around them (`ls>out`, `p1.sh&p2.sh`) |

### 1.2 Tests (22/22 passed)
| Tests | Covers |
|---|---|
| 1, 2, 5 | Bad built-in args (`cd` with 0 or 2 args, `exit bad`) |
| 3, 4 | Command errors; `cd` then `ls` |
| 6, 7 | `path` handling (empty path → nothing runs) |
| 8–12 | Redirection errors (`ls >`, two files, two `>`, `> file` with no command) and `ls dir>file` without spaces |
| 13, 14 | Too many shell args; batch file doesn't exist |
| 15, 21 | Whitespace-only and empty lines |
| 16–20, 22 | `&`: lone `&`, with and without spaces, with redirection |

---

## 2. Background
- **Why built-ins run in the shell itself**: `cd` must change the *shell's* working directory. In a child it would vanish when the child exits. `path` and `exit` are the same.
- **Redirection** happens in the **child** after `fork()` and before `execv()`: `open` the file, then `dup2(fd, 1)` and `dup2(fd, 2)`. The shell's own fds are untouched.
- **Parallel commands**: fork everything first and remember the pids, then `waitpid()` each of them.

---

## 3. Design

### 3.1 Parsing pipeline (per input line)
1. `strsep(line, "&")` → one string per parallel command.
2. In each, split at `>`. The right side must tokenize to **exactly one** word and contain no second `>`.
3. Tokenize the left side on spaces/tabs/newlines (`strsep`, skipping empty tokens) → `argv[]`.
4. Built-in, or search the path + `fork`/`execv`.

### 3.2 Code
`code/processes-shell/wish.c`
```c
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
```

---

## 4. Running the tests
```
$ gcc -Wall -Werror -O2 -o wish wish.c && ./test-wish.sh
test 1: passed  …  test 22: passed
```
> ⚠️ Pitfalls hit by the tests: `> output` with no command is an error, while an empty `&` segment is **not**; the error message must be written with `write(2, …)` to stderr; `path` with no args clears the path completely.
