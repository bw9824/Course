# Week 5 – Global Memory, DRAM Bursts & Coalesced Access

> **Lecture 5 (Tue Nov 3, 2026).** First of a two-lecture memory deep dive: DRAM, global memory, 32-byte sectors and coalescing, with Boehm's SGEMM Kernel 1 → 2 as the case study. HW4 (coalescing, corner turning) is built on it.
>
> **Logistics**
> - HW3 due **Fri 11/6, 11:59 PM**; HW4 due **Fri 11/13** (later extended to Sun 11/15) - **last homework** before the final project.
> - Late-day policy posted (weekend = 1 day). HW4 has extra credit (GPU transpose kernel).
> - 3-question pop quiz in class. Final project introduced in L6.

---

## 1. DRAM Basics
| Concept | Key point |
|---|---|
| **Cell (1T1C)** | 1 transistor + 1 capacitor; dense (GBs) but **destructive read** + needs **refresh** every ~32-64 ms |
| **Bank** | rows × columns; **ACTIVATE** loads a whole row (~1-2 KB) into the **row buffer** (sense amps) |
| READ/WRITE | selects a chunk of the open row and streams it as a **burst** |
| PRECHARGE | closes the row before another row of the same bank can open |
- Opening a row is **expensive**; reading more from an open row is **cheap**.
- Time to first byte: **row hit ≈ 1×**, row empty ≈ 2×, **row conflict ≈ 3×** (tRCD, CL, tRP each ~10-20 ns). Memory controllers reorder requests to favor row hits.
- **Bank-level parallelism**: GDDR6 chip = 2 channels × 16 banks; GPU hashes addresses across channels and banks → hundreds to thousands of banks busy at once.
- **Burst size = channel width × burst length = 32 B** on GDDR6 (16 bit × 16), GDDR6X, HBM2, HBM3.
- GDDR (chips on the board, narrow fast bus, cheaper) vs **HBM** (stacks on an interposer, very wide bus, best BW/energy, data-center GPUs).
- **Peak BW = bus width / 8 × data rate per pin**: A6000 384/8 × 16 GT/s = 768 GB/s; H100 5120/8 × ~5.2 = 3.35 TB/s. Good streaming kernels reach ~80-90%.

![EEP524_W5_dram_bank|700](HW/Picture/EEP524_W5_dram_bank.png)
*Cost of a row hit, row empty and row conflict*

## 2. Memory Hierarchy (Volta+)
| Level | Size | Latency |
|---|---|---|
| Registers | 256 KB / SM | ≈ 1 cycle |
| L1 / shared | 128-256 KB / SM | ≈ 30 cycles |
| L2 | 6 MB (V100) - 50 MB (H100); **T4: 4 MB** | ≈ 200 cycles |
| DRAM | 16-192 GB | ≈ 400-800 cycles |
- **Life of a load**: warp issues `LDG` → **coalescer** finds unique 32 B sectors → L1 lookup → miss → crossbar → **L2 slice** (address hash) → memory controller → DRAM burst → back to L2 → L1 → registers.
- Hundreds of cycles → hidden only with **many warps and many requests in flight**.

![EEP524_W5_memory_hierarchy|700](HW/Picture/EEP524_W5_memory_hierarchy.png)
*Each level down is bigger and slower*

## 3. Sectors and Coalescing
- If a warp touches **1 byte** of a sector, all **32 bytes** move. Caches tag 128 B lines but fill/evict each sector independently.

| Access | Sectors | Efficiency |
|---|---|---|
| `a[tid]` (aligned, consecutive) | **4** | **100%** |
| `a[tid + 1]` (offset by one) | 5 | 80% |
| `a[2*tid]` (stride 2) | 8 | 50% |
| `a[32*tid]` (walking a column) | 32 | 12.5% |
| broadcast (all read one word) / any permutation inside the same sectors | 1 / 4 | fully coalesced |
```
efficiency = bytes requested / (sectors × 32 B)        stride s: sectors = min(4s, 32)
```
- Wider per-thread types (`float2`, `float4`) are also 100% efficient if contiguous.
- **AoS vs SoA**: `pts[tid].x` with a 16 B struct → 16 sectors, 25% useful; SoA `xs[tid]` → 4 sectors, 100%. AoS is fine if each thread loads the whole struct as one `float4`.
- `cudaMalloc` aligns to ≥ 256 B; keep 2-D row pitch a multiple of 32 B (ideally 128 B) → `cudaMallocPitch`.
- **Judging rule**: an access is coalesced if the index has the form `A[(terms independent of threadIdx.x) + threadIdx.x]`.

![EEP524_W5_coalescing|700](HW/Picture/EEP524_W5_coalescing.png)
*Cost of one warp load = number of 32 B sectors touched*

## 4. Latency Hiding (Little's Law)
```
bytes in flight = bandwidth × latency
```
- A6000: 768 GB/s × 500 ns ≈ **384 KB** ≈ 12,000 sectors ≈ 3,000 warp loads ≈ **36 outstanding warp loads per SM**.
- Coalescing lowers bytes per request; more warps + independent loads per thread raise requests in flight → **need both**.

## 5. Caches and Stores
- **L1** (per SM): caches global loads (128 B lines, 32 B sectors), **not coherent** across SMs, holds no dirty global data → **stores go straight to L2**.
- **L2** (per GPU): all DRAM traffic passes through it; **write-back** (dirty sectors written on eviction), byte masks for partial writes.
- Stores coalesce like loads; scattered partial-sector writes can cost extra (read-modify-write with ECC).
- **Caches are not a substitute for coalescing**: they help reuse, but can't recover bandwidth wasted on mostly unused sectors.

## 6. MMULT Access Patterns
- `B[k*N + col]` (col contains `threadIdx.x`) → **coalesced**.
- `A[row*K + k]` (no `threadIdx.x`) → **not coalesced** by the rule (all lanes of a row read the same word).
- **Corner turning / transpose pattern**: load tiles from global into shared memory **coalesced**, then do the irregular (transposed) accesses in shared memory where coalescing doesn't matter. If M is stored column-major, use transposed indices into `s_M` in the USE phase. (HW4)

## 7. Case Study: SGEMM Kernel 1 → Kernel 2 (Boehm 2022, A6000, 4092²)
- Napkin math: 137 GFLOP, ≥ 268 MB traffic → 3.5 ms at peak compute vs 0.35 ms at peak BW → a good SGEMM is **compute-bound**.
- **Kernel 1**: `x = threadIdx.x` → **row** → consecutive lanes read A with stride K → **32 sectors/request**, B is a broadcast; per warp-iteration 33 sectors for 64 FLOPs; store also 32 sectors. → **309 GFLOP/s (1.3% of cuBLAS)**.
- **Kernel 2**: 1-D block of 1024, `cRow = … + threadIdx.x / 32`, `cCol = … + threadIdx.x % 32` → a warp = one **row** of C → A broadcast (1 sector), B 32 consecutive floats (4 sectors), C 4 sectors.
  - **Same SASS** - coalescing happens in hardware at run time; only the thread→element mapping changed.
  - ≈ 6.6× fewer transactions → **1,987 GFLOP/s (≈ 6.4×, 8.5% of cuBLAS)**.
  - N = 4092 → rows of B are 16,368 B (not a multiple of 32) → odd rows straddle 5 sectors (80%) → pad the leading dimension.
- Why only 8.5%? Each thread still streams a whole row of A and column of B → AI ≈ 0.5 FLOP/B. Next steps: SMEM tiles (K3, 2,980), 1-D/2-D blocktiling (K4/K5), vectorized loads (K6), autotuning, warptiling (K10, 21,779 vs cuBLAS 23,250).

## 8. Measuring Coalescing in Nsight Compute
```
ncu --metrics l1tex__t_requests_pipe_lsu_mem_global_op_ld.sum,\
l1tex__t_sectors_pipe_lsu_mem_global_op_ld.sum,dram__bytes_read.sum,\
dram__throughput.avg.pct_of_peak_sustained_elapsed,lts__t_sector_hit_rate.pct ./app
```
| Compute | Tells you | Good value |
|---|---|---|
| sectors / requests (global loads) | coalescing quality | **4** for 32 × 4 B; 32 = fully scattered |
| `dram__bytes_read/write` | real DRAM traffic | close to the data you truly need |
| `dram__throughput` % | distance to the BW roof | high for streaming kernels |
| L1 / L2 hit rates | reuse captured by caches | context-dependent |
- Memory Workload Analysis flags uncoalesced accesses ("only X of 32 bytes per sector used") and points to the source line.
- Demo: 4×2 example → 5,120 sectors / 2,048 requests = **2.5 sectors/request**.

---

## 9. Takeaways
- Memory is usually the **first bottleneck**: RTX A6000 has 38.7 TFLOP/s but only 768 GB/s → you need ≈ **50 FLOP/B** to keep the ALUs busy.
- DRAM always delivers data in **32-byte bursts**; NVIDIA caches use the same **32 B sector** (cache line = 128 B = 4 sectors).
- A warp's load is **one request**; its cost = **number of distinct sectors** the 32 addresses touch.
- **Coalesced** = 32 consecutive 4-byte words → 4 sectors, 100% useful. Rule: **map `threadIdx.x` to the contiguous (last) array index**.
- Coalescing fixes *how* bytes are fetched, not *how many times* → still need reuse (shared memory, registers).
- Keep rows aligned (pitch a multiple of 32 B, ideally 128 B), prefer **SoA**, use wide loads (`float4`).
- Coalescing is **necessary, not sufficient**: also keep enough bytes in flight (Little's law) and add reuse.
- Dev process: naive working kernel → apply one concept → **verify + profile** → repeat.
