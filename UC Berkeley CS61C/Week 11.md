# Caches IV (Misses, Optimizations, Blocking), Amdahl's Law, SIMD
Lec 29 (Caches IV) · Lec 30 (Parallelism I – Performance, Amdahl's Law) · Lec 31 (Parallelism II – SIMD) · HW 8, HW 9 · Lab 7
Practice: [Disc 10](HW/Week%2011_Disc%2010.md) · [Disc 11](HW/Week%2012_Disc%2011.md) · [Lab 7](Lab/Week%2014_Lab%207.md) · [Lab 8](Lab/Week%2015_Lab%208.md)

## 1. The 3 Cs of Cache Misses
| Miss type | Cause | Reduce by |
|---|---|---|
| **Compulsory** (cold) | first access to a block, ever | bigger blocks, prefetching |
| **Capacity** | working set doesn't fit in the cache | bigger cache |
| **Conflict** (collision) | too many blocks map to the same set while other sets are free | higher associativity |
| (**Coherence**, the 4th C) | another core invalidated my copy | [Week 13](Week%2013.md) |

### How to classify (run the same trace three times)
![CS61C_W11_3cs|900](HW/Picture/CS61C_W11_3cs.png)
1. **Infinite fully-associative** cache → every miss is **compulsory**.
2. **Finite fully-associative** cache of the same size (LRU) → additional misses are **capacity**.
3. The **real** cache (direct-mapped / set-associative) → additional misses are **conflict**.
- Conflict miss rate = total miss rate − compulsory rate − (fully-assoc, non-compulsory) rate.
- "Conflict hits" can also happen: an access that hits in the real cache but would miss in the FA one, depending on replacement and order.

## 2. Cache Design Trade-offs
| Change | Helps | Hurts |
|---|---|---|
| Bigger cache | capacity misses | hit time, area, power |
| Higher associativity | conflict misses | hit time (N compares + mux), power |
| **Bigger blocks** | compulsory misses (spatial locality) | fewer blocks → more conflict/capacity misses; **higher miss penalty** |
| Second-level cache | miss penalty of L1 | area |
- Block size has a sweet spot: miss rate first falls, then rises as blocks get too big for the cache.

## 3. Writing Cache-Friendly Code
- C arrays are **row-major**: `A[i][j]` and `A[i][j+1]` are adjacent.
```c
// Good: stride-1 inner loop
for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++)
        sum += A[i][j];

// Bad: inner loop jumps N*4 bytes -> new block on almost every access
for (int j = 0; j < N; j++)
    for (int i = 0; i < N; i++)
        sum += A[i][j];
```

### Matrix multiply C = A × B: loop order
| Inner loop index | A access | B access | C access | Verdict |
|---|---|---|---|---|
| i-j-**k** | row ✔ | column ✘ | fixed | OK |
| i-k-**j** | fixed | row ✔ | row ✔ | ✅ best |
| j-k-**i** | column ✘ | fixed | column ✘ | ❌ worst |

## 4. Cache Blocking (Tiling)
![CS61C_W11_cache_blocking|850](HW/Picture/CS61C_W11_cache_blocking.png)
- Work on **B × B sub-matrices** small enough that tiles of A, B and C fit in the cache together; reuse each loaded element B times before it's evicted.
```c
for (int ii = 0; ii < N; ii += BS)
  for (int kk = 0; kk < N; kk += BS)
    for (int jj = 0; jj < N; jj += BS)
      for (int i = ii; i < ii + BS && i < N; i++)
        for (int k = kk; k < kk + BS && k < N; k++) {
          double a = A[i][k];                       // reused across the j loop
          for (int j = jj; j < jj + BS && j < N; j++)
            C[i][j] += a * B[k][j];
        }
```
- Pick BS so that ~3 × BS² × 8 bytes ≤ cache size. Also works for **matrix transpose**.

> 💡 GPU link (EEP 524): CUDA **shared-memory tiling** in matmul is exactly this, with a programmer-managed cache.

## 5. Why Parallelism Now?
- 1990s–2000s: performance came from higher clocks and deeper pipelines.
- **Power wall**: power density exploded (∝ C·V²·f), Dennard scaling ended, Moore's Law is slowing → more cores and wider SIMD instead of faster cores.
- **Hardware parallelism is useless unless software is written to use it.**

## 6. Amdahl's Law
![CS61C_W11_amdahl|850](HW/Picture/CS61C_W11_amdahl.png)
- Time after = time affected / speedup factor + time **not** affected.
- **Speedup = 1 / ((1 − F) + F / S)**, F = fraction sped up, S = its speedup.
- Example: speed up 1/3 of a program by 2× → 1 / (2/3 + 1/6) = **1.2×**.
- With P processors and serial fraction s: **speedup(P) = 1 / (s + (1 − s) / P) → 1/s** as P → ∞.

| Parallel fraction | 8 cores | 128 cores | ∞ cores |
|---|---|---|---|
| 50% | 1.78× | 1.98× | 2× |
| 90% | 4.7× | 9.3× | 10× |
| 95% | 5.9× | 17.4× | 20× |
| 99% | 7.5× | 56.4× | 100× |
- For **10×** on 128 processors you need the serial part to be **≤ ~9%**.
- Strong scaling (fixed problem size) is limited by Amdahl; **weak scaling** (problem grows with P) scales better.

## 7. Single-Thread Optimizations (before going parallel)
- **Loop unrolling**: fewer branch / index instructions per element, more independent work for the pipeline.
```c
for (i = 0; i + 4 <= n; i += 4) {          // 4 independent accumulators
    s0 += a[i]; s1 += a[i+1]; s2 += a[i+2]; s3 += a[i+3];
}
for (; i < n; i++) s0 += a[i];             // tail
sum = s0 + s1 + s2 + s3;
```
- Multiple accumulators break the dependency chain on one register.
- Compilers already do this at `-O2/-O3` (`-funroll-loops`) — usually hard to beat by hand; FP unrolling is limited because FP add isn't associative.
- DGEMM benchmark (matrix multiply in C): unoptimized → `-O3` → SIMD → blocking → OpenMP; each step multiplies the speedup.

## 8. Flynn's Taxonomy
| | Single Data | Multiple Data |
|---|---|---|
| **Single Instruction** | SISD (classic CPU) | **SIMD** (vector units, GPUs) |
| **Multiple Instruction** | MISD (rare) | **MIMD** (multicore, [Week 12](Week%2012.md)) |
- Modern chips = MIMD of SIMD cores.

## 9. SIMD
![CS61C_W11_simd_lanes|750](HW/Picture/CS61C_W11_simd_lanes.png)
- **One instruction operates on a whole vector register** of packed elements (data-level parallelism).

| x86 extension | Register | ints (32-bit) | floats | doubles |
|---|---|---|---|---|
| SSE | 128-bit `xmm` (`__m128`, `__m128i`, `__m128d`) | 4 | 4 | 2 |
| AVX / AVX2 | 256-bit `ymm` (`__m256`, `__m256d`) | 8 | 8 | 4 |
| AVX-512 | 512-bit `zmm` | 16 | 16 | 8 |

### Intel Intrinsics (C functions that map to single instructions)
| Intrinsic | Meaning |
|---|---|
| `_mm_loadu_si128(p)` / `_mm_storeu_si128(p, v)` | load / store 4 ints (unaligned) |
| `_mm_setzero_si128()` / `_mm_set1_epi32(x)` | all 0 / broadcast x |
| `_mm_add_epi32(a, b)` / `_mm_mullo_epi32(a, b)` | lane-wise add / multiply |
| `_mm_cmpgt_epi32(a, b)` | lane-wise a > b → all-1s / all-0s mask |
| `_mm_and_si128(a, b)` | bitwise AND (use with masks) |
| `_mm256_loadu_pd`, `_mm256_add_pd`, `_mm256_mul_pd`, `_mm256_fmadd_pd` | 4 doubles; FMA = a·b + c |
- Naming: `_mm` (128) / `_mm256`; suffix `ps` = packed single, `pd` = packed double, `epi32` = packed 32-bit ints.

### Example: sum of ints
```c
#include <immintrin.h>
int sum_simd(const int *a, int n) {
    __m128i acc = _mm_setzero_si128();
    int i;
    for (i = 0; i + 4 <= n; i += 4)                     // vector body
        acc = _mm_add_epi32(acc, _mm_loadu_si128((const __m128i *)(a + i)));
    int t[4];
    _mm_storeu_si128((__m128i *)t, acc);
    int s = t[0] + t[1] + t[2] + t[3];
    for (; i < n; i++) s += a[i];                        // TAIL CASE!
    return s;
}
```
- Conditional work without branches: compare → mask → AND (e.g., "sum only elements > 100").
- ⚠️ Always handle the **tail** (n not a multiple of the vector width) — classic Lab 7 / Project 4 bug.

| | CPU SIMD | GPU SIMT (EEP 524) |
|---|---|---|
| Programmer writes | intrinsics / vector code | scalar code per thread |
| Width | 4–16 lanes | warp = 32 threads |
| Divergence | masks | per-thread branches, serialized inside a warp |
