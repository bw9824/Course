# CH27 HW – Thread API (`helgrind`)

> **Context.** Homework for CH27 (Interlude: Thread API). You run small pthread programs under **`valgrind --tool=helgrind`**, a dynamic race and lock-order checker, and interpret what it reports. Programs: `main-race.c`, `main-deadlock.c`, `main-deadlock-global.c`, `main-signal.c`, `main-signal-cv.c` (from `ostep-homework/threads-api`). Built with `gcc -g … -pthread`. Every report below is real helgrind output (valgrind 3.x on Linux).

## Problem 1
**Q:** Build `main-race.c`. Find the race by reading the code, then run helgrind. Does it point to the right lines? What other information does it give?

**Ans:** Both the worker and `main` do `balance++` with no lock:
```c
int balance = 0;
void* worker(void* arg) { balance++; return NULL; }   // line 8
int main(...) {
    Pthread_create(&p, NULL, worker, NULL);            // line 14
    balance++;                                          // line 15
    Pthread_join(p, NULL);
}
```
helgrind points to **exactly those lines**, for both the read and the write half of `++`:
```
Possible data race during read of size 4 at 0x10C014 by thread #1
   at 0x109236: main (main-race.c:15)
 This conflicts with a previous write of size 4 by thread #2
   at 0x1091BE: worker (main-race.c:8)
Possible data race during write of size 4 at 0x10C014 by thread #1
   at 0x10923F: main (main-race.c:15)
   at 0x1091BE: worker (main-race.c:8)
ERROR SUMMARY: 2 errors from 2 contexts
```
It also reports the **address** and **size** of the variable, **which threads** were involved and where they were created (`main-race.c:14`), and that **no locks were held**.

## Problem 2
**Q:** Remove one of the offending lines. Then add a lock around one update, then around both. What does helgrind report each time?

**Ans:**
| Change | helgrind |
|---|---|
| Remove `balance++` in `main` | **0 errors**: only one thread touches `balance` |
| Lock only the worker's update | **2 errors**: a lock helps only if **every** access uses it |
| Lock both updates (same mutex) | **0 errors** |
```c
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
void* worker(void* arg) { Pthread_mutex_lock(&m); balance++; Pthread_mutex_unlock(&m); return NULL; }
// main:                  Pthread_mutex_lock(&m); balance++; Pthread_mutex_unlock(&m);
```

## Problem 3
**Q:** Look at `main-deadlock.c`. What problem might it have?

**Ans:** **Lock-order deadlock**: thread 0 takes `m1` then `m2`, thread 1 takes `m2` then `m1`. If each gets its first lock before the other gets its second, both wait forever (circular wait, CH32).
```c
if ((long long) arg == 0) { Pthread_mutex_lock(&m1); Pthread_mutex_lock(&m2); }
else                      { Pthread_mutex_lock(&m2); Pthread_mutex_lock(&m1); }
```

## Problem 4
**Q:** Run helgrind on `main-deadlock.c`. What does it report?

**Ans:** A **lock order violation**, even on a run that didn't actually hang:
```
Thread #3: lock order "0x10C040 before 0x10C080" violated
Observed (incorrect) order is: acquisition of lock at 0x10C080
   by 0x109288: worker (main-deadlock.c:13)
   followed by a later acquisition of lock at 0x10C040
   by 0x1092C3: worker (main-deadlock.c:14)
Required order was established by acquisition of lock at 0x10C040
   by 0x10920E: worker (main-deadlock.c:10)
   followed by a later acquisition of lock at 0x10C080
   by 0x109249: worker (main-deadlock.c:11)
ERROR SUMMARY: 1 errors from 1 contexts
```
helgrind keeps a graph of "lock A was held while acquiring lock B". A **cycle** in that graph is a **possible** deadlock.

## Problem 5
**Q:** Run helgrind on `main-deadlock-global.c`. Does it have the same problem? Should helgrind report the same error? What does this tell you about tools like helgrind?

**Ans:** The code takes a global lock `g` before `m1`/`m2`, so only one thread at a time can be acquiring them → it **can't deadlock**. Yet helgrind reports **the same lock-order violation** (main-deadlock-global.c:12–16).
- The report is a **false positive**: helgrind only sees the inconsistent m1/m2 order, not that `g` serialises it.
- Lesson: these tools are **heuristics**. They find real bugs, but you still have to **reason about each report** yourself.

## Problem 6
**Q:** Look at `main-signal.c`. Why is it inefficient, especially if the child takes a long time?

**Ans:** The parent **spin-waits** on a plain variable:
```c
while (done == 0)
    ;                     // burns a CPU the whole time the child runs
```
If the child runs for a long time, the parent wastes a whole CPU. On a single CPU it even slows the child down, because the two compete for the processor.

## Problem 7
**Q:** Run helgrind on `main-signal.c`. What does it report? Is the code correct?

**Ans:** It reports a **data race on `done`** (write in `worker`, line 9; read in `main`, line 16):
```
Possible data race during read of size 4 at 0x10C014 by thread #1
   at 0x109245: main (main-signal.c:16)
   at 0x1091C8: worker (main-signal.c:9)
ERROR SUMMARY: 1 errors from 1 contexts
```
**Not correct in general.** `done` isn't `volatile` or atomic, so the compiler may hoist the load out of the loop and spin forever (e.g., at `-O2`). There is also no memory barrier: on weakly ordered CPUs the parent might see `done = 1` before the child's earlier writes, such as the `printf` buffer state.

## Problem 8
**Q:** Look at `main-signal-cv.c`. Why is it preferred: correctness, performance, or both?

**Ans:** **Both.**
```c
void signal_done(synchronizer_t *s) {          void signal_wait(synchronizer_t *s) {
    Pthread_mutex_lock(&s->lock);                  Pthread_mutex_lock(&s->lock);
    s->done = 1;                                   while (s->done == 0)
    Pthread_cond_signal(&s->cond);                     Pthread_cond_wait(&s->cond, &s->lock);
    Pthread_mutex_unlock(&s->lock);                Pthread_mutex_unlock(&s->lock);
}                                              }
```
- **Correctness**: `done` is only read or written while holding the lock, so there is no race. Lock and unlock are also memory barriers. The `while` loop handles spurious wakeups.
- **Performance**: the waiter **sleeps** in `cond_wait` instead of spinning, so its CPU is free for the child.

## Problem 9
**Q:** Run helgrind on `main-signal-cv.c`. Any errors?

**Ans:** **None.**
```
ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 7 from 7)
```
