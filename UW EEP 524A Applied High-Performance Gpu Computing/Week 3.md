# Week 3 – SIMT & Warps, Performance Theory, Roofline, MMULT (naive → tiled)

> **Lecture 3 (Tue Oct 20, 2026).** How the hardware actually runs threads (SIMT, warps) and how to reason about performance (speedup laws, arithmetic intensity, roofline). Matrix multiplication becomes the running case study: naive global-memory kernel → shared-memory tiled kernel. HW2 (2-D Gaussian blur, NCU CLI, host timers) uses this lecture.
>
> **Logistics**
> - HW2 due **Tue 10/27, 5:59 PM** (2D Gaussian blur, filter in shared memory, NCU CLI, host timers).
> - AppStream sessions expire after **4 h** → save work to cloud storage.
> - TA office hours: Devika Thu 11:30-1, Diya Mon 6:30-8:30 PM.
> - Multiple-choice answers need the **answer + explanation** for full credit.

---

## 1. Architecture Background
- **Von Neumann**: processing unit (ALU + registers), control unit (PC, IR), one memory for data and instructions, I/O.
- **Flynn's taxonomy**: SISD, **SIMD**, MISD, MIMD.

| | CPU SIMD | NVIDIA SIMT |
|---|---|---|
| Unit you program | the **vector** (wide register) | the **scalar thread** |
| Width / masking / layout | explicit (programmer or compiler) | implicit (hardware) |

## 2. Warps
- A block on an SM is split into **32-thread warps** by consecutive thread index (an implementation choice, not part of the CUDA model).
  - 1D: warp0 = threads 0-31, warp1 = 32-63, …
  - 2D/3D: index is linearized **row-major** (x fastest, then y, then z).
- Partial warps are padded with inactive threads.
- Examples:
  - 3 blocks × 256 threads on one SM → 8 warps/block → **24 warps**.
  - 3D block Z×Y×X = 2×8×4 → warp0 = T(0,0,0)…T(0,7,3), warp1 = T(1,0,0)…T(1,7,3).
- **Zero-overhead warp scheduling**: warps whose operands are ready are *eligible*; the scheduler picks by priority; all threads of a warp run the same instruction.
- Warp-level primitives (vote / match / reduce / shuffle / `__sync`) treat the warp as an extra level between block and thread.

![EEP524_W3_warps|700](HW/Picture/EEP524_W3_warps.png)
*A block is cut into 32-thread warps by linear thread index*

## 3. Performance Theory
**Analysis-driven optimization**
1. Establish a baseline. 2. Set a target. 3. Modify iteratively. 4. Start from a working version and **verify after every change** (bit-identical results are not required). 5. Measure.

**Speedup and efficiency**
```
S_P = T_1 / T_P            Efficiency = S_P / P = T_1 / (P · T_P)
```
- Linear speedup → efficiency 100%; superlinear → > 100%.
- *Relative* speedup uses the parallel code run serially as T₁; *absolute* uses the best serial algorithm.
- **Strong scaling**: fixed problem, vary P (memory per processor = M/P). **Weak scaling**: problem grows with P (memory per processor = M).

**Amdahl's law** (f = serial fraction)
```
S_P ≤ 1 / (f + (1 − f)/P)        S_∞ ≤ 1/f
```
- Speedup is capped by the non-parallel part even with infinite workers.

**Gustafson-Barsis**: serial part stays constant while the parallel part grows → speedup grows almost linearly with P.

**Asymptotic example**: dot product of length N on P workers = N/P local work + log₂P tree reduction → speedup ≈ Θ(P) when N ≫ log₂P.

**Big-O / Ω / Θ** used to describe growth independent of hardware (e.g. 3x² + 8x log x is Θ(x²)).

## 4. Arithmetic Intensity and Roofline
```
AI = FLOPs / bytes of memory traffic
```
- Example: 100 GB/s, 625 GFLOP/s → need AI = 6.25 FLOP/B to reach both peaks.
- FLOP = add, sub, mul, compare. Division / sqrt run on the **SFU** and count separately; FP64 is usually ~2× slower.

| BLAS level | Example | Work |
|---|---|---|
| 1 (1979) | SAXPY y = αx + y | O(n) |
| 2 (1988) | GEMV y = αAx + βy | O(n²) |
| 3 (1990) | **GEMM C = αAB + βC** | O(n³) |

- **Roofline** (Williams 2009): performance (FLOP/s) vs AI. Low AI → under the sloped bandwidth roof (memory-bound); high AI → under the flat compute roof.
- Theoretical rooflines are optimistic → always use **measured** data.
- Design considerations: total work, total communication (not free, not uniform), **locality**, and the **critical path / span** (includes the serial part).

![EEP524_W3_roofline|700](HW/Picture/EEP524_W3_roofline.png)
*T4 FP32 roofline: ridge ≈ 25 FLOP/B*

## 5. MMULT: Naive Kernel (v0, all global memory)
- C = A·B with A: M×P, B: P×N → **2MNP FLOPs** (≈ 2N³ for square).
- Ideal traffic: read 2N²·D, write N²·D → AI ≈ N / (3D) = O(N) **if** each element is read once.
- Map the outer two loops to a 2D grid; **one thread per output element**:
```cuda
__global__ void mmult_sqr_gmem(float* M, float* N, float* P, int width)
{
    int row = blockIdx.y * blockDim.y + threadIdx.y;
    int col = blockIdx.x * blockDim.x + threadIdx.x;
    if ((row < width) && (col < width)) {
        float pval = 0;
        for (int k = 0; k < width; ++k)
            pval += M[row * width + k] * N[k * width + col];
        P[row * width + col] = pval;
    }
}
```
- Per thread: 2·width FLOPs for 8·width bytes read → **AI ≈ 0.25 FLOP/B**.

**T4 numbers**
| | |
|---|---|
| SMs × FP32 cores | 40 × 64 = 2560 |
| Peak FP32 | 2560 × 1.59 GHz × 2 (FMA) = **8.14 TFLOP/s** |
| Peak DRAM BW | GDDR6, 5.001 GHz × 32 B × 2 = **320 GB/s** |
| Ridge AI | 8.14 T / 320 G = **25.4 FLOP/B** |
- Naive MMULT reaches only 0.25 / 25.4 ≈ **1%** of peak.
- T4 limits: 1024 threads/block, block ≤ (1024, 1024, 64), grid ≤ (2³¹, 65535, 65535).

## 6. CUDA Memory Spaces
| Declaration | Memory | Scope | Lifetime |
|---|---|---|---|
| `int v;` (automatic) | register | thread | thread |
| per-thread array | local (in global DRAM) | thread | thread |
| `__shared__ int s;` | shared | block | block |
| `__device__ int g;` | global | grid | application |
| `__constant__ int c;` | constant | grid | application |
- Host needs access → global or constant (declared outside any function). Otherwise → register or shared (inside the kernel).
- **Shared memory**: on-chip SRAM, one per SM, much faster than global, visible to the block only, gone when the block ends; programmer-managed scratchpad.
- Static: `__shared__ float tile[TW][TW];` Dynamic: `extern __shared__ float s[];` + size as the 3rd launch parameter `<<<grid, block, bytes, stream>>>`.

## 7. Tiled MMULT (v1, shared memory)
- Key insight: each row of M and column of N is reused **width** times → DRAM traffic can drop by the tile width.
- Split the computation into **phases**; each phase: **LOAD** one M tile + one N tile into shared memory → **USE** them for a partial dot product.
- Each thread loads one M element and one N element at its own position:
```
M[Row*Width + p*TILE_WIDTH + tx]
N[(p*TILE_WIDTH + ty)*Width + Col]
```
```cuda
for (int p = 0; p < Width / TILE_WIDTH; ++p) {
    ds_M[ty][tx] = M[Row*Width + p*TILE_WIDTH + tx];
    ds_N[ty][tx] = N[(p*TILE_WIDTH + ty)*Width + Col];
    __syncthreads();                       // RAW: tile fully loaded
    for (int i = 0; i < TILE_WIDTH; ++i)
        Pvalue += ds_M[ty][i] * ds_N[i][tx];
    __syncthreads();                       // WAR: done reading before overwrite
}
P[Row*Width + Col] = Pvalue;
```
- `__syncthreads()`: all threads of the block must reach it (otherwise **deadlock**) → that's why a whole block runs on one SM.
  - 1st barrier = **read-after-write**, 2nd = **write-after-read**.
- AI improves to **TILE_WIDTH × 2 / 8 = TILE_WIDTH / 4**: 16 → 4, 32 → 8, 128 → 32 (limited by shared memory per SM).
- H100 ridge ≈ 66.9 TFLOP/s / 3.35 TB/s ≈ 20 FLOP/B.

![EEP524_W3_tiled_mmult|700](HW/Picture/EEP524_W3_tiled_mmult.png)
*Each phase loads one M tile and one N tile*

## 8. Host Timing (HW2)
- `#include "profileapi.h"`: `QueryPerformanceCounter()` (< 1 µs time stamp) and `QueryPerformanceFrequency()` → elapsed = Δcount / frequency.

---

## 9. Takeaways
- **SIMT**: you write scalar thread code; the hardware groups **32 threads into a warp** and runs them on SIMD lanes, handling masking, divergence and latency hiding.
- Performance is measured as **latency** (time per task) and **throughput** (tasks per time). Bandwidth can be bought; latency is bounded by physics.
- **Amdahl** (fixed problem) vs **Gustafson** (problem grows with P).
- **Arithmetic intensity (AI) = FLOPs / bytes moved**. The **roofline** shows whether a kernel is memory-bound or compute-bound.
- **Matrix multiplication** (~99% of transformer FLOPs) is the running case study: naive global-memory kernel AI = 0.25 → **tiled shared-memory kernel AI = TILE_WIDTH / 4**.
