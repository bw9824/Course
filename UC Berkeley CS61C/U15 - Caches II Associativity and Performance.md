# U15 - Caches II: Associativity and Performance

## Big Picture
- Direct-mapped caches suffer **conflict misses**. Fix: let a block live in **one of N places**.
- Measure cache quality with **AMAT**; add more levels (L2, L3) to cut the miss penalty.
- Write code that respects the cache (loop order, blocking).

---

## 1. Associativity Spectrum
| Type | Block can go | Index bits | Hardware |
|---|---|---|---|
| Direct-mapped (1-way) | exactly 1 line | log2(#lines) | 1 tag comparator |
| **N-way set-associative** | any of N lines in its **set** | log2(#lines / N) | N comparators + mux |
| Fully associative | anywhere | **0** | one comparator per line (CAM) |
- Higher associativity → fewer conflict misses, but more comparators, more power, slower hit time.
- For fixed cache size: doubling associativity → halves #sets → **−1 index bit, +1 tag bit**.

### Same Trace as U14, 2-way Set-Associative
8-bit address, 4 lines → 2 sets × 2 ways, 4 B blocks → Offset = 2, Index = 1, Tag = 5. LRU.

| Addr | Set | Tag | Result | Set contents after |
|---|---|---|---|---|
| 0x00 | 0 | 0 | Miss | set0: {0, –} |
| 0x04 | 1 | 0 | Miss | set1: {0, –} |
| 0x10 | 0 | 2 | Miss | set0: {0, 2} |
| 0x00 | 0 | 0 | **Hit** | set0: {0, 2} |
| 0x14 | 1 | 2 | Miss | set1: {0, 2} |
| 0x04 | 1 | 0 | **Hit** | set1: {0, 2} |
- **2 / 6 hits** vs 0 / 6 in direct-mapped → conflict misses gone.

## 2. Replacement Policies
| Policy | Idea | Cost |
|---|---|---|
| **LRU** | evict least recently used | Exact LRU expensive beyond ~4-way (needs ordering bits) |
| Pseudo-LRU | tree bits approximate LRU | Common in real CPUs |
| FIFO | evict oldest inserted | Simple |
| Random | evict random | Cheap, avoids pathological patterns |
- Same discussion for pages: [[CH22 - Swapping Policies]].

## 3. The 3 Cs of Misses
| Miss type | Cause | Reduce by |
|---|---|---|
| **Compulsory** (cold) | First access to a block | Bigger blocks, prefetching |
| **Capacity** | Working set > cache size | Bigger cache |
| **Conflict** (collision) | Too many blocks map to the same set | Higher associativity |
- Classification trick: conflict misses = misses that would **not** happen in a fully associative cache of the same size.
- 4th C (multicore): **Coherence** misses → [[U19 - Cache Coherence]].

### Block Size Trade-off
- Bigger blocks: better spatial locality, fewer compulsory misses.
- Too big: fewer blocks → more conflict/capacity misses, and higher **miss penalty** (more bytes to transfer).

## 4. AMAT (Average Memory Access Time)
**AMAT = Hit time + Miss rate × Miss penalty**

### Multi-level
**AMAT = HT_L1 + MR_L1 × (HT_L2 + MR_L2 × MP_L2)**
- MR_L2 here is the **local** miss rate (misses in L2 / accesses to L2).
- **Global** miss rate of L2 = MR_L1 × MR_L2.

**Example**: L1 hit 1 cycle, L1 miss 5%; L2 hit 10 cycles, L2 local miss 20%; DRAM 100 cycles
- AMAT = 1 + 0.05 × (10 + 0.2 × 100) = 1 + 0.05 × 30 = **2.5 cycles**
- Without L2: 1 + 0.05 × 100 = 6 cycles → L2 gives **2.4×**.

### CPI with memory stalls
- CPI = CPI_base + (memory accesses / instr) × miss rate × miss penalty
- e.g., CPI_base 1, 1.3 accesses/instr (1 fetch + 0.3 data), 2% miss, 100 cycles → CPI = 1 + 1.3 × 0.02 × 100 = **3.6**

## 5. Cache-Friendly Code
### Loop order (C arrays are row-major)
```c
// Good: inner loop walks contiguous memory (stride 1)
for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++)
        sum += A[i][j];

// Bad: inner loop jumps N*4 bytes each time → new block almost every access
for (int j = 0; j < N; j++)
    for (int i = 0; i < N; i++)
        sum += A[i][j];
```

### Matrix multiply: loop order matters
| Inner loop order | A access | B access | C access |
|---|---|---|---|
| i-j-**k** | row (good) | column (bad) | fixed |
| i-k-**j** | fixed | row (good) | row (good) ✅ |
| j-k-**i** | column (bad) | fixed | column (bad) ❌ |

### Cache Blocking (Tiling)
- Work on B×B sub-matrices that **fit in cache**, reuse them fully before moving on.
```c
for (int ii = 0; ii < N; ii += B)
  for (int jj = 0; jj < N; jj += B)
    for (int kk = 0; kk < N; kk += B)
      for (int i = ii; i < ii + B; i++)
        for (int k = kk; k < kk + B; k++)
          for (int j = jj; j < jj + B; j++)
            C[i][j] += A[i][k] * B_[k][j];
```
> 💡 GPU link (EEP 524): **shared-memory tiling** in CUDA matmul is the same idea, with a programmer-managed cache.
