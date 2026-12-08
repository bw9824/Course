# Thread-Level Parallelism, OpenMP, Data Races, Locks and Atomics
Lec 32 (Parallelism III – TLP) · Lec 33 (Parallelism IV – Concurrency) · Lab 7 (Parallelism) · HW 9 · Project 4 (61kaChow, optional)
Practice: [Disc 11](HW/Week%2012_Disc%2011.md) · [Disc 12](HW/Week%2013_Disc%2012.md) · [Lab 7](Lab/Week%2014_Lab%207.md)

## 1. Multicore (MIMD) Model
- Each **core** has its own datapath, PC, registers and L1 (often L2) caches; cores **share DRAM** (and often L3).
- **Shared-memory multiprocessor (SMP)**: one physical address space; cores coordinate through **shared variables** + **synchronization** (locks).
- OS view: [OSTEP CH26](../OSTEP/CH26%20-%20Concurrency%20and%20Threads.md), [6.S081 LEC10](../MIT%206.S081/LEC10%20-%20Multiprocessors%20and%20Locking.md).

## 2. Threads
- **Thread** = its own PC + registers + **stack**; threads of one process **share** code, globals and heap.
- OS **multiplexes** software threads onto hardware threads (context switch saves/restores PC + registers).
- **Hardware multithreading / SMT (hyper-threading)**: one core keeps several thread contexts and switches between them (e.g., on a cache miss) to keep the pipeline busy.
- # hardware threads = cores × threads per core.

## 3. OpenMP
- Compiler directives for shared-memory parallelism: `#include <omp.h>`, compile with **`gcc -fopenmp`**.
- **Fork-join** model:

![CS61C_W12_fork_join|800](HW/Picture/CS61C_W12_fork_join.png)

```c
#pragma omp parallel                  // fork a team of threads
{
    int id = omp_get_thread_num();    // private: declared inside the region
    int n  = omp_get_num_threads();
    if (id == 0) printf("%d threads\n", n);
    printf("hello from %d\n", id);
}                                     // join (implicit barrier)
```
| API | Meaning |
|---|---|
| `omp_set_num_threads(x)` / env `OMP_NUM_THREADS` | how many threads |
| `omp_get_num_threads()` | threads in the current team |
| `omp_get_thread_num()` | my ID (0 = main) |
| `omp_get_wtime()` | wall-clock time for benchmarking |

### Shared vs Private
| Default | Variables |
|---|---|
| **Shared** | declared **outside** the region, heap, `static` |
| **Private** | declared **inside** the region (each thread's own stack), loop index of `omp for` |
- Override with clauses: `private(x)`, `shared(y)`, `firstprivate(z)`.

### Work-sharing loops
```c
#pragma omp parallel for              // = parallel region + "omp for"
for (int i = 0; i < n; i++)
    c[i] = a[i] + b[i];               // 100 iterations, 4 threads -> 4 chunks of 25
```
- `schedule(static)` = equal contiguous chunks; `schedule(dynamic, k)` = threads grab k iterations at a time (better for uneven work).
- Iterations must be **independent**; the loop must have a countable form (no `break`).

### Manual split (what `omp for` does for you)
```c
#pragma omp parallel
{
    int id = omp_get_thread_num(), nt = omp_get_num_threads();
    for (int i = id; i < n; i += nt)  // interleaved; or contiguous chunks
        c[i] = a[i] + b[i];
}
```

## 4. Data Races
![CS61C_W12_data_race|800](HW/Picture/CS61C_W12_data_race.png)
- **Data race** = two threads access the same location, at least one writes, with no synchronization → result depends on timing.
```c
int sum = 0;
#pragma omp parallel for
for (int i = 0; i < n; i++)
    sum += a[i];        // ❌ load-add-store from several threads interleave -> lost updates
```
| Fix | Correct? | Speed |
|---|---|---|
| `#pragma omp critical` around the update | ✔ | ❌ serialized, slow |
| `#pragma omp atomic` on the update | ✔ | better, still contended |
| **`reduction(+:sum)`** | ✔ | ✅ each thread has a private sum, combined at the end |
| Array of per-thread partial sums | ✔ | ⚠️ watch **false sharing** ([Week 13](Week%2013.md)) |
```c
#pragma omp parallel for reduction(+:sum)
for (int i = 0; i < n; i++) sum += a[i];
```

## 5. Locks
- **Lock**: `acquire` before touching shared state, `release` after → only one thread inside the **critical section**.
- CS61C implementation = **spinlock**: keep retrying until you get it.
- Naive version fails:
```asm
Try: lw   t0 0(a0)      # test: lock == 0 ?
     bnez t0 Try
     li   t0 1          # <- another thread can sneak in here!
     sw   t0 0(a0)      # set: lock = 1
```
- Test and set must happen **atomically** → needs special hardware instructions.
- Atomics are needed **even on one core**: an interrupt can context-switch between the `lw` and the `sw`.

## 6. Atomic Instructions (RISC-V "A" extension)
### Atomic memory operations (AMO)
- `amo<op>.w rd rs2 (rs1)`: **atomically** rd = Mem[rs1]; Mem[rs1] = Mem[rs1] op rs2.
- ops: `swap`, `add`, `and`, `or`, `xor`, `min`, `max`, `minu`, `maxu`.
```asm
        li   t0 1
Acquire:
        amoswap.w.aq t1 t0 (a0)   # t1 = old lock, lock = 1
        bnez t1 Acquire           # was already 1 -> someone else has it, spin
        # ---- critical section ----
Release:
        amoswap.w.rl x0 x0 (a0)   # lock = 0
```
- `.aq` / `.rl` = acquire / release memory ordering (stop memory ops from moving across the lock).

### Load-reserved / store-conditional (LR/SC)
- `lr.w rd (rs1)`: load and set a **reservation** on that address.
- `sc.w rd rs2 (rs1)`: store **only if** the reservation is still valid; rd = **0 on success**, nonzero on failure.
```asm
Acquire:
        lr.w  t0 (a0)
        bnez  t0 Acquire          # lock held -> retry
        li    t1 1
        sc.w  t0 t1 (a0)          # try to grab it
        bnez  t0 Acquire          # someone else wrote in between -> retry
        # ---- critical section ----
        sw    x0 0(a0)            # release: plain store of 0
```

## 7. Deadlock
- Locks can create **deadlock**: each thread holds one lock and waits for another forever (dining philosophers).
- Avoid: acquire locks in a **fixed global order**, hold as few as possible, never wait while holding.

## 8. Performance Pitfalls
| Pitfall | Fix |
|---|---|
| Too little work per thread (fork/join overhead dominates) | parallelize the outer loop, bigger chunks |
| Load imbalance | `schedule(dynamic)` |
| Memory-bandwidth-bound loop | doesn't scale with cores; improve locality first |
| Critical section in the hot loop | reduction / private copies |
| False sharing | pad or use locals ([Week 13](Week%2013.md)) |

> 💡 Project 4 / DGEMM pattern: **SIMD inside each thread** ([Week 11](Week%2011.md)) + **OpenMP across cores** + **cache blocking** → the speedups multiply.
