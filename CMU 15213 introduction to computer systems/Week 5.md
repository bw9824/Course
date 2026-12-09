# The Memory Hierarchy; Cache Memories; Bootcamp 4 (C Programming)

> Context: Week 1 showed the memory hierarchy as a picture. This week explains **why** it works (locality) and **how** a cache decides hit or miss (S, E, B; tag / set / offset). Then we write cache-friendly code: loop order and **blocking**. All of this is exactly **Cache Lab (L4, out Sep 24)**: Part A simulates a cache, Part B writes a cache-friendly matrix transpose. Recitations: Caches and C Review, Caches and Blocking.

## 1. Storage Technologies
| Technology | Cell | Access | Notes |
|---|---|---|---|
| **SRAM** | 6 transistors / bit | ~1–4 ns | stable while powered; caches |
| **DRAM** | 1 transistor + 1 capacitor / bit | ~60 ns | must be refreshed; main memory; organized in supercells (rows × cols, RAS then CAS) |
| **Flash / SSD** | floating-gate | ~10–100 µs read | read/write by **page** (4–8 KB), erase by **block** (~128 pages); wears out after ~100k writes; random write is slow |
| **Rotating disk** | magnetic | ~10 ms | cheap per byte; time dominated by seek + rotation |

![CSAPP_W5_disk|750](HW/Picture/CSAPP_W5_disk.png)

**Example** (7200 RPM, avg seek 9 ms, 400 sectors/track): `T_rot = ½ × 60/7200 × 1000 ≈ 4 ms`, `T_transfer = 60/7200 × 1/400 × 1000 ≈ 0.02 ms` → `T_access ≈ 13 ms`.

> 💡 HackMD Exercise 6.4: read a 1 MB file of 512-byte blocks (2,000 blocks). If the blocks are contiguous on one cylinder: pay seek + rotation **once**, then stream the tracks → about **20 ms**. If the blocks are scattered randomly: pay ~8 ms per block → about **16,000 ms**. Same data, 800× slower — physical layout matters.

- **The CPU–memory gap**: CPU cycle time improved far faster than DRAM and disk latency → programs are limited by data access, not arithmetic. Since ~2003 clock rates flattened; performance comes from more cores, which share the memory system.

## 2. Locality
Programs tend to use data and instructions with addresses **near or equal** to those they used recently.

| Kind | Meaning | Example in `sum += a[i]` loop |
|---|---|---|
| **Temporal** | recently used items are used again soon | `sum`, the loop instructions |
| **Spatial** | items with nearby addresses are used close together in time | `a[i]`, `a[i+1]` (stride-1); instructions in sequence |

> ⚠️ Stride-k reference patterns: the larger k, the worse the spatial locality. Stride-1 (sequential) is best.

## 3. The Memory Hierarchy as Caches
- A **cache** is a smaller, faster device that holds a subset of the blocks of the larger, slower device below it. Level k caches level k+1.
- Works because of locality: most accesses hit the fast level; the system costs about as much as the cheap bottom and is about as fast as the top.

![CSAPP_W5_cache_concept|750](HW/Picture/CSAPP_W5_cache_concept.png)
![CSAPP_W5_three_misses|700](HW/Picture/CSAPP_W5_three_misses.png)

| Cache | What is cached | Where | Managed by |
|---|---|---|---|
| Registers | 4–8 byte words | CPU core | compiler |
| TLB | address translations | on-chip | MMU hardware |
| L1 / L2 / L3 | 64-byte blocks | on-chip | hardware |
| Virtual memory | 4 KB pages | main memory | hardware + OS |
| Buffer cache | parts of files | main memory | OS |
| Browser cache | web pages | local disk | browser |

## 4. Cache Organization
![CSAPP_W5_cache_org|850](HW/Picture/CSAPP_W5_cache_org.png)

| Parameter | Meaning |
|---|---|
| `S = 2^s` | number of sets |
| `E` | lines per set (associativity) |
| `B = 2^b` | bytes per block |
| `m` | address bits; `t = m − s − b` tag bits |
| `C = S·E·B` | capacity (data bytes only; valid + tag bits are overhead) |

### 4.1 Direct-mapped simulation (worked example)
M = 16 bytes (4-bit addresses), B = 2, S = 4, E = 1 → **t = 1, s = 2, b = 1**. Read trace (one byte each):

| Addr | Binary t \| s \| b | Set | Result | Set content after |
|---|---|---|---|---|
| 0 | 0 \| 00 \| 0 | 0 | **miss** (cold) | set 0: tag 0, M[0–1] |
| 1 | 0 \| 00 \| 1 | 0 | **hit** | — |
| 7 | 0 \| 11 \| 1 | 3 | **miss** (cold) | set 3: tag 0, M[6–7] |
| 8 | 1 \| 00 \| 0 | 0 | **miss** (cold) | set 0: tag 1, M[8–9] |
| 0 | 0 \| 00 \| 0 | 0 | **miss** (**conflict**) | set 0: tag 0, M[0–1] |
- With **2-way** set associative (S = 2, E = 2, s = 1, t = 2), 0 and 8 can both stay in set 0 → the last access becomes a **hit**.

### 4.2 Writes
| Situation | Policy A | Policy B |
|---|---|---|
| Write **hit** | write-through (write memory now) | **write-back** (write when evicted; needs a **dirty** bit) |
| Write **miss** | **write-allocate** (load block, then write) | no-write-allocate (write straight to memory) |
- Typical: write-back + write-allocate (modern Intel caches).

### 4.3 Intel Core i7 example
| Level | Size | Assoc. | Latency |
|---|---|---|---|
| L1 i-cache / d-cache | 32 KB each, per core | 8-way | 4 cycles |
| L2 unified | 256 KB per core | 8-way | 10 cycles |
| L3 unified | 8 MB shared | 16-way | 40–75 cycles |
- Block size 64 bytes everywhere.

### 4.4 Performance metrics
- **Miss rate** = misses / accesses (L1: 3–10%). **Hit time** (L1: ~4 cycles). **Miss penalty** (main memory: 50–200 cycles).
- Average access time = hit time + miss rate × miss penalty. 97% vs 99% hit rate with 1-cycle hit and 100-cycle penalty: `1 + 0.03×100 = 4` vs `1 + 0.01×100 = 2` → **99% is twice as fast**.

## 5. Writing Cache-Friendly Code
1. Make the common case fast: focus on inner loops.
2. Repeated references to variables are good (temporal) — keep them in registers.
3. Stride-1 reference patterns are good (spatial).

![CSAPP_W5_row_col|800](HW/Picture/CSAPP_W5_row_col.png)

### 5.1 The memory mountain
- Measure read throughput (MB/s) of a loop over `size` bytes with stride `stride` (`mountain.c` from the CS:APP student site, 4×4 unrolled with 4 accumulators).
- **Ridges of temporal locality** along the size axis: plateaus at L1, L2, L3, main memory sizes.
- **Slopes of spatial locality** along the stride axis: throughput drops as stride grows until each access touches a new block.
- Hardware **prefetching** keeps stride-1 throughput high even in main memory.

### 5.2 Matrix multiplication: loop order (n×n doubles, 32-byte blocks, n large)
| Loop order | Inner loop accesses | A | B | C | Misses / iteration |
|---|---|---|---|---|---|
| `ijk` / `jik` | row of A, column of B | 0.25 | 1.0 | 0.0 | **1.25** |
| `kij` / `ikj` | row of B, row of C | 0.0 | 0.25 | 0.25 | **0.5** (best) |
| `jki` / `kji` | column of A, column of C | 1.0 | 0.0 | 1.0 | **2.0** (worst) |
```c
/* kij: r = a[i][k] stays in a register; b and c are scanned row-wise */
for (k = 0; k < n; k++)
    for (i = 0; i < n; i++) {
        double r = a[i][k];
        for (j = 0; j < n; j++)
            c[i][j] += r * b[k][j];
    }
```

### 5.3 Blocking
![CSAPP_W5_blocking|850](HW/Picture/CSAPP_W5_blocking.png)
```c
for (i = 0; i < n; i += B)
  for (j = 0; j < n; j += B)
    for (k = 0; k < n; k += B)
      /* B x B mini matrix multiply */
      for (i1 = i; i1 < i + B; i1++)
        for (j1 = j; j1 < j + B; j1++)
          for (k1 = k; k1 < k + B; k1++)
            c[i1*n + j1] += a[i1*n + k1] * b[k1*n + j1];
```
- Pick the largest B with **3B² < C**. Each block of a and b is reused B times while it is in cache.
- Same idea in Cache Lab Part B (transpose with 8×8 blocks).

### 5.4 Practice: power-of-two strides (CS:APP 6.37 style)
Direct-mapped cache, C = 4096 bytes, B = 16, E = 1 → S = 256 sets. `int a[N][N]`, sum all elements:
- Row-wise sum: miss rate **25%** for any N (one miss loads 4 ints).
- Column-wise sum with N = 64: one row = 256 bytes = 16 sets, so `a[i][j]` and `a[i+16][j]` map to the **same set** → every access conflicts with the block loaded 16 rows earlier → miss rate **100%** for each column pass. With N = 60 the rows map to different sets and the blocks survive until the next column reuses them → 25%.
- Lesson: avoid power-of-two row sizes in column walks (pad the array, e.g. N = 65).

## 6. Bootcamp 4: C Programming Review
| Topic | Key point |
|---|---|
| Pointers | `int *p = &x; *p = 3;` pointer arithmetic scales by `sizeof(*p)` |
| Arrays vs pointers | `sizeof(arr)` is the array size, but an array **parameter** is a pointer (`sizeof` = 8) |
| Strings | `char *s = malloc(strlen(t) + 1); strcpy(s, t);` — always +1 for `'\0'` |
| `malloc` / `free` | check `NULL`; every `malloc` has one `free`; no use after free; `calloc` zeroes |
| Structs | `p->f` = `(*p).f`; `typedef struct node { ... } node_t;` |
| `const` | `const char *s` (data read-only) vs `char *const s` (pointer read-only) |
| Undefined behavior | signed overflow, out-of-bounds, uninitialized reads, shift ≥ width, null dereference |
| Tools | `valgrind`, `gdb`, `-fsanitize=address`, `man 3 printf` |

```c
/* Read a matrix of unknown size safely */
int **alloc_matrix(int rows, int cols) {
    int **m = malloc(rows * sizeof(int *));
    if (m == NULL) return NULL;
    for (int i = 0; i < rows; i++) {
        m[i] = calloc(cols, sizeof(int));
        if (m[i] == NULL) {                      // clean up on failure
            while (--i >= 0) free(m[i]);
            free(m);
            return NULL;
        }
    }
    return m;
}
```
