# CH32 HW – Common Concurrency Problems (`vector-*.c`)

> **Context.** Homework for CH32 (Concurrency Bugs). Each program runs threads that repeatedly call `vector_add(&v[a], &v[b])`, which locks both vectors and adds `b` into `a`. The variants show different deadlock strategies:
>
> | Program | Strategy |
> |---|---|
> | `vector-deadlock` | plain (can deadlock) |
> | `vector-global-order` | lock ordering by address |
> | `vector-try-wait` | trylock + back off |
> | `vector-avoid-hold-and-wait` | global lock around acquisition |
> | `vector-nolock` | atomic fetch-and-add per element |
>
> Flags: `-n` threads, `-l` loops, `-d` make odd threads add in the **opposite** order (src↔dst), `-p` give every thread its **own** pair of vectors (parallelism), `-t` timing, `-v` trace.
>
> **Test machine: 2 vCPUs.** Timings are noisy, so look at the trends. "Hung" = killed by a 2-second `timeout`.

## Problem 1
**Q:** `./vector-deadlock -n 2 -l 1 -v`. Explain the output. How does it change from run to run?

**Ans:**
```
->add(0, 1)                         ->add(0, 1)
<-add(0, 1)                         <-add(0, 1)
              ->add(0, 1)          ->add(0, 1)
              <-add(0, 1)          <-add(0, 1)
   (run 1: thread 0 first)              (run 2: thread 1 first)
```
Each thread does one `add(v0, v1)`. The indentation shows which thread is printing (thread 1 is indented). The **order varies** between runs depending on which thread gets scheduled first. Without `-d`, both lock `v0` then `v1` (the same order) → **no deadlock** possible.

## Problem 2
**Q:** Add `-d` and raise `-l` above 1. What happens? Does it always deadlock?

**Ans:** With `-d`, thread 1 calls `add(v1, v0)`, so it locks `v1` and then `v0`: the opposite order → **possible circular wait**. It does **not** always deadlock: thread 0 must hold `v0` at the exact moment thread 1 holds `v1`. More loops = more chances.

| `-d -n 2 -l` | 1 | 10 | 100 | 1000 | 10000 |
|---|---|---|---|---|---|
| Runs hung (of 20) | 0 | 0 | 5 (25%) | 19 (95%) | **20 (100%)** |

![OSTEP_HW_CH32_deadlock|650](../Picture/OSTEP_HW_CH32_deadlock.png)

## Problem 3
**Q:** How does `-n` affect the outcome? Is there a value of `-n` that guarantees no deadlock?

**Ans:**
| `-d -l 10000` | `-n 1` | `-n 2` | `-n 3` | `-n 4` | `-n 8` |
|---|---|---|---|---|---|
| Runs hung | **0/10** | 20/20 | 10/10 | 10/10 | 10/10 |
**Only `-n 1`** is safe: a single thread can't form a cycle. With ≥ 2 threads, `-d` gives some threads the reversed order, and with enough loops a deadlock is practically certain.

## Problem 4
**Q:** Look at `vector-global-order.c`. Why does it avoid deadlock? Why is there a special case when source and destination are the same vector?

**Ans:**
```c
if (v_dst < v_src)      { lock(&v_dst->lock); lock(&v_src->lock); }
else if (v_dst > v_src) { lock(&v_src->lock); lock(&v_dst->lock); }
else                    { lock(&v_src->lock); }        // same vector
```
- It **always locks the lower address first**, whatever the argument order. Every thread acquires locks in the same global order, so a **circular wait can't form**.
- **Special case**: if `dst == src`, locking "both" would lock the **same non-recursive mutex twice** → the thread deadlocks with **itself**. So it locks once (and unlocks once).

## Problem 5
**Q:** `-t -n 2 -l 100000 -d`: how long does it take? How does the time change as you add loops or threads?

**Ans:** (`vector-global-order`)

| Setting | Time |
|---|---|
| `-n 2 -l 100000` | 0.02 s |
| `-n 2 -l 200000` | 0.04 s |
| `-n 2 -l 400000` | 0.10 s |
| `-n 4 -l 100000` | 0.03 s |
| `-n 8 -l 100000` | 0.06 s |
- Time grows **linearly with loops**.
- It grows roughly **linearly with threads**, because all threads share the same two vectors and therefore the same locks: more threads means more serialised work, not more parallelism.

## Problem 6
**Q:** What happens with `-p`? How should performance differ when threads add different vectors versus the same ones?

**Ans:** With `-p` each thread uses its own vectors → **no lock contention**, so threads can run truly in parallel:

| `vector-global-order -l 100000` | `-n 2` | `-n 4` | `-n 8` |
|---|---|---|---|
| shared vectors | 0.02 | 0.03 | 0.06 |
| `-p` (own vectors) | 0.02 | 0.02 | **0.03** |
On 2 CPUs the speed-up is limited to ~2×, but `-p` scales clearly better. On a many-core machine the gap would be much larger.

## Problem 7
**Q:** `vector-try-wait.c`: is the first `pthread_mutex_trylock()` needed? How fast is it compared with global order? How do retries change with more threads?

**Ans:**
```c
top:
    if (pthread_mutex_trylock(&v_dst->lock) != 0) goto top;  // first trylock
    if (pthread_mutex_trylock(&v_src->lock) != 0) {
        retry++; Pthread_mutex_unlock(&v_dst->lock); goto top;  // back off
    }
```
- The **first** trylock isn't needed for correctness: a blocking `lock()` would work, because the thread holds **nothing** at that point and so can't be part of a cycle. Only the **second** acquire must be a trylock, so the thread can give back what it holds.
- Performance (`-d -l 100000`):

| Threads | Retries | Time | Global order |
|---|---|---|---|
| 2 | 0 | 0.02 s | 0.02 s |
| 4 | 3,431,367 | 0.76 s | 0.03 s |
| 8 | **16,477,588** | **4.91 s** | 0.06 s |
| 8, `-p` | 0 | 0.03 s | 0.03 s |
Under contention, threads keep grabbing one lock, failing on the other and backing off → **livelock**-like spinning. Retries explode with the thread count.

## Problem 8
**Q:** `vector-avoid-hold-and-wait.c`: what is the main problem with this approach? How does it perform, with and without `-p`?

**Ans:**
```c
Pthread_mutex_lock(&global);          // one global lock around ALL acquisition
Pthread_mutex_lock(&v_dst->lock);
Pthread_mutex_lock(&v_src->lock);
Pthread_mutex_unlock(&global);
```
- **Problem**: the global lock **serialises lock acquisition for everyone**, even threads working on completely unrelated vectors. You lose concurrency, and you must know every lock you need up front.

| `-d -l 100000` | `-n 2` | `-n 4` | `-n 8` |
|---|---|---|---|
| shared vectors | 0.10 | 0.04 | 0.08 |
| `-p` | 0.05 | 0.07 | **0.15** |
- With `-p` it's the **worst** of all the lock-based versions (0.15 vs 0.03 for global order at 8 threads). The threads don't share any data, yet they all queue on `global`.

## Problem 9
**Q:** `vector-nolock.c`: does it give exactly the same semantics as the other versions? Why or why not?

**Ans:**
```c
for (i = 0; i < VECTOR_SIZE; i++)
    fetch_and_add(&v_dst->values[i], v_src->values[i]);
```
**No.** Each **element** update is atomic, but the **whole vector add** isn't:
- Another thread can see `v_dst` **half-updated** (some elements added, others not).
- `v_src` can change while it is being read, since nothing locks the source. Two concurrent adds involving the same vectors interleave element by element.

The final sums are still right when the only operation is addition (it commutes). But code that needs a **consistent snapshot** of a vector (e.g., `add(a, b)` racing with `add(b, a)`) gets different results than with the locked versions.

## Problem 10
**Q:** Compare `vector-nolock.c` performance with the others, with and without `-p`.

**Ans:** (`-d -l 100000`)

| Version | n=2 | n=4 | n=8 | n=8 `-p` |
|---|---|---|---|---|
| global-order | 0.02 | 0.03 | 0.06 | 0.03 |
| try-wait | 0.02 | 0.76 | 4.91 | 0.03 |
| avoid-hold-and-wait | 0.10 | 0.04 | 0.08 | 0.15 |
| **nolock** | **0.64** | **1.09** | **2.34** | 0.20 |
- **nolock is the slowest when vectors are shared**. It does one **atomic RMW per element** (VECTOR_SIZE atomics per add instead of 2 lock operations), and the cache lines bounce between the CPUs on every element.
- With `-p` it's much better (no line bouncing), but still slower than global order, because an atomic instruction costs more than a plain add.
- 💡 Lock-free isn't automatically faster. **Coarse locks + a cheap inner loop** often win, and **lock ordering** gives deadlock freedom with the best performance here.
