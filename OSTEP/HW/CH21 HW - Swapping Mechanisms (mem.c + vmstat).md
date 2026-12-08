# CH21 HW – Beyond Physical Memory: Mechanisms (`mem.c` + `vmstat`)

> **Context.** Homework for CH21 (Swapping: Mechanisms). This is a **measurement** homework. `mem.c` allocates N MB, then loops forever touching every `int` and printing the time and bandwidth of each pass. `vmstat 1` shows memory (`swpd`, `free`), swap traffic (`si`, `so`), block I/O (`bi`, `bo`) and CPU time (`us`, `sy`, `id`, `wa`).
>
> **Test machine**: 2 vCPUs, **8 GB RAM (MemTotal 8,216,312 kB)**, **no swap** (SwapTotal 0, `overcommit_memory = 0`). Everything below was measured there (`gcc -O2 mem.c`). Questions that need a swap device are answered with the expected behaviour and marked as such.

## Problem 1
**Q:** Run `vmstat 1`, then `./mem 1`. How do the CPU stats change? Does the user time make sense? What about several instances of `mem`?

**Ans:** `mem` is a pure user-space busy loop, so **`us` jumps from ~0 to 50%**: one of the 2 CPUs is fully busy. Two instances → **`us` = 100%**, `id` = 0.
```
 r  b  swpd    free   ...  us sy  id
 0  0     0 7929420         0  1  99     ← idle
 1  0     0 7929420        50  0  50     ← ./mem 1 running
 ...two instances:         100  0   0
```

## Problem 2
**Q:** Run `./mem 1024` and watch `swpd` and `free`. What happens when you kill it? Does `free` go up by the expected amount?

**Ans:** `free` drops by **~1 GB** once the first pass touches every page, and goes back up when the process exits. `swpd` stays 0 because nothing is swapped out.
```
free before : 7,929,048 KB
while running: 6,873,320 KB   → −1,055,728 KB ≈ 1031 MB (1024 MB array + a little more)
after kill  : 7,924,396 KB   → memory returned to the OS
```
- The memory is used by the first pass, not by the `malloc()` call: Linux allocates lazily and the first write to each page causes a page fault that maps a zeroed frame (**demand zeroing**).

## Problem 3
**Q:** Run `mem` with sizes above and below total memory. Do `si`/`so` go non-zero? How do later passes differ from the first? How much is swapped in total?

**Ans (this machine):** `si`/`so` **stay 0**. There is no swap, so a working set larger than RAM cannot be paged out; the allocation is refused or the process is OOM-killed (Problem 6).

**Expected on a machine with swap:** once the size is greater than free RAM, **`so` goes non-zero during the first pass** as the kernel evicts pages to make room. Every later pass sweeps the whole array **sequentially**, which is the worst case for LRU-like replacement (CH22): each page is evicted just before it's needed again. So both `si` and `so` stay high on **every** pass, and each pass moves about `size − free RAM` of data in each direction.

## Problem 4
**Q:** Repeat while watching CPU utilization and block I/O (`bi`, `bo`). How do they change?

**Ans (this machine):** `bi`/`bo` stay ≈ 0 and the CPU is all `us`: the workload is entirely in memory.
**Expected with swapping:** `bi`/`bo` jump to the swap device's bandwidth, `us` drops sharply, and `wa` (waiting for I/O) dominates. The CPU sits idle waiting on the disk. This is **thrashing**.

## Problem 5
**Q:** Compare pass times and bandwidth for a size that fits in memory and one that doesn't. Graph bandwidth vs size, and compare the first pass with later passes.

**Ans (measured, sizes that fit):**

| Size | Pass 0 | Later passes | Later bandwidth |
|---|---|---|---|
| 1 MB | 0.52 ms | 0.02 ms | ~50–59 GB/s (fits in CPU cache) |
| 1 GB | 579 ms | 73 ms | ~14 GB/s (DRAM) |
| 2 GB | 1250 ms | 150 ms | ~14 GB/s |
| 4 GB | 2240 ms | 365 ms | ~11 GB/s |
| 6 GB | 3300 ms | 443 ms | ~13.5 GB/s |
- **First pass is ~7–8× slower** (~1.8 GB/s) at every size. It pays a **page fault + zero-fill** for every 4 KB page. Later passes only touch already-mapped memory.
- Bandwidth vs size: a step from cache speed (MB sizes) down to DRAM speed (GB sizes), then flat while the array fits in RAM.
- **Expected beyond RAM (needs swap):** bandwidth collapses to roughly the swap device's speed, about **100× slower** for an HDD and ~10× slower for an SSD. Every pass stays slow, not just the first.

## Problem 6
**Q:** Check swap with `swapon -s`. Run `mem` with bigger and bigger sizes. When does allocation fail?

**Ans:** `swapon -s` lists **nothing** (no swap configured).

| `./mem N` | Result |
|---|---|
| ≤ 6000 MB | runs fine |
| 7500 / 8000 MB | `malloc()` **succeeds** (overcommit), but touching all of it would invoke the OOM killer |
| 9000 MB and above | `memory allocation failed` |
- With the default heuristic overcommit (`overcommit_memory = 0`), Linux refuses a `malloc` only when it is obviously larger than RAM + swap. A request near the limit is granted optimistically, and the failure moves to **page-fault time** (OOM kill).

## Problem 7
**Q:** (Advanced) Switch swap devices (HDD, SSD, RAID) with `swapon`/`swapoff`. How much does swap performance improve? How close can you get to in-memory speed?

**Ans (not runnable here: no swap devices; expected):**

| Swap device | Approx. sequential bandwidth | vs DRAM (~14 GB/s) |
|---|---|---|
| HDD | 100–200 MB/s | ~100× slower |
| SATA SSD | ~500 MB/s | ~30× slower |
| NVMe SSD | 2–7 GB/s | 2–7× slower |
| RAID-0 of NVMe | scales with the number of disks | approaches DRAM, but still pays fault-handling cost per page |
- Even the fastest device can't match DRAM, because every page fault costs a trap, kernel work and a TLB/page-table update on top of the I/O. The real fix is still **not to over-commit memory** (CH21: admission control, buy more RAM).
