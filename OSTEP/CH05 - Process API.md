# Interlude: Process API

> Context: CH04 described what a process *is*; this interlude shows how UNIX programs **create and control** processes. UNIX uses an unusual pair, **`fork()` + `exec()`**, plus **`wait()`**. Splitting "create" from "run" is what makes the shell (redirection, pipes) so easy to build.

![OSTEP_CH05_shell_fork_exec_wait|750](Picture/OSTEP_CH05_shell_fork_exec_wait.png)

## 1. fork()
```c
// p1.c (Fig 5.1)
printf("hello (pid:%d)\n", (int) getpid());
int rc = fork();
if (rc < 0) {                 // fork failed
    fprintf(stderr, "fork failed\n"); exit(1);
} else if (rc == 0) {         // child (new process)
    printf("child (pid:%d)\n", (int) getpid());
} else {                      // parent goes down this path
    printf("parent of %d (pid:%d)\n", rc, (int) getpid());
}
```
```
hello (pid:29146)
parent of 29147 (pid:29146)
child (pid:29147)
```
- Child = **almost exact copy** of the parent: its own address space, registers, PC.
- The child doesn't start at `main()`; it comes alive **as if it had just returned from `fork()`**.

| Who | `fork()` returns |
|---|---|
| Parent | Child's **PID** (> 0) |
| Child | **0** |
| Failure | < 0 |
- Output order is **non-deterministic**: the CPU scheduler decides who runs first.

## 2. wait()
```c
// p2.c (Fig 5.2): parent waits for the child
} else {
    int rc_wait = wait(NULL);
    printf("parent of %d (rc_wait:%d) (pid:%d)\n", rc, rc_wait, (int) getpid());
}
```
- The parent blocks until the child exits → output becomes **deterministic** (child always first).
- `waitpid()` waits for one specific child.

## 3. exec()
```c
// p3.c (Fig 5.3): the child runs "wc p3.c"
char *myargs[3];
myargs[0] = strdup("wc");     // program: "wc" (word count)
myargs[1] = strdup("p3.c");   // argument: file to count
myargs[2] = NULL;             // marks end of array
execvp(myargs[0], myargs);    // runs word count
printf("this shouldn't print out");
```
```
29 107 1030 p3.c
```
- Loads code + static data from the executable, **overwrites** the current code segment, re-initializes heap and stack, then runs the program with `argv`.
- Does **not** create a new process — it **transforms** the current one.
- A successful `exec()` **never returns**.
- Linux variants: `execl()`, `execlp()`, `execle()`, `execv()`, `execvp()`, `execvpe()`.

## 4. Why Separate fork() and exec()?
- Shell loop: print prompt → read command → `fork()` → child `exec()`s the command → parent `wait()`s → prompt again.
- Between `fork()` and `exec()` the child still runs shell code and can **change its environment**.

### Redirection: `wc p4.c > newfile.txt`
```c
// p4.c (Fig 5.4)
int rc = fork();
if (rc == 0) {
    close(STDOUT_FILENO);                                          // close fd 1
    open("./p4.output", O_CREAT|O_WRONLY|O_TRUNC, S_IRWXU);        // reuses fd 1
    char *myargs[3] = { strdup("wc"), strdup("p4.c"), NULL };
    execvp(myargs[0], myargs);                                     // wc writes to the file
} else {
    int rc_wait = wait(NULL);
}
```
```
prompt> ./p4
prompt> cat p4.output
32 109 846 p4.c
```
- UNIX gives out the **lowest free fd** → the newly opened file becomes stdout. `wc` has no idea it was redirected.
- **Pipes** (`grep -o foo file | wc -l`): `pipe()` connects one process's output to the next one's input.

> 💡 **Lampson's Law — "Get it right."** Neither abstraction nor simplicity replaces getting it right. fork/exec is the right design for UNIX.

## 5. Process Control and Users
| Mechanism | Meaning |
|---|---|
| `kill()` | Send a **signal** to a process |
| `SIGINT` (Ctrl-C) | Interrupt (normally terminate) |
| `SIGTSTP` (Ctrl-Z) | Stop (pause); resume with `fg` |
| `signal()` | A process catches a signal and runs handler code |
- **Users**: you can only signal/control **your own** processes.
- **Superuser (root)**: can control any process (e.g., kill anything) — use sparingly; run as a normal user.

## 6. Useful Tools
| Tool | Use |
|---|---|
| `ps` | List processes |
| `top` | Live view of processes and resource use |
| `kill`, `killall` | Send signals |
| `man` | **RTFM** — read the man pages |

> ⚠️ `fork()` has critics: Baumann et al., "A fork() in the road" (HotOS '19) — complex, slow for large address spaces, bad with threads. `posix_spawn()` is an alternative.

> 💡 Key terms: **PID**, **parent / child**, `fork()`, `exec()`, `wait()`, **signals**, **superuser**.
