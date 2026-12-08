# Lab 10 – xv6: Add a System Call `getreadcount()` (design notes)

> **Context.** OSTEP project `initial-xv6`, the first kernel project: add a system call to the xv6 (x86) kernel. This is an **xv6 project**, so per the plan only the **question** and the **design approach** are recorded here. The design follows the xv6-public source layout (file and function names are xv6's).

---

## 1. The assignment (the "question")
| Item | Spec |
|---|---|
| New call | `int getreadcount(void)` |
| Returns | How many times **any** process has called `read()` since boot |
| Test | `test-getreadcount.sh` boots xv6 under QEMU and runs user test programs |

---

## 2. Background: how an xv6 system call flows
```
user: getreadcount()                     usys.S: movl $SYS_getreadcount, %eax; int $T_SYSCALL
   → trap.c: trap() → syscall()          syscall.c: num = proc->tf->eax; tf->eax = syscalls[num]()
   → sysproc.c: sys_getreadcount()       returns the counter → back in %eax for the user
```

---

## 3. Design
| File | Change |
|---|---|
| `syscall.h` | `#define SYS_getreadcount 22` (next free number) |
| `syscall.c` | `extern int sys_getreadcount(void);` and `[SYS_getreadcount] sys_getreadcount,` in `syscalls[]` |
| `usys.S` | `SYSCALL(getreadcount)` (generates the user-side stub) |
| `user.h` | `int getreadcount(void);` |
| `sysfile.c` | In `sys_read()`, increment the counter **at the very start** (it counts *calls*, even ones that fail argument checks) |
| `sysproc.c` (or `sysfile.c`) | `int sys_getreadcount(void) { return readcount; }` |
| `Makefile` | Add a user test program to `UPROGS` (e.g. `_readtest`) |

```c
// sysfile.c
struct spinlock readcount_lock;   // initlock(&readcount_lock, "readcount") at boot
int readcount = 0;

int sys_read(void) {
  acquire(&readcount_lock);       // xv6 runs on several CPUs: ++ isn't atomic
  readcount++;
  release(&readcount_lock);
  ...original body...
}

int sys_getreadcount(void) {
  int n;
  acquire(&readcount_lock);
  n = readcount;
  release(&readcount_lock);
  return n;
}
```

### 3.1 Points to watch
| Issue | Why |
|---|---|
| **Locking** | xv6 boots `CPUS=2` by default. Two concurrent `read()`s on different CPUs could lose an increment (exactly the CH26 race). Use a spinlock (or `__sync_fetch_and_add`) |
| Lock initialisation | Call `initlock()` once (e.g. from `main()` → a new `readcountinit()`), otherwise `acquire()` panics |
| Where to count | Count in `sys_read` (the system call), not in `fileread`/`readi`: the kernel also reads internally (e.g. `exec` loading a program), and those aren't user `read()` calls |
| Overflow | `int` is fine for the tests. A `uint` would last longer |

---

## 4. How to test (when QEMU is available)
```
$ make qemu-nox
$ readtest             # user program: c0 = getreadcount(); read(...) ×N; c1 = getreadcount()
c1 - c0 == N
```
Also try two processes reading at the same time: the total must equal the sum of their calls.
