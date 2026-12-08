# MIMD: Cache Coherence and False Sharing, Virtual Memory I
Lec 34 (Parallelism V – MIMD) · Lec 35 (Guest: Parallelism VI) · Lec 36 (Virtual Memory I) · HW 10
Practice: [Disc 12](HW/Week%2013_Disc%2012.md) · [Disc 13](HW/Week%2014_Disc%2013.md)

## 1. Shared Memory + Private Caches = Problem
- Each core has its own L1 → the same address can live in several caches at once.
- Example: `0x5000` holds 20. CPU 1 reads it, CPU 2 reads it, then CPU 1 writes 40 (write-back, only in its own cache). CPU 2 still reads **20** → the system is **not cache coherent**.

| Time | CPU 1 cache | CPU 2 cache | DRAM |
|---|---|---|---|
| CPU 1 reads | 20 | — | 20 |
| CPU 2 reads | 20 | 20 | 20 |
| CPU 1 writes 40 | **40** | 20 ❌ stale | 20 |

## 2. Snooping, Write-Invalidate
![CS61C_W13_coherence|900](HW/Picture/CS61C_W13_coherence.png)
- Every cache controller **snoops** (watches) the shared bus:

| I have a copy? | Bus request | Action |
|---|---|---|
| yes | read | nothing (many read-only copies are fine) |
| yes | **write** | **invalidate my copy** |
| no | anything | nothing |
- A writer first broadcasts an invalidate → it ends up with the **only (exclusive) copy**; others miss on their next read and get the new value.
- Many cores → **directory-based** coherence instead of a bus (out of scope).

## 3. MOESI States (out of scope in Fa26, good to know)
| State | Up to date? | Memory up to date? | Other copies? | Note |
|---|---|---|---|---|
| **M**odified | ✔ | ✘ (dirty) | none | only copy, must write back on eviction |
| **O**wned | ✔ | ✘ | others may be Shared | I answer snoops with the data → dirty sharing without updating memory |
| **E**xclusive | ✔ | ✔ | none | can write without a bus message; no write-back on eviction |
| **S**hared | ✔ | ✔ (or Owner has it) | maybe | read-only copy |
| **I**nvalid | ✘ | — | — | not usable |
- MSI is the simplest; MESI adds E (private data never causes bus traffic); MOESI adds O (skip writing memory when sharing dirty data).

## 4. Coherence Misses (the 4th C)
- Miss caused because **another processor wrote shared data** and invalidated my copy.
- Adds to compulsory / capacity / conflict ([Week 11](Week%2011.md)).

## 5. False Sharing
![CS61C_W13_false_sharing|800](HW/Picture/CS61C_W13_false_sharing.png)
- Coherence works on **blocks**, not variables. Threads writing **different** variables that sit in the **same block** keep invalidating each other's copy → "ping-pong", huge slowdown, correct result.
```c
int partial[NUM_THREADS];               // 4 ints in one 64 B block ❌
#pragma omp parallel
{
    int id = omp_get_thread_num();
    for (int i = id; i < n; i += NUM_THREADS)
        partial[id] += a[i];            // every write invalidates the other cores
}
```
**Fixes**
```c
typedef struct { int val; char pad[60]; } padded_int;   // one 64 B block per thread
padded_int partial[NUM_THREADS];
// or: accumulate into a local variable, write partial[id] once at the end
// or simply: reduction(+:sum)
```

## 6. Coherence vs Consistency
| | Coherence | Consistency (memory model) |
|---|---|---|
| About | **one** address | ordering of accesses to **different** addresses |
| Guarantees | everyone eventually sees the same value; writes to one address are serialized | which orders of loads/stores other cores may observe |
| Tools | snooping / MOESI | fences (`fence`), `.aq` / `.rl` |
- RISC-V uses a weak model (RVWMO) → locks need acquire/release ordering ([Week 12](Week%2012.md)).

> 💡 DV angle: verifying a coherence protocol (state-transition coverage, racing requests) is a classic hard DV job at CPU / SoC companies.

## 7. Lec 35 (Guest Lecture)
- Parallelism VI guest lecture (slides only, not tested). Takeaway: real systems combine every level — SIMD, multithreading, multicore, GPUs, and many machines.

## 8. Virtual Memory: Why
- Without VM, programs use **physical addresses** directly → problems:

| Problem | VM solution |
|---|---|
| Programs can read/write each other's (and the OS's) memory | **Protection / isolation**: separate address space per process |
| Each program must be linked for a specific location | every process sees the **same layout** starting at 0 |
| Total demand can exceed DRAM | **demand paging**: keep only the used pages in DRAM, the rest on disk/SSD |
| Memory gets fragmented | pages can go **anywhere** in DRAM |
- The **memory manager** (OS + hardware) maps **virtual addresses** (what the program uses) to **physical addresses** (where the bytes really are).
- DRAM acts as a "cache" for disk: **page = block**, but placement is **fully associative** and write policy is always **write-back** (disk is ~10⁵× slower).

## 9. Paging
![CS61C_W13_vm_mapping|900](HW/Picture/CS61C_W13_vm_mapping.png)
- Memory is split into fixed-size **pages** (typ. **4 KiB**). Virtual page → physical page (frame).
```
Virtual address:   | VPN (virtual page number) | page offset |
                              │ page table           │ (copied unchanged)
Physical address:  | PPN (physical page number) | page offset |
```
- Page offset bits = log₂(page size): 4 KiB → **12 bits**; 32-bit VA → **VPN = 20 bits**.
- **Page table** (one per process) = lookup table indexed by VPN, gives the PPN. It's not a cache: it holds **translations**, not data.
- Two processes can **share** a physical page (shared libraries, read-only code) by mapping their VPNs to the same PPN.

## 10. Page Table Entry
| Field | Meaning |
|---|---|
| **Valid** | page is in DRAM; if 0 → **page fault** → OS loads it from disk |
| **Dirty** | page was written → write it back to disk when evicted |
| **Write protection** (R/W/X) | write to a read-only page → exception |
| PPN | where the page lives |
- Page tables live in a **supervisor-only** region → user programs can't change their own mapping.
- OS view of the same topic: [OSTEP CH18](../OSTEP/CH18%20-%20Introduction%20to%20Paging.md), xv6 code: [6.S081 LEC04](../MIT%206.S081/LEC04%20-%20Page%20Tables.md).
