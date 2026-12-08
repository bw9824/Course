# Week 4 – Occupancy, General Tiled MMULT, Warp Scheduling & Divergence, Nsight Compute

> **Lecture 4 (Tue Oct 27, 2026).** Occupancy (what limits active warps per SM), tiled MMULT for arbitrary sizes, warp scheduling and control divergence, and the Nsight Compute GUI. HW3 practices all four.
>
> **Logistics**
> - HW2 due 10/27; **HW3 due Fri 11/6, 11:59 PM** (homeworks moving to Fridays).
> - **7 late days**; a weekend (Sat+Sun) counts as **1**. Not usable for the final project presentation or final report. Each unused day = **+0.5 pt** extra credit.
> - **Pop quizzes**: 3 questions, ~10 min, extra credit only (up to 2 pts each). Base grade = 4 homeworks + final project.

---

## 1. Occupancy and SM Resources
```
Occupancy = active warps assigned to SM / max warps per SM
```
SM resources that can limit it: **registers**, **shared memory**, **thread-block slots**, **thread/warp slots**, **barriers**. Usually only **one** is the actual limiter.

- Each SM = **4 sub-partitions (SMSP / SP)**, each with its own warp scheduler, register file and pipes (FP32/INT32, tensor core, FP64, SFU).
- A whole **block → one SM** (shared memory is per SM). Its warps are dealt **round-robin** to the 4 SMSPs and **stay there** for life.
- A warp only gets a slot when **all** its resources (registers, smem) are available. Each slot holds the full warp context → **1-cycle warp switch**.
- T4 has only **16 FP32 lanes per SMSP** → a 32-thread warp instruction takes **2 cycles**.

| | Hopper GH100 | Turing T4 |
|---|---|---|
| Compute capability | 9.0 | 7.5 |
| FP32 cores / SM | 128 | 64 |
| SMSP / SM | 4 | 4 |
| Blocks / SM | 32 | **16** |
| Warps / SM | 64 | **32** (8 per SMSP) |
| Threads / SM | 2048 | **1024** |
| Threads / block | 1024 | 1024 |
| Registers / SM | 65,536 | 65,536 |
| Registers / thread (max) | 255 | 255 |
| Shared memory / SM | 228 KB | 64 KB |

![EEP524_W4_occupancy|700](HW/Picture/EEP524_W4_occupancy.png)
*Occupancy = the minimum over the per-SM resource limits*

## 2. Launch Configuration: Rules of Thumb
- Match grid/block **dimensionality** to the problem (1D data → 1D grid, images → 2D, volumes → 3D).
- **≥ 128 threads per block** → at least one warp per SMSP.
- Block size a **multiple of 32**, preferably a power of 2.
- Start from the naive version, **profile**, then iterate.

**Worked examples (T4: 1024 threads, 16 blocks, 32 warps per SM)**
| Case | Result |
|---|---|
| A. 1024 / 512 / 256 / 128 / 64 threads per block | 1 / 2 / 4 / 8 / 16 blocks → **100%** |
| A. 32 threads per block | capped at **16 blocks** → 512 threads → **50%** |
| B. 10×10 = 100 threads | 3 full warps + 1 warp with 4 threads = **4 warps/block** |
| C. 768 threads | 1 block, 24 warps → **75%** |
| D. Registers for full occupancy | 65,536 / 1024 = **64 regs/thread** |
| D. 128 regs/thread | 512 threads → **50%** |
| D. 300 regs/thread | > 255 max → **register spilling** to "local memory" (actually in global DRAM) → very slow |

> 💡 Case B: in class it was "10 blocks = 1000 threads". But 10 × 4 warps = 40 > 32 warp slots, so the warp limit gives **8 blocks** (32 warps, only 800 useful threads). Same idea as the calculator demo: 300 threads → 10 warps/block → 3 blocks → 30 warps = "960 active threads" (94%), limited by block size.

**Tools**
- **NCU Occupancy Calculator** (replaces the old Excel sheet): Start Activity → Occupancy Calculator → pick CC → sliders for threads/block, registers/thread, smem/block → shows active warps and the **limiter**; graph view shows occupancy vs each parameter.
- Register usage: `cuobjdump -res-usage app.exe`, or nvcc `-Xptxas -v` / `--resource-usage` (shows registers, smem, spilled "local" bytes, constant memory).

## 3. Tiled MMULT for Arbitrary Sizes
Previous tiled kernel only worked for square matrices with `Width % TILE_WIDTH == 0`. Padding the matrices works but wastes memory and transfer time.

**What goes wrong (3×3 matrices, 2×2 tiles)**
- **M tile**, phase 1, block (0,0): threads read past the end of a row → because of row-major layout they silently read the **next row** (wrong values, no crash).
- **N tile**: threads read past the end of the array → **true out-of-bounds** access.
- Two problem cases:
  1. Threads with **no valid P element** must still help **load** tiles (e.g. block (1,1) thread (1,0) → P[3,2] doesn't exist, but it loads N[1,2]).
  2. Threads with a **valid P element** may try to load **non-existent** inputs (block (0,0) thread (1,0) loads N[3,0]).

**Solution: load 0 when outside the valid range** — a 0 adds nothing to the inner product.
| Stage | Test |
|---|---|
| Load M: `M[Row][p*TW + tx]` | `Row < M_HEIGHT && p*TW + tx < M_WIDTH` |
| Load N: `N[p*TW + ty][Col]` | `p*TW + ty < N_HEIGHT && Col < N_WIDTH` |
| Use / store P | `Row < P_HEIGHT && Col < P_WIDTH` |

```cuda
for (int p = 0; p < (Width - 1) / TILE_WIDTH + 1; ++p) {
    if (Row < Width && p*TILE_WIDTH + tx < Width)
        ds_M[ty][tx] = M[Row*Width + p*TILE_WIDTH + tx];
    else
        ds_M[ty][tx] = 0.0f;
    if (p*TILE_WIDTH + ty < Width && Col < Width)
        ds_N[ty][tx] = N[(p*TILE_WIDTH + ty)*Width + Col];
    else
        ds_N[ty][tx] = 0.0f;
    __syncthreads();

    if (Row < Width && Col < Width)            // optional: skip useless work
        for (int i = 0; i < TILE_WIDTH; ++i)
            Pvalue += ds_M[ty][i] * ds_N[i][tx];
    __syncthreads();                           // OUTSIDE the if → no deadlock
}
if (Row < Width && Col < Width)
    P[Row*Width + Col] = Pvalue;                // never write invalid outputs
```
- ⚠️ A `__syncthreads()` inside a divergent `if` → threads that skip it never arrive → **deadlock**.
- **Rectangular** P = M·N with M: J×K, N: K×L, P: J×L. Replace `Width` by **J** (rows of M/P), **K** (inner dimension: cols of M, rows of N), **L** (cols of N/P). Number of phases = `ceil(K / TILE_WIDTH)`. Tile stays square; TILE_WIDTH is a tuning knob. (HW3 implements this.)

## 4. Warp Scheduling
**Launch → SMs → warps**
- `kernel<<<256, 256>>>` = 65,536 threads. The **work distributor** places blocks on SMs while resources allow; blocks run in **any order** and stay on their SM until done.
- A 256-thread block = 8 warps → W0, W4 on SMSP0; W1, W5 on SMSP1; …

**Inside an SMSP**
- **Warp pool** (8 slots on T4, 16 on Hopper/Ada). Each cycle the scheduler **issues at most one** instruction from one **eligible** warp.
- Eligible = next instruction fetched & decoded, operands ready, target pipe can accept it.
- States: *eligible* → *selected* (issues) → *stalled* (waiting) → eligible …; or *not selected* (ready but lost the pick); finally *exited* → slot freed.

| Stall reason | Waiting for | Typical fix |
|---|---|---|
| Long scoreboard | global/local memory data | coalescing, reuse via shared memory |
| Wait | fixed-latency result (FMA→FMA) | more independent instructions (ILP) |
| Short scoreboard | shared memory / SFU result | avoid bank conflicts |
| Barrier | other warps at `__syncthreads()` | balance work between warps |
| Math pipe throttle | busy execution unit | usually fine: compute-bound |
| MIO / LG throttle | full memory-instruction queue | fewer, wider accesses |
| No instruction | instruction fetch | avoid code bloat |

**Latency hiding (Little's law per scheduler)**
```
active warps = issue rate × cycles per issued instruction
```
- 1 warp, 4-cycle dependency → issue slot used 25%; 4 warps → 100%.
- Global memory = **400–600 cycles** → need many warps **plus** ILP (independent instructions after a non-blocking load).
- Real kernel: 40 cycles/instr with 16 warp slots → best issue rate 16/40 = 0.4.

**Reading NCU Scheduler / Warp State Statistics**
- Issue rate (issued warp per scheduler) high (≈0.8+) → scheduler busy → look at pipe/memory throughput, not stalls.
- Low → compare active vs theoretical warps (occupancy limit?), then find the top stall reason and locate it in the Source view.
- `ncu --section SchedulerStats --section WarpStateStats ./app`

**Waves**
- Wave = one full set of blocks resident on the whole GPU. Big grids run in many waves; freed slots are refilled at once.
- Blocks/SM = min(warp slots ÷ warps/block, block slots, regs ÷ regs/block, smem ÷ smem/block).
- The last partial wave (**tail**) hurts when there are **few waves**: A100 example — 13 waves → 97% efficient; 2 waves → only **59%**. More waves → tail becomes negligible (same idea as Gustafson).

## 5. Warps in Multi-Dimensional Blocks
- Block is **linearized row-major** (x fastest, then y, then z), then cut into warps of 32 consecutive threads. A 16×16 block → each warp = **2 rows**.
- Partition scheme is consistent across devices, but warp size could change.
- **Never rely on execution order** within/between warps → use `__syncthreads()` or `__syncwarp()`.

## 6. SIMT and Control Divergence
- One control unit per SMSP drives all lanes → all 32 threads execute the **same instruction**. Efficient only if all threads take the same `if` decision and the same loop trip count.
- Implemented with **predicate / active-mask bits** per instruction: every lane executes, results of inactive lanes are **discarded**.
- **Divergence**: different paths are **serialized** (path A with some lanes masked, then path B), then the warp **reconverges**. N paths ≈ N× time. Nested branches → more paths.

| Example | Divergent? | Why |
|---|---|---|
| `if (threadIdx.x > 10)` | **Yes** | threads 0–10 vs 11–31 in warp 0 split |
| `if (blockIdx.x > 2)` | No | decision granularity = whole block → all warps uniform |
| `for (i < counts[tid])` | **Yes** (loop-induced) | lanes finish at different iterations; the longest lane sets the time |

![EEP524_W4_divergence|700](HW/Picture/EEP524_W4_divergence.png)
*Divergent lanes in one warp run both paths one after the other*

## 7. MMULT Divergence Analysis (M tiles)
Setup: 100×100 matrices, TILE_WIDTH = 16 → 8 warps per block, **7 phases** (ceil(100/16)), **7×7 = 49 blocks**.

| | Blocks | Warp-phases | Divergent | Why |
|---|---|---|---|---|
| **Type 1** (rows valid) | 42 (6×7) | 336 warps × 7 = 2,352 | **336** | only last phase: cols 96–111 → `tx` 0–3 valid, every warp spans tx 0–15 |
| **Type 2** (bottom row of blocks) | 7 | 56 warps × 7 = 392 | **14** | rows 96–99 valid → only warps 0–1 (ty 0–3); warps 2–7 always fully outside → uniform; diverge only in last phase |
| **Total** | 49 | 2,744 | **350 → 12.76%** | upper bound on impact |

- Real impact is smaller: divergent warps still do mostly useful work.
- For 1000×1000 the edge fraction drops by ~an order of magnitude → negligible. Boundary checks are cheap insurance; "lots of `if`s" ≠ "lots of divergence".
- N-tile analysis = **HW3**. Patterns with inherent divergence (e.g. reduction) come in Lectures 6–10.

## 8. Nsight Compute (NCU)
- **How it works**: an **injection layer** sits between CUDA runtime and driver, reads GPU **hardware counters**, and **replays** each kernel many passes (e.g. 45) — restoring memory, flushing caches, locking clocks between passes → reproducible results.
- Hierarchy: **sets** (`ncu --list-sets`: basic 229, detailed 1150, full 9059, roofline 6783 metrics) → **sections** (`--list-sections`: Speed of Light, Roofline, Occupancy, Compute/Memory Workload, Scheduler/Warp State/Instruction/Launch Stats, Source Counters) → **metrics**.
- **Setup**: run NCU **as Administrator**; build **Release**, with `-lineinfo` (source correlation) and `-Xptxas -v`; no `printf`s. Start Activity → Profile → app + command-line args → output file (`name_%i` auto-numbers) → metric set (e.g. full) → Launch. Skip the warm-up launch if there is one.
- **Pages**: *Summary* (start here — rule-based hints with estimated speedup), *Details*, *Source* (CUDA ↔ SASS/PTX side by side), *Session*, *Raw* (all counters).
- **GPU Speed of Light**: compute and memory throughput (% of peak), roofline charts (FP64/FP32/FP16; DRAM/L2/L1 ceilings; shows the ridge AI, e.g. 36.28 FLOP/B).
- **Baselines**: Add Baseline on kernel A → other kernels show **% change** vs A; several baselines allowed (renameable). "Higher/lower" ≠ "better" — know why a metric moved.

**Demo 1: loop divergence (`one-lane` pattern)** — lane 0 loops 32×, other lanes once (FMA in loop, 10 registers).
- Summary flagged **thread divergence**: avg ~**6 active threads per warp**, **5.6** not predicated off (vs 32 ideal).
- Raw metric: `smsp__thread_inst_executed_per_inst_executed` ≈ 6; divergent-branch counters match the hand-calculated value.

**Demo 2: matrix transpose variants**
- Naive: **uncoalesced global stores** (NCU estimated ~76% speedup available).
- Coalesced (shared memory): compute throughput +236%, faster — but **shared-memory bank conflicts** (~4M).
- No-bank-conflict version: conflicts → 0, much faster. (Coalescing → L5, bank conflicts → L7.)
- SASS view: `S2R` reads special registers (`SR_CTAID` = blockIdx, `SR_TID` = threadIdx), `IMAD` computes the global index, `LDG` loads global memory.

> 💡 For HW3: divergence shows up as lower **Avg. Active Threads / Not-Predicated-Off Threads per Warp** (Warp State Stats) and `smsp__thread_inst_executed_per_inst_executed` < 32; compare runs with/without divergence using **baselines**.

---

## 9. Takeaways
- **Occupancy** = active warps on an SM / max warps per SM. It is the **minimum** over four limiters: **warp slots, block slots, registers, shared memory**. Compute it, don't guess it.
- Two keys to GPU performance: (1) **lots of eligible warps** to hide latency (high occupancy, low divergence); (2) **efficient use of the memory hierarchy** (Lecture 5+).
- Tiled MMULT generalized to **any rectangular size**: test bounds when **loading** (write 0 if outside) and separately when **storing** P. `__syncthreads()` must stay **outside** the `if`.
- **Control divergence**: threads of one warp take different paths → paths run **one after another** with inactive lanes masked off. Caused by conditions on `threadIdx`, not on `blockIdx`.
- Boundary-check divergence in MMULT is an **edge effect**: ~12.8% of warp-phases for 100×100, much less for big matrices → never skip the checks.
- **Nsight Compute (NCU) GUI**: Summary (auto-detected problems) → Details (Speed of Light, roofline, occupancy, warp stats) → Source (SASS per line). **Baselines** compare kernels side by side.
