# Lab 2 — System Calls (syscall)
- Goal: add new system calls to xv6 → see how a call travels from user space into the kernel.
- Reading: xv6 book ch. 2 and §4.3–4.4; files `user/user.h`, `user/usys.pl`, `kernel/syscall.h`, `kernel/syscall.c`, `kernel/proc.h`, `kernel/proc.c`.
- At the start `make grade` can't even exec `trace` and `sysinfotest` → add the syscalls and stubs.

![MIT6S081_Lab2_add_syscall|750](../HW/Picture/MIT6S081_Lab2_add_syscall.png)

##### Task 1 — System call tracing (moderate)
**Q:** Add `trace(int mask)`: bits of `mask` select syscalls to trace (e.g. `trace(1 << SYS_fork)`). When a traced syscall is about to **return**, print `pid: syscall name -> return value`. Tracing applies to the calling process **and the children it forks later**, not to other processes. `user/trace.c` is provided.
```
$ trace 32 grep hello README
3: syscall read -> 1023
3: syscall read -> 966
3: syscall read -> 70
3: syscall read -> 0
```

**Ans:**
1. **User side** — `Makefile`: add `$U/_trace`; `user/user.h`: `int trace(int);`; `user/usys.pl`: `entry("trace");` (perl generates the `ecall` stub in `usys.S`).
2. **Syscall number** — `kernel/syscall.h`: `#define SYS_trace 22`.
3. **Remember the mask** in `struct proc` (`kernel/proc.h`): `int mask;`
4. **Kernel function** — `kernel/sysproc.c`:
```c
uint64
sys_trace(void)
{
  int mask;
  if(argint(0, &mask) < 0)   // 1st argument, from trapframe->a0
    return -1;
  myproc()->mask = mask;
  return 0;
}
```
5. **Inherit on fork** — `kernel/proc.c`, in `fork()` next to `np->sz = p->sz;`:
```c
  np->mask = p->mask;
```
	- Also clear it for fresh processes: `p->mask = 0;` in `freeproc()` (slots are reused).
6. **Print in `syscall()`** — `kernel/syscall.c`: register the function and add a name table indexed by number:
```c
extern uint64 sys_trace(void);
...
[SYS_trace]   sys_trace,
...
static char *syscall_names[] = {
[SYS_fork] "fork",   [SYS_exit] "exit",     [SYS_wait] "wait",     [SYS_pipe] "pipe",
[SYS_read] "read",   [SYS_kill] "kill",     [SYS_exec] "exec",     [SYS_fstat] "fstat",
[SYS_chdir] "chdir", [SYS_dup] "dup",       [SYS_getpid] "getpid", [SYS_sbrk] "sbrk",
[SYS_sleep] "sleep", [SYS_uptime] "uptime", [SYS_open] "open",     [SYS_write] "write",
[SYS_mknod] "mknod", [SYS_unlink] "unlink", [SYS_link] "link",     [SYS_mkdir] "mkdir",
[SYS_close] "close", [SYS_trace] "trace",   [SYS_sysinfo] "sysinfo",
};

void
syscall(void)
{
  int num;
  struct proc *p = myproc();

  num = p->trapframe->a7;
  if(num > 0 && num < NELEM(syscalls) && syscalls[num]) {
    p->trapframe->a0 = syscalls[num]();
    if((p->mask >> num) & 1)
      printf("%d: syscall %s -> %d\n", p->pid, syscall_names[num], p->trapframe->a0);
  } else {
    printf("%d %s: unknown sys call %d\n", p->pid, p->name, num);
    p->trapframe->a0 = -1;
  }
}
```
- `trace 2147483647` (all 31 low bits) shows `exec -> 3`: after a successful `exec`, `a0` = `argc`.

##### Task 2 — Sysinfo (moderate)
**Q:** Add `sysinfo(struct sysinfo *)`: fill `freemem` (bytes of free memory) and `nproc` (number of processes whose state is not `UNUSED`), and copy the struct back to user space. Pass `sysinfotest`.

**Ans:**
- Same plumbing as `trace` (`SYS_sysinfo 23`, `Makefile` `$U/_sysinfotest`). In `user/user.h` the struct must be **pre-declared**:
```c
struct sysinfo;
int sysinfo(struct sysinfo *);
```
- **Free memory** — new function in `kernel/kalloc.c` (walk the free list under the lock):
```c
uint64
freemem(void)
{
  struct run *r;
  uint64 n = 0;
  acquire(&kmem.lock);
  for(r = kmem.freelist; r; r = r->next)
    n++;
  release(&kmem.lock);
  return n * PGSIZE;
}
```
- **Process count** — new function in `kernel/proc.c`:
```c
uint64
nproc(void)
{
  struct proc *p;
  uint64 n = 0;
  for(p = proc; p < &proc[NPROC]; p++){
    acquire(&p->lock);
    if(p->state != UNUSED)
      n++;
    release(&p->lock);
  }
  return n;
}
```
- Declare both in `kernel/defs.h`. The syscall copies the struct out with **`copyout`** (the user pointer is a user virtual address — the kernel can't just dereference it; see `sys_fstat` → `filestat`):
```c
#include "sysinfo.h"

uint64
sys_sysinfo(void)
{
  uint64 addr;              // user pointer to struct sysinfo
  struct sysinfo info;

  if(argaddr(0, &addr) < 0)
    return -1;
  info.freemem = freemem();
  info.nproc = nproc();
  if(copyout(myproc()->pagetable, addr, (char *)&info, sizeof(info)) < 0)
    return -1;
  return 0;
}
```
> 💡 `copyout` walks the **user** page table in software (`walkaddr`) and fails for invalid addresses — `sysinfotest` passes a bad pointer and expects `-1`, not a kernel crash.

##### Optional challenges
- Print the arguments of traced syscalls; compute a load average and export it through `sysinfo`.
