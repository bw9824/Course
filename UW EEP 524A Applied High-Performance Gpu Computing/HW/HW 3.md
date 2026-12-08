> **Context.** HW3 (due Fri Nov 6, 2026, 11:59 PM) covers Week 4: occupancy limits, control divergence (analysis + measured in NCU), the general tiled MMULT for any matrix size, and tile-size / launch-configuration tuning on the NCU roofline.

---

## Problem 1
**Q:** An SM can hold up to 1536 threads and up to 4 blocks. Which block size gives the most threads in the SM? A. 128 B. 256 C. 512 D. 1024

**Ans: C. 512**

| Threads / block | Blocks that fit | Threads in SM | Limiter |
|---|---|---|---|
| 128 | 4 | 512 | block slots |
| 256 | 4 | 1,024 | block slots |
| **512** | **3** | **1,536** | thread slots (full) |
| 1024 | 1 | 1,024 | a 2nd block would need 2,048 threads |

## Problem 2
**Q:** Vector length 2000, one element per thread, block size 512. How many threads are in the grid? A. 2000 B. 2024 C. 2048 D. 2096

**Ans: C. 2048** → ceil(2000 / 512) = 4 blocks × 512 = 2,048 threads.

## Problem 3
**Q:** With the previous question, how many warps diverge because of the bounds check? A. 1 B. 2 C. 3 D. 6

**Ans: A. 1** → only the warp of threads 1984–2015 straddles i < 2000 (16 lanes work, 16 don't). The last warp (2016–2047) is entirely out of range → all lanes take the same path → **no divergence**.

## Problem 4
**Q:** A device allows 64 blocks and 2048 threads per SM. Which assignments are possible, and at what occupancy?

**Ans:** All five are possible.

| Assignment | Threads | Occupancy |
|---|---|---|
| A. 8 × 128 | 1,024 | 50% |
| B. 16 × 64 | 1,024 | 50% |
| C. 32 × 32 | 1,024 | 50% |
| D. 64 × 32 | 2,048 | **100%** |
| E. 32 × 64 | 2,048 | **100%** |

## Problem 5
**Q:** GPU limits: 2048 threads, 32 blocks and 65,536 registers per SM. Can each kernel reach full occupancy? If not, what limits it?

**Ans:**

| Kernel | Result | Reasoning |
|---|---|---|
| A. 128 threads/block, 30 regs | **100%** | 2048/128 = 16 blocks ≤ 32; 2048 × 30 = 61,440 ≤ 65,536 |
| B. 32 threads/block, 29 regs | **50%**, block limit | 2048 threads need 64 blocks, only 32 allowed → 1,024 threads |
| C. 256 threads/block, 34 regs | **87.5%**, register limit | 2048 × 34 = 69,632 > 65,536; 256 × 34 = 8,704 regs/block → 7 blocks → 1,792 threads |

## Analysis: Divergence of the N-Tile Loads
**Q:** As Lecture 4 did for the M tiles, compute the divergence of the N-tile loads (100 × 100 matrices, 16 × 16 tiles). How many warp-phases diverge for Type 1 and Type 2 blocks, and overall? When does the impact become minimal? How does tile size affect AI?

**Ans:** Grid 7 × 7 blocks, 8 warps per block (each warp = 2 tile rows), 7 phases.
- **Type 1** (42 blocks, not in the rightmost column): all lanes pass the column check. In the last phase only tile rows 0–3 are valid (rows 96–99), which are 2 **whole** warps → no divergence.
- **Type 2** (7 rightmost blocks): only tx = 0–3 load columns 96–99 → every warp diverges in phases 1–6 (7 × 8 × 6 = 336); in the last phase only the first 2 warps have valid rows (7 × 2 = 14) → **350**.

| Block type | Divergent / total warp-phases | % |
|---|---|---|
| Type 1 | 0 / 2,352 | 0% |
| Type 2 | 350 / 392 | 89.3% |
| **Total** | **350 / 2,744** | **12.76%** |

**Q1 – when is the impact minimal?** If the dimensions are multiples of TILE_WIDTH there is **no** divergence. Otherwise only edge tiles diverge, so the impact shrinks as matrices grow: ~1.6% of warp-phases for 1000 × 1000 with 16 × 16 tiles.

**Q2 – tile size vs AI:** per phase a thread loads 2 floats (8 B) and does TW multiply-adds (2·TW FLOPs) → **AI ≈ TW / 4**: 2 (TW = 8), 4 (16), 8 (32), vs 0.25 for the naive kernel. TW is capped at 32 by 1,024 threads per block, and shared memory / occupancy also limit it.

![EEP524_HW3_ntile_types|700](Picture/EEP524_HW3_ntile_types.png)
*Type 1 vs Type 2 blocks and the divergence count*

## Programming: Control Divergence Kernels
- `branchKernel`: plain if/else, one path an FMA loop, the other a `sqrtf` loop.
- `nestedBranchKernel`: a warp split into groups of 8, 4, 4 and 16 lanes (4 paths).
- **mode 0** keys the branch on the **warp index** (no divergence); **mode 1** on the **thread index** (lanes split). Each mode sends the same number of threads down each path; every branch writes to global memory so the compiler can't remove it.
- 4,194,304 threads = 16,384 blocks × 256 (~102 waves on 40 SMs), 64 loop iterations per path.

| Metric (NCU) | Single, no div | Single, div | Nested, no div | Nested, div |
|---|---|---|---|---|
| Duration (µs) | 343.97 | 606.14 (+76%) | 472.29 | 1,380.45 (+192%) |
| Achieved occupancy (%) | 78.21 | 94.64 | 74.33 | 96.63 |
| **Avg. active threads / warp** | 32.00 | **16.32** | 32.00 | **9.64** |
| Avg. not-predicated-off threads / warp | 31.63 | 16.14 | 31.68 | 9.55 |
| Divergent branch targets | 0 | 131,072 | 0 | 393,216 |
| Compute (SM) throughput (%) | 73.71 | 82.01 | 72.04 | 78.72 |
| Executed instructions | 63.1 M | 123.7 M | 81.5 M | 270.4 M |

**Q:** How do the NCU metrics show divergence?
**Ans:**
- **Occupancy does not show it**: theoretical occupancy is 100% in every run, and achieved occupancy is actually *higher* with divergence (divergent warps stay resident longer while doing less useful work).
- **Warp State Statistics** show it clearly: active threads per warp 32 → 16.32 (single) and → 9.64 (nested); not-predicated-off threads fall the same way. Source counters report divergent branch targets (0 in the baselines).
- Speed of Light / instructions: duration +76% / +192%, warp instructions +96% / +232% (warps issue every path). SM throughput rises (73.7 → 82.0%) while memory throughput drops (36.9 → 20.3%): busier, not more useful.

## Programming: MMULT Variants
- CPU reference: serial i-k-j loop with double accumulation. v0 naive: one thread per output, all global memory.
- Tiled kernel for any shape (P: J × L, M: J × K, N: K × L) and tile sizes that don't divide the dimensions:
```cuda
__global__ void mmultTiled(const float* M, const float* N, float* P, int J, int K, int L) {
    __shared__ float ds_M[TW][TW];
    __shared__ float ds_N[TW][TW];
    int tx = threadIdx.x, ty = threadIdx.y;
    int Row = blockIdx.y * TW + ty, Col = blockIdx.x * TW + tx;
    float Pvalue = 0.0f;
    for (int p = 0; p < (K + TW - 1) / TW; ++p) {
        int mCol = p * TW + tx, nRow = p * TW + ty;
        ds_M[ty][tx] = (Row < J && mCol < K) ? M[Row * K + mCol] : 0.0f;   // zero-fill outside
        ds_N[ty][tx] = (nRow < K && Col < L) ? N[nRow * L + Col] : 0.0f;
        __syncthreads();                       // barriers stay OUTSIDE the bounds checks
        for (int i = 0; i < TW; ++i) Pvalue += ds_M[ty][i] * ds_N[i][tx];
        __syncthreads();
    }
    if (Row < J && Col < L) P[Row * L + Col] = Pvalue;    // only valid threads store
}
```
**Q:** Maximum single-element absolute error fraction |Pcpu − Pgpu| / Pcpu?

| P size, K | CPU vs naive | CPU vs tiled | naive vs tiled |
|---|---|---|---|
| 100 × 100, k = 100 | 5.50e-7 | 5.50e-7 | 0 |
| 1000 × 1000, k = 1000 | 2.02e-6 | 2.02e-6 | 0 |
| 2000 × 3000, k = 2500 | 4.04e-6 | 4.04e-6 | 0 |
- All pass at tolerance 1e-3; error grows with K (longer sums); the two GPU kernels match exactly.

## Programming: TILE_WIDTH and Block-Size Sweep
Registers (52 naive, 37–42 tiled) never limit occupancy on the T4 (limit for full occupancy = 64).

| Block (TW) | Threads / warps | Blocks / SM | Limiter | Theor. occupancy | Theor. AI |
|---|---|---|---|---|---|
| 8 × 8 | 64 / 2 | 16 | block slots | 100% | 2 |
| 12 × 12 | 144 / 5 (4.5 used) | 6 | warp slots | 93.75% | 3 |
| 16 × 16 | 256 / 8 | 4 | threads | 100% | 4 |
| 32 × 32 | 1024 / 32 | 1 | threads | 100% | 8 |

P 2000 × 3000, k = 2500 (ms):
| Kernel | Block | Duration | GFLOP/s | AI | Achieved occ. % |
|---|---|---|---|---|---|
| naive | 8 × 8 | 107.28 | 280 | 1.11 | ≈ 100 |
| naive | 16 × 16 | 56.50 | 531 | 4.21 | 99.3 |
| naive | 32 × 32 | 41.22 | 728 | 9.78 | 98.9 |
| tiled | 8 × 8 | 61.29 | 489 | 2.11 | ≈ 100 |
| tiled | 16 × 16 | 33.46 | 897 | 4.34 | 99.8 |
| **tiled** | **32 × 32** | **30.73** | **976** | **9.95** | 100.0 |
- P 1000 × 1000: tiled 32 × 32 fastest (2.091 ms, 956 GFLOP/s). P 100 × 100: tiled 16 × 16 fastest (6.98 µs); tiled 32 × 32 slowest (11.07 µs) despite 99.5% occupancy.
- NCU draws the roofs from the measured SM clock (1.09–1.48 GHz on this VM) → FP32 peak 5.3–7.6 TFLOP/s, DRAM ~321–340 GB/s, ridge 16–24 FLOP/B.

**Q:** Which configurations are best (AI, throughput, duration, occupancy)? Is anything compute-bound?
**Ans:**
- Highest AI: tiled 32 × 32 (100² and 2000 × 3000); naive 8 × 8 at 1000² (an L2 effect).
- Highest useful throughput and fastest: tiled 16 × 16 (100²), **tiled 32 × 32** (1000², 2000 × 3000; 1.34× the best naive). SM % is highest for naive kernels, which are busier with more instructions, not more useful.
- Highest occupancy: tiled 32 × 32 everywhere (99.5–100%).
- **Nothing is compute-bound.** A few 1000² runs sit right of the ridge because of high L2 hit rates; the largest case stays below the ridge (976 GFLOP/s at 9.95 FLOP/B); the 8 × 8 kernels there reach 72–76% DRAM throughput.

**Q:** Do results vary with matrix size?
**Ans:** Yes. At 100² the grid is under one wave (7–11 µs for everything; 24–31% achieved occupancy for 8²–16² blocks); tiled 32 × 32 has only 16 blocks for 40 SMs and padding doubles the arithmetic. At 1000², L2 hit rates of 78–98% inflate the measured DRAM AI. At 2000 × 3000, tiled 32 × 32 moves ~3.1 GB from DRAM vs ~27 GB for naive 8 × 8. The 12 × 12 block wastes half of its fifth warp.

## Programming: `--fmad=false`
Tiled 32 × 32, P 2000 × 3000:

| Metric | fmad = true | fmad = false | Change |
|---|---|---|---|
| Duration (ms) | 30.73 | 30.84 | +0.3% |
| AI (FLOP/B) | 9.95 | 9.94 | ≈ 0 |
| SM throughput % | 72.5 | 71.2 | −1.3 pt |
| Executed instructions | 1.459 G | 1.938 G | **+33%** |

**Q:** Did performance change, and how does splitting FMA affect AI?
**Ans:** Only slightly (976 → 973 GFLOP/s): the kernel is limited by memory, not by issue slots. **AI does not change**: an FFMA counts as 2 FLOPs, the same as a separate MUL + ADD, and DRAM traffic is unchanged. Only instructions per byte rise.

## Additional Questions
**Q:** Would transposing N (so both inputs are row-major in the reduction direction) be worth it?
**Ans:** No. N is already read coalesced (neighbouring threads → neighbouring columns) and M is a broadcast per warp. After a transpose the naive kernel would read N with stride K (uncoalesced), the tiled loads are already coalesced, and the transpose itself costs an extra pass (8·K·L bytes) and a second buffer.

**Q:** Does TILE_WIDTH = 32 (1,024 threads per block) guarantee the highest occupancy?
**Ans:** No. 8 × 8 and 16 × 16 blocks also fill all 32 warp slots with several resident blocks. And occupancy ≠ speed: at 100², tiled 32 × 32 reached 99.5% occupancy in 11.07 µs, while tiled 16 × 16 took 6.98 µs at 30.9%.
