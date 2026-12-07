# U17 - Data-Level Parallelism (SIMD)

## Big Picture
- Clock rates stopped rising (~2005, power wall) → performance now comes from **parallelism**.
- **DLP**: do the **same operation on many data** at once, with one instruction.
- GPU version of the same idea (SIMT): EEP 524 (GPU Computing).

---

## 1. Kinds of Parallelism
| Level | Example | Unit |
|---|---|---|
| Request-level | many web requests on a server farm | U18 / warehouse-scale |
| **Data-level** | SIMD, GPU | this unit |
| Instruction-level | pipelining, superscalar | [[U13 - Pipelining and Hazards]] |
| Thread-level | multicore + OpenMP | [[U18 - Thread-Level Parallelism OpenMP]] |

## 2. Flynn's Taxonomy
| | Single Data | Multiple Data |
|---|---|---|
| **Single Instruction** | SISD (classic CPU) | **SIMD** (vector units, GPUs) |
| **Multiple Instruction** | MISD (rare) | **MIMD** (multicore) |
- Modern chips: MIMD of SIMD cores (multicore, each with vector units).

## 3. x86 SIMD (Intel Intrinsics)
| Extension | Register width | # of `float`s |
|---|---|---|
| SSE | 128-bit (`xmm`) | 4 |
| **AVX / AVX2** | 256-bit (`ymm`) | 8 |
| AVX-512 | 512-bit (`zmm`) | 16 |

Common intrinsics (AVX, `#include <immintrin.h>`):
| Intrinsic | Meaning |
|---|---|
| `__m256 v = _mm256_loadu_ps(p)` | load 8 floats (unaligned) |
| `_mm256_storeu_ps(p, v)` | store 8 floats |
| `_mm256_add_ps(a, b)` / `_mm256_mul_ps` | element-wise add / mul |
| `_mm256_fmadd_ps(a, b, c)` | a*b + c (FMA) |
| `_mm256_setzero_ps()` / `_mm256_set1_ps(x)` | all 0 / broadcast x |
- Integer: `__m256i`, `_mm256_add_epi32`, etc.

### Example: Vector Sum
```c
float sum_simd(float *a, int n) {
    __m256 acc = _mm256_setzero_ps();
    int i;
    for (i = 0; i + 8 <= n; i += 8)              // vector body
        acc = _mm256_add_ps(acc, _mm256_loadu_ps(a + i));
    float tmp[8];
    _mm256_storeu_ps(tmp, acc);
    float s = tmp[0]+tmp[1]+tmp[2]+tmp[3]+tmp[4]+tmp[5]+tmp[6]+tmp[7];
    for (; i < n; i++) s += a[i];                 // tail case!
    return s;
}
```
> 💡 Always handle the **tail** (n not a multiple of the vector width) — classic bug in Proj 4.

## 4. Loop Unrolling
- Fewer branch/loop-overhead instructions; more independent operations for the pipeline.
```c
for (i = 0; i + 4 <= n; i += 4) {
    s0 += a[i]; s1 += a[i+1]; s2 += a[i+2]; s3 += a[i+3];   // 4 independent accumulators
}
for (; i < n; i++) s0 += a[i];
s = s0 + s1 + s2 + s3;
```
- Multiple accumulators break the **dependency chain** on one register → better ILP.
- Compilers do this at `-O3` (`-funroll-loops`), but not always with FP (non-associative).

## 5. RISC-V Vector Extension (RVV)
- **Vector-length agnostic**: `vsetvli` tells hardware how many elements to process this iteration → same binary runs on different vector widths, no tail loop.
```asm
loop:
  vsetvli t0, a0, e32, m1   # t0 = min(n, VLMAX)
  vle32.v v0, (a1)
  vle32.v v1, (a2)
  vadd.vv v2, v0, v1
  vse32.v v2, (a3)
  # advance pointers by t0*4, a0 -= t0, loop while a0 > 0
```

## 6. SIMD vs GPU (SIMT)
| | CPU SIMD | GPU SIMT |
|---|---|---|
| Programmer writes | vector instructions/intrinsics | scalar code per thread |
| Width | 4–16 lanes | warp of 32 threads |
| Divergence | masks | per-thread branch, serialized within a warp |
| Memory | caches | coalescing + shared memory |
