# Lab 11 – xv6: `trace()` / `getcount()` (design notes)

> **Context.** OSTEP project `initial-xv6-tracer`, a variant of Lab 10 with two system calls: trace how many times a given **pathname** is opened. xv6 project → question + design only.

---

## 1. The assignment (the "question")
| Call | Spec |
|---|---|
| `int trace(const char *pathname)` | Save the pathname (max 256 bytes) in the kernel, **reset the counter to 0**, enable tracing. Returns 0, or −1 on a bad pointer. The file need not exist |
| `int getcount(void)` | Number of `open()` calls (by **any** process) whose path argument **equals** the traced path since `trace()`. 0 if tracing was never enabled |

---

## 2. Design
| File | Change |
|---|---|
| `syscall.h` / `syscall.c` / `usys.S` / `user.h` | Register `SYS_trace` and `SYS_getcount` (same steps as Lab 10) |
| `sysfile.c` | Kernel state + `sys_trace`, `sys_getcount`; hook in `sys_open` |

```c
// sysfile.c
static struct spinlock tracelock;        // initlock(&tracelock, "trace") at boot
static char trace_path[256];
static int trace_enabled = 0, trace_count = 0;

int sys_trace(void) {
  char *path;
  if (argstr(0, &path) < 0)              // validates the user pointer + NUL within user memory
    return -1;
  acquire(&tracelock);
  safestrcpy(trace_path, path, sizeof(trace_path));
  trace_count = 0;
  trace_enabled = 1;
  release(&tracelock);
  return 0;
}

int sys_getcount(void) {
  acquire(&tracelock);
  int n = trace_enabled ? trace_count : 0;
  release(&tracelock);
  return n;
}

int sys_open(void) {
  char *path; int omode;
  if (argstr(0, &path) < 0 || argint(1, &omode) < 0)
    return -1;
  acquire(&tracelock);                   // count the CALL, even if open then fails
  if (trace_enabled && strncmp(path, trace_path, sizeof(trace_path)) == 0)
    trace_count++;
  release(&tracelock);
  ...original body...
}
```

### 2.1 Design points
| Point | Decision |
|---|---|
| Copying the path | Never keep the **user** pointer: the user can free or change it. Copy it into a kernel buffer with `argstr` + `safestrcpy` |
| Bad pointer | `argstr()` fails for addresses outside the process's memory → return −1 |
| Matching | Exact string compare on the pathname as passed (`"a"` and `"./a"` are different paths, as the spec implies) |
| Concurrency | One spinlock protects path + counter + enabled flag (multi-CPU) |
| Count failed opens? | Yes: the spec counts *calls to open* with that path, and the file need not exist |

---

## 3. Test idea
```
trace("foo"); open("foo", O_CREATE|O_RDWR); open("foo", 0); open("bar", 0);
fork → child opens "foo" twice
getcount() == 4
```
