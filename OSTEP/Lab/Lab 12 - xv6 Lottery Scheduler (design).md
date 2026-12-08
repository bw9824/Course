# Lab 12 – xv6: Lottery Scheduler (design notes)

> **Context.** OSTEP project `scheduling-xv6-lottery`: replace xv6's round-robin scheduler with a **lottery scheduler** (CH09). It adds `settickets()` and `getpinfo()`, and you make a graph showing CPU share ∝ tickets. xv6 project → question + design only.

---

## 1. The assignment (the "question")
| Item | Spec |
|---|---|
| `int settickets(int number)` | Set the caller's tickets. Default 1. Return −1 if `number < 1` |
| `int getpinfo(struct pstat *)` | Fill in the (fixed) `pstat` for every process slot. Return −1 on a NULL or bad pointer |
| Inheritance | `fork()`: the child gets the **parent's** ticket count |
| Scheduler | Each time slice, draw a random ticket among the **RUNNABLE** processes; the winner runs |
| Deliverable | A graph: 3 processes with 30 : 20 : 10 tickets → ticks accumulate in a 3 : 2 : 1 ratio |
```c
struct pstat {
  int inuse[NPROC];   // whether this slot of the process table is in use (1 or 0)
  int tickets[NPROC]; // the number of tickets this process has
  int pid[NPROC];     // the PID of each process
  int ticks[NPROC];   // the number of ticks each process has accumulated
};
```

---

## 2. Design
| File | Change |
|---|---|
| `proc.h` | `struct proc` + `int tickets; int ticks;` |
| `proc.c: allocproc()` | `p->tickets = 1; p->ticks = 0;` |
| `proc.c: fork()` | `np->tickets = curproc->tickets;` |
| `proc.c: scheduler()` | Lottery instead of the round-robin loop (below) |
| `sysproc.c` | `sys_settickets`, `sys_getpinfo` (copy from `ptable` under `ptable.lock`) |
| `pstat.h`, syscall plumbing, a user `ps`/test program | — |

```c
// proc.c - a tiny in-kernel PRNG (xorshift; seeded from ticks at boot)
static uint rng_state = 2463534242;
static uint rand(void) {
  rng_state ^= rng_state << 13; rng_state ^= rng_state >> 17; rng_state ^= rng_state << 5;
  return rng_state;
}

void scheduler(void) {
  struct proc *p; struct cpu *c = mycpu(); c->proc = 0;
  for (;;) {
    sti();
    acquire(&ptable.lock);
    int total = 0;                                   // 1. total tickets of RUNNABLE procs
    for (p = ptable.proc; p < &ptable.proc[NPROC]; p++)
      if (p->state == RUNNABLE) total += p->tickets;
    if (total > 0) {
      int winner = rand() % total, counter = 0;      // 2. draw
      for (p = ptable.proc; p < &ptable.proc[NPROC]; p++) {
        if (p->state != RUNNABLE) continue;
        counter += p->tickets;                       // 3. walk until counter > winner (Fig 9.1)
        if (counter > winner) break;
      }
      c->proc = p; switchuvm(p); p->state = RUNNING;
      int start = ticks;
      swtch(&(c->scheduler), p->context);            // run one time slice
      switchkvm();
      p->ticks += (ticks - start) ? (ticks - start) : 1;   // account the slice
      c->proc = 0;
    }
    release(&ptable.lock);
  }
}
```

### 2.1 Design points
| Point | Decision |
|---|---|
| Only RUNNABLE processes | Sleeping processes' tickets must not be drawn, otherwise CPU time is wasted on nobody |
| Random numbers | No libc in the kernel → a small PRNG (xorshift / LCG). Modulo bias is negligible for small totals |
| `ticks` accounting | Count scheduled slices (or timer ticks while running), which is what the graph plots |
| Multi-CPU | Each CPU runs `scheduler()`; `ptable.lock` keeps the draw and the state change atomic. Graphs are cleaner with `CPUS=1` |
| Validation in `getpinfo` | `argptr(0, (char**)&ps, sizeof(*ps))` rejects bad pointers |

---

## 3. Expected graph
A user program forks 3 spinning children with `settickets(30/20/10)` and calls `getpinfo` every N ticks. Their cumulative `ticks` lines have slopes ≈ 3 : 2 : 1. They are noisy over short intervals and converge over long ones (the same unfairness effect as CH09 HW Q3–Q4).
