# Lab 14 – xv6: Kernel Threads, `clone()` / `join()` (design notes)

> **Context.** OSTEP project `concurrency-xv6-threads`: add real kernel threads to xv6 (`clone`, `join`), then a user-level thread library with a **ticket lock** (CH26–CH28). xv6 project → question + design only.

---

## 1. The assignment (the "question")
| Item | Spec |
|---|---|
| `int clone(void(*fcn)(void*, void*), void *arg1, void *arg2, void *stack)` | New thread that **shares the address space**, copies the fds like `fork`, runs `fcn(arg1, arg2)` on the given one-page, page-aligned `stack` with fake return PC `0xffffffff`. Returns the new pid |
| `int join(void **stack)` | Wait for a child **thread** (same address space). Return its pid and store its stack pointer in `*stack`; −1 if there is none |
| `wait()` | Only waits for child **processes** (different address space). Frees the address space when the last user of it goes away |
| Library | `thread_create(fn, a1, a2)` (malloc a page-aligned stack + `clone`), `thread_join()` (`join` + free the stack), `lock_t` ticket lock with `lock_init/acquire/release` using x86 `xaddl` |

---

## 2. Design (kernel)
```c
// proc.c
int clone(void (*fcn)(void*, void*), void *arg1, void *arg2, void *stack) {
  struct proc *np, *cur = myproc();
  if ((uint)stack % PGSIZE != 0 || (uint)stack + PGSIZE > cur->sz) return -1;
  if ((np = allocproc()) == 0) return -1;

  np->pgdir = cur->pgdir;              // SHARE the page table (fork would copyuvm)
  np->sz = cur->sz;
  np->parent = cur;
  np->ustack = stack;                  // remember it for join()
  *np->tf = *cur->tf;                  // same registers ...

  uint ustack[3];                      // ... but a fresh user stack:
  ustack[0] = 0xffffffff;              //   fake return PC
  ustack[1] = (uint)arg1;              //   fcn(arg1, arg2)
  ustack[2] = (uint)arg2;
  uint sp = (uint)stack + PGSIZE - sizeof(ustack);
  if (copyout(np->pgdir, sp, ustack, sizeof(ustack)) < 0) { /* free np */ return -1; }
  np->tf->esp = sp;
  np->tf->eip = (uint)fcn;             // start in fcn
  np->tf->eax = 0;

  for (int i = 0; i < NOFILE; i++) if (cur->ofile[i]) np->ofile[i] = filedup(cur->ofile[i]);
  np->cwd = idup(cur->cwd);
  safestrcpy(np->name, cur->name, sizeof(cur->name));
  int pid = np->pid;
  acquire(&ptable.lock); np->state = RUNNABLE; release(&ptable.lock);
  return pid;
}
```

| Function | Rule |
|---|---|
| `join(void **stack)` | Like `wait()`, but only for children with `p->pgdir == cur->pgdir`. On ZOMBIE: `*stack = p->ustack`, free the kernel stack and the proc slot, **but not** the page directory |
| `wait()` | Only children with `p->pgdir != cur->pgdir`. Free the pgdir (`freevm`) only if no other proc still uses it (scan `ptable`, or keep a refcount per address space) |
| `exit()` | Unchanged. Re-parent orphans as usual |
| `growproc()` / `sbrk` | `sz` is shared state: after growing, update `sz` in **every** proc with the same pgdir, under a lock, so threads agree on the valid range |
| `kill`, `exec` in a thread | Simplest: allowed per process. (A full design would kill all threads in the group) |

---

## 3. Design (user library)
```c
// ulib / thread.c
int thread_create(void (*fn)(void*, void*), void *a1, void *a2) {
  void *mem = malloc(2 * PGSIZE);                 // over-allocate to page-align
  void *stack = (void *)(((uint)mem + PGSIZE - 1) & ~(PGSIZE - 1));
  ((void **)stack)[-1] = mem;                     // stash the real malloc pointer for free()
  return clone(fn, a1, a2, stack);
}
int thread_join(void) {
  void *stack; int pid = join(&stack);
  if (pid > 0) free(((void **)stack)[-1]);
  return pid;
}

typedef struct { volatile uint ticket, turn; } lock_t;
static inline uint fetch_and_add(volatile uint *p, uint v) {
  asm volatile("lock; xaddl %0, %1" : "+r"(v), "+m"(*p) : : "memory");
  return v;                                        // old value
}
void lock_init(lock_t *l)    { l->ticket = 0; l->turn = 0; }
void lock_acquire(lock_t *l) { uint my = fetch_and_add(&l->ticket, 1); while (l->turn != my) ; }
void lock_release(lock_t *l) { fetch_and_add(&l->turn, 1); }
```
- Note: storing the malloc pointer at `stack[-1]` uses the byte just **below** the aligned stack, which lies inside the extra page that was allocated, so it's safe.

---

## 4. Test ideas
1. 2 threads × 100,000 increments of a shared global under `lock_t` → exactly 200,000.
2. `join()` returns −1 when there are no threads; `wait()` ignores threads.
3. A thread calls `sbrk`/`malloc` → the other thread can use the new memory.
4. The parent exits while threads run → no use-after-free of the shared pgdir.
