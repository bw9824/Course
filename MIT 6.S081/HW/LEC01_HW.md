# LEC01 HW — Introduction and Examples
- Reading: xv6 book ch. 1 "Operating system interfaces"
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** What does `fork()` return in the parent and in the child, and what does the child inherit?

**Ans:**
- Parent: the child's PID (> 0); child: 0; error: −1.
- Child gets a **copy** of the parent's memory (text, data, stack), registers and the **file-descriptor table** (same open files, shared offsets). Changes after `fork` are not visible to the other process.

## Problem 2
**Q:** Why does the shell `fork` and then `exec` in the child, instead of just calling `exec`?

**Ans:**
- `exec` **replaces** the calling process's memory with the new program; it never returns on success.
- If the shell exec'd directly, the shell itself would be gone. Forking first keeps the parent shell alive (it `wait`s for the child).
- The gap between `fork` and `exec` is where the child sets up **I/O redirection** (close/open, dup) without affecting the shell.

## Problem 3
**Q:** How does `echo hello > out` redirect output, given that `echo` knows nothing about files?

**Ans:**
![MIT6S081_LEC01_redirect_fd|600](Picture/MIT6S081_LEC01_redirect_fd.png)
- In the child: `close(1); open("out", O_WRONLY|O_CREATE);` → `open` returns the **lowest free fd = 1**.
- Then `exec("echo", ...)`: the fd table survives `exec`, so `echo` writes to fd 1, which is now the file.

## Problem 4
**Q:** What does `pipe(p)` create, and why must unused pipe ends be closed?

**Ans:**
- A kernel buffer with a read end `p[0]` and a write end `p[1]`.
- `read` on an empty pipe blocks until data arrives **or all write ends are closed** (then returns 0 = EOF). If a process forgets to close its copy of the write end, the reader never sees EOF and hangs.

## Problem 5
**Q:** Q from the reading: what is the difference between `open`'s fd offset sharing after `fork` and after `dup`?

**Ans:**
- Both share **one** underlying file object → one offset. So `(echo hello; echo world) > out` writes both lines sequentially rather than overwriting.
- Two separate `open` calls of the same file give **independent** offsets.
