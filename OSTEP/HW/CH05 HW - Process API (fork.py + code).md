# CH05 HW – Process API (`fork.py` + C code)

> **Context.** Homework for CH05 (Interlude: Process API). Part 1 uses the `fork.py` simulator: it generates **fork** and **exit** actions, and you work out the process tree. Flags: `-s` seed, `-a` number of actions, `-f` fork percentage, `-A` your own action list, `-t` shows trees and asks for actions, `-F` shows only the final tree, `-R` re-parents orphans to their grandparent instead of `init`, `-c` shows answers. Part 2 asks you to write real C programs that use `fork()`, `exec()`, `wait()` and `pipe()`. All code below was compiled with `gcc -Wall` and run on Linux. The outputs shown are real.

## Part 1: Simulation (`fork.py`)

## Problem 1
**Q:** Run `./fork.py -s 10` and predict the process tree at each step. Check with `-c`.

**Ans:** Starting from `a` (the initial process):

| Action | Tree after the action |
|---|---|
| a forks b | a → b |
| a forks c | a → {b, c} |
| c EXITS | a → b |
| a forks d | a → {b, d} |
| a forks e | a → {b, d, e} |
- `fork` adds a child under the process that called it. `exit` removes the process. A leaf just disappears; an exiting parent's children are adopted (see Problem 4).

## Problem 2
**Q:** Run with many actions (`-a 100`) and vary the fork percentage `-f` from 0.1 to 0.9. What do the final trees look like?

**Ans:** (seed 3, `-a 100 -F -c`)

| `-f` | Processes left in the final tree |
|---|---|
| 0.1 | ~3 (almost every action is an exit → the tree stays tiny) |
| 0.5 | ~11 (forks and exits roughly balance) |
| 0.9 | ~89 (mostly forks → a big, wide-and-deep tree) |
- A low fork percentage keeps the tree small and shallow. A high one makes it large, with many grandchildren.

## Problem 3
**Q:** Run `./fork.py -t`. Given a set of process trees, can you tell which actions were taken?

**Ans:** **Yes**, when every intermediate tree is shown. Compare each pair of consecutive trees: a **new node** under X means "X forks child". A **missing node** means "that process exits"; if it had children, they moved to their new parent.

## Problem 4
**Q:** `./fork.py -A a+b,b+c,c+d,c+e,c-`: what does the tree look like after `c` exits? What about with `-R`?

**Ans:** `c`'s children `d` and `e` become **orphans**.
- **Default**: orphans are re-parented to **`init`** (the root, `a`) → `a → {b, d, e}`.
- **`-R`** (local re-parenting): orphans go to the **grandparent** `b` → `a → b → {d, e}`.

![OSTEP_HW_CH05_reparent|700](../Picture/OSTEP_HW_CH05_reparent.png)

## Problem 5
**Q:** `./fork.py -F`: from the action list alone, write down the final tree.

**Ans:** Replay the actions in order on paper (fork = add a child, exit = remove the node and re-parent its children to `a`). Example (`-s 4 -t -F`): `a+b, a+c, b+d, d-, a+e` → final tree `a → {b, c, e}`.

## Problem 6
**Q:** Use `-t -F` together: given only the final tree, can you tell the exact actions? When can't you?

**Ans:** **Only partly.** From the final tree you can tell who forked the processes that are **still alive**. You **can't** recover:
- processes that were forked and then **exited** (e.g., `d` in Problem 5 left no trace);
- the **order** of independent forks (did `a` fork `c` before or after `b` forked `d`?);
- the original parent of a re-parented orphan (it now sits under `a`).

## Part 2: Code

## Problem 7
**Q:** Before forking, set `x = 100` in the parent. What is `x` in the child? What happens when both change `x`?

**Ans:** The child sees **100**, because `fork()` copies the whole address space. After the fork each process has its **own copy**, so changes are private.
```c
int x = 100;
int rc = fork();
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
```
```
child: x = 100
child: x changed to 200
parent: x = 100           ← the child's write didn't affect the parent
parent: x changed to 300
```

## Problem 8
**Q:** `open()` a file, then `fork()`. Can both use the fd? What happens when both write at the same time?

**Ans:** **Yes.** Parent and child share the same **open file table entry**, which holds one shared offset (CH39). Each `write()` appends at the shared offset, so nothing is overwritten. The writes **interleave** in whatever order the scheduler runs them.
```c
int fd = open("q8.out", O_CREAT | O_WRONLY | O_TRUNC, 0644);
int rc = fork();
const char *msg = (rc == 0) ? "child\n" : "parent\n";
for (int i = 0; i < 3; i++)
    write(fd, msg, strlen(msg));   // both share one open-file entry (one offset)
if (rc > 0) wait(NULL);
close(fd);
```
```
$ cat q8.out
parent
parent
parent
child
child
child          ← one run; the order can vary, but no line is lost or overwritten
```

## Problem 9
**Q:** The child prints "hello", the parent prints "goodbye". Make the child always print first **without** `wait()` in the parent.

**Ans:** Use a **pipe** as a signal. The parent blocks in `read()` until the child writes a byte. (`sleep()` would only make it *likely*, not guaranteed.)
```c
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
```
```
hello
goodbye
```

## Problem 10
**Q:** `fork()` then `exec()` `/bin/ls` with every variant: `execl`, `execle`, `execlp`, `execv`, `execvp`, `execvpe`. Why so many?

**Ans:** They all do the same job. They differ only in **how you pass arguments** and **how the program is found**:

| Letter | Meaning |
|---|---|
| `l` (list) | Arguments as a variable-length list: `execl(path, "ls", "-d", "/tmp", NULL)` |
| `v` (vector) | Arguments as an array: `execv(path, argv)` |
| `p` (path) | Search `$PATH` for the program name (`"ls"` instead of `"/bin/ls"`) |
| `e` (environment) | Pass an explicit environment array `envp` |
```c
char *argv[] = { "ls", "-d", "/tmp", NULL };
char *envp[] = { "PATH=/bin:/usr/bin", NULL };
execl("/bin/ls", "ls", "-d", "/tmp", (char *) NULL);
execle("/bin/ls", "ls", "-d", "/tmp", (char *) NULL, envp);
execlp("ls", "ls", "-d", "/tmp", (char *) NULL);   // searches PATH
execv("/bin/ls", argv);
execvp("ls", argv);                                 // searches PATH
execvpe("ls", argv, envp);                          // GNU extension
```
- Output: `/tmp` printed 6 times (one per variant, each in its own child). All of them are wrappers around one system call, `execve()`.

## Problem 11
**Q:** Use `wait()` in the parent. What does it return? What if the **child** calls `wait()`?

**Ans:** In the parent, `wait()` returns the **PID** of the child that exited, and `status` holds its exit code. In the child (which has no children), `wait()` returns **−1** immediately (error `ECHILD`).
```
child (pid 496): wait() returned -1
parent: wait() returned 496 (child pid 496), exit status 7
```

## Problem 12
**Q:** Use `waitpid()` instead. When is it useful?

**Ans:** `waitpid(pid, &status, options)` waits for one **specific** child. With `WNOHANG` it doesn't block, so a shell can poll for finished background jobs. Use it when you have several children and care about a particular one.
```c
int w = waitpid(c1, &status, 0);         // wait for the slow child c1 specifically
w = waitpid(c2, &status, WNOHANG);       // non-blocking; c2 already exited (zombie)
```
```
waitpid(505) returned 505, status 1
waitpid(506, WNOHANG) returned 506, status 2
```

## Problem 13
**Q:** The child closes `STDOUT_FILENO` and then calls `printf()`. What happens?

**Ans:** **Nothing is printed.** `printf()` still returns the number of characters it buffered (23). When the buffer is flushed, `write(1, …)` fails with `EBADF` because fd 1 is closed. Only the child's stdout is closed; the parent's fd 1 is untouched.
```
child: printf returned 23, but stdout is closed     ← printed via stderr
parent: stdout still works
```

## Problem 14
**Q:** Create two children and connect the stdout of one to the stdin of the other with `pipe()`.

**Ans:** This is how a shell implements `echo … | wc -w`. Use `dup2()` to place the pipe ends on fd 1 and fd 0. Remember to **close all unused ends**: if the parent keeps the write end open, `wc` never sees EOF and waits forever.
```c
int p[2];
pipe(p);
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
```
```
4
```
