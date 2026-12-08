# Lab 1 — Xv6 and Unix Utilities (util)
- Goal: get used to xv6 and its system calls by writing user programs in `user/`.
- Every new program: add `$U/_name\` to **`UPROGS`** in the `Makefile`, otherwise it isn't built or put into `fs.img`.
- User programs only have what's in `user/user.h` (syscalls + `ulib.c`, `printf.c`, `umalloc.c`). Always end `main` with **`exit(0)`** (returning from `main` is not enough in xv6).
- Test one part: `./grade-lab-util sleep` (or `make GRADEFLAGS=sleep grade`); everything: `make grade`.
- `fs.img` persists between runs → `make clean` for a fresh file system.

##### Task 1 — sleep (easy)
**Q:** Implement `sleep` in `user/sleep.c`: pause for a user-given number of **ticks** (time between two timer interrupts). Print an error if no argument is given.

**Ans:**
- The argument arrives as a string in `argv[1]` → `atoi`.
- Call the `sleep` **system call** (`user/usys.S` stub → `sys_sleep` in `kernel/sysproc.c`).
```c
#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  if(argc != 2){
    fprintf(2, "usage: sleep ticks\n");
    exit(1);
  }
  int n = atoi(argv[1]);
  sleep(n);
  exit(0);
}
```

##### Task 2 — pingpong (easy)
**Q:** In `user/pingpong.c`, "ping-pong" a byte between parent and child over **a pair of pipes** (one per direction). Child prints `<pid>: received ping`, writes the byte back, exits; parent reads it, prints `<pid>: received pong`, exits.

**Ans:**
![MIT6S081_Lab1_pingpong|500](../HW/Picture/MIT6S081_Lab1_pingpong.png)
- `pipe(p)` gives `p[0]` = read end, `p[1]` = write end. A pipe is **one-way**, so two are needed.
- Close the ends each process doesn't use.
```c
#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  int p2c[2], c2p[2];   // parent→child, child→parent
  char buf = 'x';

  pipe(p2c);
  pipe(c2p);

  if(fork() == 0){
    // child
    close(p2c[1]);
    close(c2p[0]);
    if(read(p2c[0], &buf, 1) != 1){
      fprintf(2, "child: read failed\n");
      exit(1);
    }
    printf("%d: received ping\n", getpid());
    write(c2p[1], &buf, 1);
    close(p2c[0]);
    close(c2p[1]);
    exit(0);
  } else {
    // parent
    close(p2c[0]);
    close(c2p[1]);
    write(p2c[1], &buf, 1);
    if(read(c2p[0], &buf, 1) != 1){
      fprintf(2, "parent: read failed\n");
      exit(1);
    }
    printf("%d: received pong\n", getpid());
    close(p2c[1]);
    close(c2p[0]);
    wait(0);
    exit(0);
  }
}
```

##### Task 3 — primes (moderate/hard)
**Q:** In `user/primes.c`, write a **concurrent prime sieve** with pipes (Doug McIlroy's idea). The first process feeds 2 … 35 into a pipeline; for each prime create one process that reads from its left neighbor and writes to its right neighbor. Output `prime 2` … `prime 31`. The main process must exit only after the whole pipeline has finished.

**Ans:**
![MIT6S081_Lab1_primes|750](../HW/Picture/MIT6S081_Lab1_primes.png)
- Each stage: the **first** number it reads is a prime `p`; then it forwards only numbers **not divisible by `p`** to the next stage.
- Create the next stage **only when needed** (when a number survives the filter).
- Write raw 4-byte `int`s into the pipe (no text formatting).
- `read` returns **0** when every write end is closed → that's how "end of stream" propagates. So **close every fd a process doesn't need**, otherwise the read never returns 0 (and xv6 runs out of fds).
- Every stage **waits** for its child → the main process exits last.
```c
#include "kernel/types.h"
#include "user/user.h"

// One pipeline stage: reads numbers from fd `left`, never returns.
void
stage(int left)
{
  int p;
  if(read(left, &p, sizeof(p)) != sizeof(p)){
    // no numbers left: end of the pipeline
    close(left);
    exit(0);
  }
  printf("prime %d\n", p);

  int right[2];
  pipe(right);
  if(fork() == 0){
    // child = next stage
    close(right[1]);
    close(left);
    stage(right[0]);
  }
  // this stage: filter
  close(right[0]);
  int n;
  while(read(left, &n, sizeof(n)) == sizeof(n)){
    if(n % p != 0)
      write(right[1], &n, sizeof(n));
  }
  close(left);
  close(right[1]);     // next stage's read() now returns 0 eventually
  wait(0);
  exit(0);
}

int
main(int argc, char *argv[])
{
  int p[2];
  pipe(p);
  if(fork() == 0){
    close(p[1]);
    stage(p[0]);
  }
  close(p[0]);
  for(int i = 2; i <= 35; i++)
    write(p[1], &i, sizeof(i));
  close(p[1]);
  wait(0);
  exit(0);
}
```
> 💡 Each stage holds only **2–3 fds** (left read end, right write end) — xv6 allows 16 per process (`NOFILE`).

##### Task 4 — find (moderate)
**Q:** Write `user/find.c`: find all files in a directory tree with a given name, e.g. `find . b` → `./b`, `./a/b`.

**Ans:**
- Start from `user/ls.c`: open the path, `fstat` it; for a directory, `read` it as an array of `struct dirent {inum, name[DIRSIZ]}`.
- Skip entries with `inum == 0` (free slot), and **don't recurse into `.` and `..`** (infinite loop).
- Compare names with **`strcmp`** (not `==`).
```c
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"

// last path component, e.g. "a/b" -> "b"
char*
basename(char *path)
{
  char *p;
  for(p = path + strlen(path); p >= path && *p != '/'; p--)
    ;
  return p + 1;
}

void
find(char *path, char *target)
{
  char buf[512], *p;
  int fd;
  struct dirent de;
  struct stat st;

  if((fd = open(path, 0)) < 0){
    fprintf(2, "find: cannot open %s\n", path);
    return;
  }
  if(fstat(fd, &st) < 0){
    fprintf(2, "find: cannot stat %s\n", path);
    close(fd);
    return;
  }

  switch(st.type){
  case T_DEVICE:
  case T_FILE:
    if(strcmp(basename(path), target) == 0)
      printf("%s\n", path);
    break;

  case T_DIR:
    if(strlen(path) + 1 + DIRSIZ + 1 > sizeof buf){
      printf("find: path too long\n");
      break;
    }
    strcpy(buf, path);
    p = buf + strlen(buf);
    *p++ = '/';
    while(read(fd, &de, sizeof(de)) == sizeof(de)){
      if(de.inum == 0)
        continue;
      if(strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0)
        continue;
      memmove(p, de.name, DIRSIZ);
      p[DIRSIZ] = 0;
      find(buf, target);          // recurse (also matches the name itself)
    }
    break;
  }
  close(fd);
}

int
main(int argc, char *argv[])
{
  if(argc != 3){
    fprintf(2, "usage: find dir name\n");
    exit(1);
  }
  find(argv[1], argv[2]);
  exit(0);
}
```

##### Task 5 — xargs (moderate)
**Q:** Write `user/xargs.c`: read lines from standard input and run a command once per line, with the line appended as extra arguments (like `xargs -n 1`). `echo hello too | xargs echo bye` → `bye hello too`.

**Ans:**
- Build `argv` = the command's own args (`argv[1..]`) + the words of the line, ending with 0. `MAXARG` (32) in `kernel/param.h` bounds the array.
- Read **one char at a time** until `'\n'`; split on spaces.
- For each line: `fork`, child `exec`s, parent `wait`s.
```c
#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  char *args[MAXARG];
  char line[512];
  int base = 0;

  if(argc < 2){
    fprintf(2, "usage: xargs command [args...]\n");
    exit(1);
  }
  for(int i = 1; i < argc && base < MAXARG - 1; i++)
    args[base++] = argv[i];

  while(1){
    // read one line
    int n = 0;
    char c;
    int got;
    while((got = read(0, &c, 1)) == 1 && c != '\n'){
      if(n < sizeof(line) - 1)
        line[n++] = c;
    }
    if(got != 1 && n == 0)
      break;                    // EOF and nothing left
    line[n] = 0;

    // split the line into words appended after the command's args
    int k = base;
    char *p = line;
    while(*p && k < MAXARG - 1){
      while(*p == ' ') *p++ = 0;
      if(*p == 0) break;
      args[k++] = p;
      while(*p && *p != ' ') p++;
    }
    args[k] = 0;

    if(fork() == 0){
      exec(args[0], args);
      fprintf(2, "xargs: exec %s failed\n", args[0]);
      exit(1);
    }
    wait(0);
    if(got != 1)
      break;                    // last line had no '\n'
  }
  exit(0);
}
```
- Test: `sh < xargstest.sh` → three `hello` lines (the many `$` come from the shell reading commands from a file).

##### Optional challenges
- `uptime` program (uses the `uptime` syscall); regular expressions in `find` (borrow `grep.c`'s matcher); shell improvements (no `$` when reading from a file, `;` lists, `( )`, history, tab completion).
