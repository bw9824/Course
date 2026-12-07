# U18 - Thread-Level Parallelism and OpenMP

## Big Picture
- **Multicore**: several independent cores share memory (MIMD, shared-memory multiprocessor).
- Software uses **threads**; OpenMP makes it easy to parallelize loops.
- Hard parts: **Amdahl's law**, **data races**, **synchronization**, coherence ([[U19 - Cache Coherence]]).
- OS view: [[CH26 - Concurrency and Threads]], [[CH28 - Locks]], [[LEC10 - Multiprocessors and Locking]].

---

## 1. Amdahl's Law
**Speedup = 1 / ((1 − F) + F / S)**
- F = fraction that can be sped up, S = speedup of that part.
| F | S = 8 cores | S = ∞ |
|---|---|---|
| 0.5 | 1.78× | 2× |
| 0.9 | 4.7× | **10×** |
| 0.99 | 7.5× | 100× |
- The **serial part dominates**. Strong scaling (fixed problem) vs **weak scaling** (problem grows with cores, Gustafson).

## 2. Threads
- A thread = PC + registers + stack; threads of a process **share** heap, globals, code.
- OS multiplexes software threads onto **hardware threads** (cores × SMT).
- **Hyper-threading / SMT**: one core holds multiple thread contexts, interleaves them to fill idle pipeline slots.

## 3. OpenMP
- Compiler directives (`#pragma omp`), **fork-join** model. Compile with `-fopenmp`.
```c
#include <omp.h>
#pragma omp parallel                 // fork: every thread runs the block
{
    int id = omp_get_thread_num();
    int n  = omp_get_num_threads();
    printf("hello from %d of %d\n", id, n);
}                                    // join (implicit barrier)
```

### Parallel for
```c
#pragma omp parallel for
for (int i = 0; i < n; i++)
    c[i] = a[i] + b[i];              // iterations split among threads
```
- Loop variable `i` is automatically **private**. Variables declared outside are **shared** by default.
- `schedule(static)` (equal chunks) vs `schedule(dynamic, chunk)` (work queue, for uneven work).

### Reduction
```c
double sum = 0;
#pragma omp parallel for reduction(+:sum)
for (int i = 0; i < n; i++) sum += a[i];
```
- Each thread gets a private `sum`, combined at the end → no race, no lock.

### Synchronization directives
| Directive | Meaning |
|---|---|
| `#pragma omp critical` | one thread at a time in the block |
| `#pragma omp atomic` | single memory update done atomically (cheaper) |
| `#pragma omp barrier` | wait for all threads |
| `private(x)`, `shared(y)` | data scope |

## 4. Data Races
```c
int sum = 0;
#pragma omp parallel for
for (int i = 0; i < n; i++) sum += a[i];   // ❌ race: load–add–store interleave
```
| Fix | Performance |
|---|---|
| `critical` around `sum += …` | ✅ correct, ❌ very slow (serialized) |
| `atomic` | better, still contended |
| `reduction(+:sum)` | ✅ best |
| Manual: per-thread partial sums in an array | ⚠️ watch **false sharing** |

## 5. Hardware Synchronization
- Locks need an **atomic read-modify-write**. RISC-V (A extension):
| Instruction | Meaning |
|---|---|
| `lr.w rd, (rs1)` | load-reserved |
| `sc.w rd, rs2, (rs1)` | store-conditional; rd = 0 if success |
| `amoswap.w rd, rs2, (rs1)` | atomically swap |
| `amoadd.w` | atomically add |

### Spin lock with `amoswap`
```asm
        li       t0, 1
acquire:
        amoswap.w.aq t1, t0, (a0)   # t1 = old lock, lock = 1
        bnez     t1, acquire        # was already held → spin
        # ---- critical section ----
release:
        amoswap.w.rl x0, x0, (a0)   # lock = 0
```
- `.aq` / `.rl` = acquire / release memory ordering.

## 6. Performance Pitfalls
- Too-small work per thread → fork/join overhead dominates.
- Load imbalance → use dynamic scheduling.
- Memory-bandwidth bound loops don't scale with cores.
- **False sharing** → [[U19 - Cache Coherence]].

> 💡 Proj 4 pattern: SIMD inside each thread (U17) + OpenMP across cores + cache blocking (U15) → multiplicative speedups.
