# U19 - Cache Coherence

## Big Picture
- Each core has its **own** L1 (and often L2) cache → the same address may live in several caches.
- If core 0 writes `x`, core 1 must not keep reading an old `x` → **cache coherence protocol**.
- Snooping protocols (MSI / MESI / **MOESI**) keep caches consistent; cost shows up as **coherence misses** and **false sharing**.

---

## 1. The Problem
| Time | Core 0 | Core 1 | Memory x |
|---|---|---|---|
| 1 | read x → 0 (cached) | | 0 |
| 2 | | read x → 0 (cached) | 0 |
| 3 | write x = 1 (write-back, only in its cache) | | 0 |
| 4 | | read x → **0** ❌ stale | 0 |

## 2. Snooping
- All caches watch (**snoop**) a shared bus / interconnect.
- **Write-invalidate**: before writing, a core broadcasts "invalidate"; other copies are marked Invalid → next read misses and gets the new value.
- Alternative for many cores: **directory-based** coherence (a directory tracks who has each block).

## 3. MOESI States
| State | Valid? | Dirty (≠ memory)? | Others may have copy? | Meaning |
|---|---|---|---|---|
| **M**odified | ✔ | ✔ | ✘ | only copy, modified |
| **O**wned | ✔ | ✔ | ✔ (Shared) | I supply data to others; memory stale |
| **E**xclusive | ✔ | ✘ | ✘ | only copy, clean → can write without bus traffic |
| **S**hared | ✔ | ✘ (or owner has it) | ✔ | read-only copy |
| **I**nvalid | ✘ | — | — | not usable |

### Key transitions
| Event | Transition |
|---|---|
| Read miss, nobody else has it | I → **E** |
| Read miss, others have it | I → **S** (owner M → O) |
| Write hit in E | E → **M** (silent, no bus) |
| Write hit in S / O | broadcast invalidate → **M**; others → I |
| Another core reads my M line | M → **O**, I supply the data |
| Another core writes | any → **I** |
- MSI = simplest (no E, no O). MESI adds E (avoids invalidation for private data). MOESI adds O (avoids writing back to memory on sharing).

## 4. Coherence Misses (the 4th C)
- Miss caused because another core **invalidated** my line.
- Extends the 3 Cs from [[U15 - Caches II Associativity and Performance]].

## 5. False Sharing
- Coherence works on **blocks**, not variables. Two threads writing **different** variables in the **same block** keep invalidating each other.
```c
int partial[NUM_THREADS];          // all in one or two 64-B lines ❌
#pragma omp parallel
{
    int id = omp_get_thread_num();
    for (...) partial[id] += ...;  // each write invalidates other cores' copy
}
```
**Fix**: pad each element to its own cache line, or accumulate in a local variable.
```c
typedef struct { int val; char pad[60]; } padded_int;   // 64 B per slot
padded_int partial[NUM_THREADS];
```
- Or better: `reduction(+:sum)` ([[U18 - Thread-Level Parallelism OpenMP]]).

## 6. Coherence vs Consistency
| | Coherence | Consistency (memory model) |
|---|---|---|
| About | a **single** address | **ordering** across different addresses |
| Guarantees | all cores eventually see the same value, writes serialized | what orders of loads/stores other cores may observe |
| Tools | MOESI protocol | fences (`fence` in RISC-V), `.aq/.rl` |
- RISC-V uses **RVWMO** (weak memory ordering) → need fences/acquire-release for correct locking.

> 💡 DV angle: coherence protocol verification (state transition coverage, race scenarios) is a classic, hard DV task at CPU companies.
