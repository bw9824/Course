# Week 8 – Thread Coarsening and Register Tiling: SGEMM Kernels 4 and 5

> **Lecture 8 (Tue Nov 24, 2026).** The tiled MMULT from Week 3 (Boehm's Kernel 3) still issues two shared-memory loads per FMA, so it stalls on the shared-memory queue. This lecture applies the tiling idea one level further down the hierarchy: each thread computes **several outputs** (thread coarsening) and keeps operands and accumulators in **registers** (register tiling). Kernel 4 uses a 1-D strip per thread; Kernel 5 uses a 2-D 8 × 8 square. This is the material behind project tier T3 ([[Final Project]]).
>
> **Logistics**
> - Leaderboard is live (overall and by tier); 19 of 24 teams had submitted T0. The AWS T4 image now has the dataset at `C:\resnet18\resnet18_pack`.
> - Presentation time-slot sign-up by **Fri 11/27** (otherwise auto-assigned); 8 presentations per day, 6:30–8:45 PM.
> - Proposals received (credit unless the instructor reaches out). **Design spec moved to Fri 12/4** (moved again to Sun 12/6 in Week 9).
> - Tiers 1+ open until **Tue 12/15, 5 PM**. Submit **one tier per submission** (one kernel set per zip); an FP16 (reduced-precision) entry is allowed at any tier.
> - Last pop quiz (bonus only).

---

## 1. Where We Are: Boehm's SGEMM Ladder
RTX A6000, 4096² FP32 (S. Boehm, *How to Optimize a CUDA Matmul Kernel*, 2022):

| Kernel | Idea | GFLOP/s | % of cuBLAS |
|---|---|---|---|
| 1 | naive, 1 thread → 1 output | 309 | 1.3% |
| 2 | global-memory coalescing | 1,987 | 8.5% |
| 3 | 32 × 32 shared-memory tiles | 2,980 | 12.8% |
| **4** | **1-D blocktiling (TM = 8 outputs per thread)** | **8,475** | 36.5% |
| **5** | **2-D blocktiling (8 × 8 per thread)** | **15,972** | 68.7% |
| 6 | vectorized (`float4`) loads, As transposed | 18,237 | |
| 9 | autotuned tile sizes | 19,721 | |
| 10 | warptiling | 21,779 | |
| cuBLAS | | 23,250 | 100% |

## 2. Why Kernel 3 Stalls
```cuda
for (int dotIdx = 0; dotIdx < BLOCKSIZE; ++dotIdx)          // Kernel 3, one output
    tmp += As[threadRow * BLOCKSIZE + dotIdx] * Bs[dotIdx * BLOCKSIZE + threadCol];
// PTX per iteration: ld.shared (As), ld.shared (Bs), fma
```
- **2 shared loads (LDS) per FMA.** LDS instructions queue in the SM's memory-I/O (MIO) pipe → NCU shows warps mostly in **"Stall MIO Throttle"**.
- Occupancy was not Kernel 3's main problem; the **load-to-FMA ratio** was.
- Fix: give each thread more outputs and reuse each loaded value from a register.

## 3. Kernel 4: Vocabulary (4096², Boehm's launch)
| Symbol | Meaning | Value |
|---|---|---|
| M, N, K | C is M×N, A is M×K, B is K×N (row-major) | 4096 |
| BM, BN | block tile of C per thread block | 64 × 64 |
| BK | K-slice staged in shared memory per outer iteration | 8 |
| TM | outputs per thread, stacked vertically (the "1-D" tile) | 8 |
| blockDim.x | BM·BN / TM | 512 threads (16 warps) |
| gridDim | (CEIL_DIV(N, BN), CEIL_DIV(M, BM)) | (64, 64) = 4,096 blocks |
| cRow, cCol | block's tile position = blockIdx.y, blockIdx.x | 0 … 63 |
| threadRow, threadCol | threadIdx.x / BN, threadIdx.x % BN | 0–7, 0–63 |
| innerRowA, innerColA | threadIdx.x / BK, threadIdx.x % BK (element loaded into As) | 0–63, 0–7 |
| innerRowB, innerColB | threadIdx.x / BN, threadIdx.x % BN (element loaded into Bs) | 0–7, 0–63 |
| As, Bs | shared tiles BM×BK and BK×BN | 512 + 512 floats = 4 KB |
| threadResults[TM] | register accumulators | 8 floats |
| bkIdx / dotIdx / resIdx | outer (K-slices) / middle (k inside slice) / inner (which output) loop | K/BK = 512 / 8 / 8 iterations |
| tmpB | register copy of Bs[dotIdx][threadCol], reused for all TM outputs | 1 float |

![EEP524_W8_block_tile|700](HW/Picture/EEP524_W8_block_tile.png)
*One block owns a BM×BN tile of C and walks K in steps of BK*

## 4. Kernel 4: Mapping Threads to Outputs and Loads
**Compute mapping** (the 1 × 8 strip):
- Thread 69 → threadRow = 69 / 64 = **1**, threadCol = 69 % 64 = **5** → owns C rows 8–15, column 5 of the tile.
- A warp = 32 consecutive threads = same threadRow, 32 consecutive threadCol → an **8 × 32 sub-tile**.
- 8 thread rows × 8 outputs = 64 rows; 512 threads × 8 = 4,096 = 64 × 64 outputs.
- Why a **column** strip: all 8 outputs share the same column of B → **one Bs value feeds 8 FMAs**.

**Load mapping** (one float per thread per tile):
- As has 64 × 8 = 512 entries, Bs has 8 × 64 = 512 → exactly one each per thread (`assert(BM*BK == blockDim.x)`).
- A warp's B load = 32 consecutive floats of one row → 128 B, 4 sectors (ideal). A warp's A load = 4 rows × 8 floats → 4 sectors, 100% used but in 4 cache lines.

**Launch and pointers**
```cuda
const uint BM = 64, BN = 64, BK = 8, TM = 8;
dim3 gridDim(CEIL_DIV(N, BN), CEIL_DIV(M, BM));   // (64, 64)
dim3 blockDim((BM * BN) / TM);                    // 512
// in the kernel
A += cRow * BM * K;                 // down cRow*64 rows
B += cCol * BN;                     // right cCol*64 columns
C += cRow * BM * N + cCol * BN;     // my 64x64 tile
// per outer iteration
A += BK;  B += BK * N;              // 8 columns right / 8 rows down
```
> 💡 **Block → tile mapping is a locality decision.** Blocks are scheduled roughly in blockIdx order, so consecutive `blockIdx.x` share a slab of A and read adjacent slabs of B. Swapping x and y cost Boehm about **30%** on large matrices (lower L2 hit rate).

## 5. Kernel 4: Code
```cuda
template <const int BM, const int BN, const int BK, const int TM>
__global__ void sgemm1DBlocktiling(int M, int N, int K, float alpha,
                                   const float *A, const float *B, float beta, float *C) {
  const uint cRow = blockIdx.y, cCol = blockIdx.x;
  const int threadCol = threadIdx.x % BN;
  const int threadRow = threadIdx.x / BN;
  __shared__ float As[BM * BK];
  __shared__ float Bs[BK * BN];
  A += cRow * BM * K;  B += cCol * BN;  C += cRow * BM * N + cCol * BN;
  const uint innerColA = threadIdx.x % BK, innerRowA = threadIdx.x / BK;
  const uint innerColB = threadIdx.x % BN, innerRowB = threadIdx.x / BN;
  float threadResults[TM] = {0.0};

  for (uint bkIdx = 0; bkIdx < K; bkIdx += BK) {
    As[innerRowA * BK + innerColA] = A[innerRowA * K + innerColA];
    Bs[innerRowB * BN + innerColB] = B[innerRowB * N + innerColB];
    __syncthreads();                       // tile complete before anyone reads it
    A += BK;  B += BK * N;
    for (uint dotIdx = 0; dotIdx < BK; ++dotIdx) {
      float tmpB = Bs[dotIdx * BN + threadCol];        // 1 SMEM load, reused 8x
      for (uint resIdx = 0; resIdx < TM; ++resIdx)
        threadResults[resIdx] += As[(threadRow * TM + resIdx) * BK + dotIdx] * tmpB;
    }
    __syncthreads();                       // done reading before the next slice overwrites
  }
  for (uint resIdx = 0; resIdx < TM; ++resIdx)
    C[(threadRow * TM + resIdx) * N + threadCol] =
        alpha * threadResults[resIdx] + beta * C[(threadRow * TM + resIdx) * N + threadCol];
}
```
- Trace for thread 69, bkIdx = 0, dotIdx = 0: tmpB = Bs[0][5]; threadResults[r] += As[8 + r][0] · tmpB, r = 0…7 → **9 shared loads for 8 FMAs**.
- After all 512 slices: threadResults[r] = Σₖ A[8 + r][k]·B[k][5]; then C[8 + r][5] = α·threadResults[r] + β·C[8 + r][5].

## 6. Kernel 4: The Accounting
| Per thread (K = 4096) | Kernel 3 (1 output) | Kernel 4 (TM = 8) |
|---|---|---|
| Outer iterations | K/32 = 128 | K/8 = 512 |
| GMEM loads per output | K/16 = 256 | K/32 = 128 |
| SMEM loads per iteration | 32 · 2 = 64 | 8 · (1 + 8) = 72 |
| SMEM loads per output | 2K = 8,192 | 9K/8 = 4,608 |
| **SMEM loads per FMA** | **2** | **1.125** |
| FMAs per output | K | K |

**Thread-level rule:** a thread computing a TM × TN tile needs **TM + TN loads for TM·TN FMAs** per k-step.

| Thread tile | Loads per k-step | FMAs | Loads / FMA |
|---|---|---|---|
| 1 × 1 (K3) | 2 | 1 | 2 |
| 8 × 1 (K4) | 9 | 8 | 1.125 |
| 8 × 8 (K5) | 16 | 64 | 0.25 |

**Block-level rule** (GMEM → SMEM):
```
FLOP per byte = 2·BM·BN·BK / (4·(BM + BN)·BK) = BM·BN / (2·(BM + BN))
```
| Block tile | FLOP/B |
|---|---|
| 32 × 32 (K3) | 8 |
| 64 × 64 (K4) | 16 |
| 128 × 128 (K5) | 32 |
- Work grows with tile **area**, traffic with its **perimeter** → doubling the edge doubles FLOP/B.
- **BK cancels**: the slice width sets shared-memory size and sync frequency, not intensity.
- Limit: 1,024 threads per block and bigger tiles mean fewer blocks (worse tile quantization on small matrices).

## 7. Compiler Sidenote: Loop Order and Unrolling
- Writing the loops the "naive" way (resIdx outside, no `tmpB`) gives 128 SMEM loads per slice in the source, but **measured: no difference**. BK and TM are template constants → nvcc fully unrolls, sees the repeated `Bs[...]` load and keeps one copy in a register.
- Still write the reuse explicitly: it documents intent and survives when trip counts stop being constants.
- **Check, don't assume**: SASS (`cuobjdump -sass`, Godbolt) and NCU instruction statistics show the real load count.
- Unrolling needs constants → one reason tile sizes are **template parameters**, not kernel arguments.

## 8. Kernel 4: Occupancy and Parameter Constraints
| Per block | Kernel 3 | Kernel 4 |
|---|---|---|
| Threads | 1,024 (32 warps) | 512 (16 warps) |
| Shared memory | 8 KB | 4 KB |
| Outputs | 1,024 | 4,096 |
| Blocks per SM (A6000, 1,536 threads) | 1 | up to 3 |
| Warps per SM (max 48) | 32 (66%) | 48 (100%) if regs ≤ 42 per thread |
- Parameters are **not independent**: threads = BM·BN / TM = 512, and one-float-per-thread loading needs BM·BK = BN·BK = threads → **BK = BN / TM = 8**.
- Register limit for 3 resident blocks: 65,536 / (3 × 512) = **42 registers per thread**.

## 9. Kernel 5: 2-D Blocktiling (8 × 8 per Thread)
| Parameter | Value |
|---|---|
| BM × BN, BK | 128 × 128, 8 |
| TM × TN | 8 × 8 = 64 outputs per thread |
| Threads per block | BM·BN / (TM·TN) = **256** (16 × 16 thread grid) |
| threadCol, threadRow | threadIdx.x % (BN/TN), threadIdx.x / (BN/TN) → 0–15 each |
| Grid (4096²) | (32, 32) = 1,024 blocks |
| Shared memory | As 128×8 + Bs 8×128 = 8 KB |
| Registers per thread (live state) | threadResults[64] + regM[8] + regN[8] = 80 floats |

**Loading: 4 floats per thread per tile.** 1,024 entries per tile, 256 threads → loop with a stride:
```cuda
const uint strideA = numThreadsBlocktile / BK;   // 256/8   = 32 rows per pass
const uint strideB = numThreadsBlocktile / BN;   // 256/128 = 2 rows per pass
for (uint off = 0; off < BM; off += strideA)     // 4 passes
  As[(innerRowA + off) * BK + innerColA] = A[(innerRowA + off) * K + innerColA];
for (uint off = 0; off < BK; off += strideB)     // 4 passes
  Bs[(innerRowB + off) * BN + innerColB] = B[(innerRowB + off) * N + innerColB];
```
- Each pass still spans whole rows with consecutive threads → **coalescing preserved**.
- This also frees BK from the "one float per thread" constraint of Kernel 4.

**Main loop: fill registers, then an outer product**
```cuda
template <const int BM, const int BN, const int BK, const int TM, const int TN>
__global__ void __launch_bounds__((BM * BN) / (TM * TN), 1)
sgemm2DBlocktiling(int M, int N, int K, float alpha, const float *A,
                   const float *B, float beta, float *C) {
  ...
  float threadResults[TM * TN] = {0.0};
  float regM[TM] = {0.0}, regN[TN] = {0.0};
  for (uint bkIdx = 0; bkIdx < K; bkIdx += BK) {
    /* 4 + 4 strided loads into As, Bs */
    __syncthreads();
    A += BK;  B += BK * N;
    for (uint dotIdx = 0; dotIdx < BK; ++dotIdx) {
      for (uint i = 0; i < TM; ++i) regM[i] = As[(threadRow * TM + i) * BK + dotIdx];
      for (uint i = 0; i < TN; ++i) regN[i] = Bs[dotIdx * BN + threadCol * TN + i];
      for (uint m = 0; m < TM; ++m)
        for (uint n = 0; n < TN; ++n)
          threadResults[m * TN + n] += regM[m] * regN[n];     // registers only
    }
    __syncthreads();
  }
  /* write 8 rows of 8 consecutive floats with alpha/beta */
}
```
- Thread 37 → threadRow 2, threadCol 5 → owns C rows 16–23, columns 40–47 of the tile. Per dotIdx: 16 SMEM loads, then 64 FMAs; e.g. threadResults[19] += A[18][0]·B[0][43].

![EEP524_W8_k5_threads|700](HW/Picture/EEP524_W8_k5_threads.png)
*Kernel 5: mapping a thread to its 8×8 outputs*

## 10. Kernel 5: The Accounting
| Per thread (K = 4096) | Kernel 3 | Kernel 4 | Kernel 5 |
|---|---|---|---|
| Block tile, thread tile | 32², 1 | 64², 1 × 8 | 128², 8 × 8 |
| GMEM loads per output | K/16 = 256 | K/32 = 128 | **K/64 = 64** |
| SMEM loads per iteration | 64 | 72 | 8 · (8 + 8) = 128 |
| SMEM loads per output | 8,192 | 4,608 | K/4 = 1,024 |
| **SMEM loads per FMA** | 2 | 1.125 | **0.25** |

| Kernel | FMA per SMEM load (thread level) | FLOP per GMEM byte (block level) |
|---|---|---|
| 3 | 0.5 | 8 |
| 4 | 0.89 | 16 |
| 5 | **4** (= TM·TN / (TM + TN) = 64/16) | **32** |
- Same shape argument at two scales: work grows with area, traffic with perimeter.
- 32 FLOP/B is still below the A6000 ridge (~50 FLOP/B), but L2 hits between blocks sharing slabs raise the real DRAM-level intensity (cuBLAS reaches ≈ 245 FLOP/B on this problem).

![EEP524_W8_thread_tiles|700](HW/Picture/EEP524_W8_thread_tiles.png)
*SMEM loads per FMA per k-step: Kernel 3 → 4 → 5*

## 11. Kernel 5: The Warp's View of Shared Memory
Warp 1 = threads 32–63 → threadRow ∈ {2, 3}, threadCol = 0…15.
- **regM** (`As[(threadRow·8 + i)·8 + dotIdx]`): only 2 distinct addresses per warp → two **broadcasts**, no conflict. But a thread's 8 values are a **column** of As (8 words apart) → 8 scalar LDS.
- **regN** (`Bs[dotIdx·128 + threadCol·8 + i]`): 16 addresses with stride 8 words → as scalar loads only banks {i, 8+i, 16+i, 24+i} → **4-way conflict**. In practice the 8 values are contiguous → compiler emits **2 × LDS.128**; vector loads are serviced in 8-lane phases, so it is better than the scalar analysis but not conflict-free.
- Load instructions per k-step: 8 + 2 = 10 now → **2 + 2 = 4** after transposing As during the GMEM → SMEM copy (Kernel 6).

## 12. The Price: Registers, Occupancy, ILP
| | Kernel 4 | Kernel 5 |
|---|---|---|
| Threads per block | 512 | 256 |
| Live floats per thread | 9 | 80 |
| Shared memory per block | 4 KB | 8 KB |
| Blocks per SM by registers | 3 if ≤ 42 regs | 2 if ≤ 128 regs |
| Warps per SM (max 48) | 48 (100%) | 16 (33%) at 128 regs |
- `__launch_bounds__(maxThreadsPerBlock, minBlocksPerSM)`: `(256, 1)` lets ptxas use up to **255 registers** per thread instead of capping them to fit more blocks.
- **Occupancy drops, and that is fine**: each k-step gives one warp 64 independent FMAs → **instruction-level parallelism** keeps the FMA pipe busy instead of warp switching (Volkov's "occupancy vs ILP").
- **Arrays stay in registers only if every index is a compile-time constant after unrolling** (`threadResults[19]` is just a named register). A run-time index forces the array into **local memory** (off-chip, ~100× the cost).
- After full unrolling: 8 × (16 loads + 64 FFMA) = 592 instructions per K-slice, **86% FFMA**.
- Why not 16 × 16 per thread? 256 accumulators exceed the 255-register limit → spills.

> ⚠️ Always check `ptxas -v` ("spill stores / spill loads") and the SASS: `STL` / `LDL` instructions mean spills, which erase the gain.

## 13. Result and Outlook
- Kernel 4: 2,980 → **8,475 GFLOP/s (2.8×)**, the largest single step in the worklog; MIO-throttle stalls drop sharply.
- Kernel 5: 8,475 → **15,972 GFLOP/s (1.9×)**, 68.7% of cuBLAS. Profiling still shows memory-pipeline stalls: the remaining lever is the **number of load instructions**, not bytes.

| Next | Idea | GFLOP/s |
|---|---|---|
| Kernel 6 | `float4` GMEM loads; As transposed so regM loads as LDS.128 | 18,237 |
| Kernel 9 | autotuned BM, BN, BK, TM, TN (e.g. BK = 16 on the A6000) | 19,721 |
| Kernel 10 | warptiling: explicit warp tile between block and thread (maps to tensor-core MMA later) | 21,779 |
- Pattern of the worklog: Kernels 3–5 reduce **bytes per FLOP** at each level of the hierarchy; Kernels 6–10 reduce **instructions per byte** and tune shapes. The 8 × 8 register tile survives unchanged to Kernel 10.

## 14. Final Project Design Spec Requirements (announced this week)
1. Concise summary of each planned kernel variant: data types, GPU memory used, architectural features and class techniques (naive, shared memory, phased tiling, privatization, coarsening, register tiling, tensor cores).
2. Tuning / optimization matrix: grid/block sizes, tile sizes per level (SMEM, register), register and shared-memory usage, other parameters (where coefficients live, L1/L2 use).
3. Baseline timing table (later scoped to the **T0 starter kernels**): CPU reference timings, host timer (`QueryPerformanceCounter` or `std::chrono::high_resolution_clock`) for several dataset sizes, CUDA Events for kernels.
4. Nsight Compute results for `conv_direct.cu` and `conv_im2col.cu`: the top NCU recommendations with estimated speedups (and, added in Week 9, comparison against the host / event timings). Start optimizing from NCU's highest-ranked fixes.
- In class, the instructor mapped the worklog onto the project roughly as: SMEM tiling ≈ T1, coarsening / register tiling ≈ T2–T3, tensor cores ≈ T4–T5. The project spec's official ladder is T1 tiled GEMM, T2 implicit GEMM, T3 register tiling ([[Final Project]]).

---

## 15. Takeaways
- **Thread coarsening**: more outputs per thread → each value loaded from shared memory feeds several FMAs.
- **Count the loads**: SMEM loads per FMA 2 → 1.125 → 0.25; GMEM loads per output K/16 → K/32 → K/64; FMAs unchanged.
- **Shapes decide intensity**: work ∝ tile area, traffic ∝ perimeter, at both the block (SMEM) and thread (register) level.
- **Registers are the budget**: 80 live floats per thread; `__launch_bounds__` + full unrolling (template constants) keep them in registers; lower occupancy is covered by ILP.
- **Verify with tools**: unrolling and load hoisting happen only with constant trip counts; check SASS, `ptxas -v` and NCU instead of trusting the source.
