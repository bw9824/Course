> **Context.** HW4 (due Fri Nov 13, 2026, extended to Sun Nov 15, 11:59 PM; the last homework) covers Week 4–6: divergence counting, coalescing rules, the NCU Memory Workload Analysis of naive vs tiled MMULT, and the **corner-turning** kernel (coalesced loads of a column-major M). Extra credit: a GPU transpose kernel.

---

## Problem 1
**Q:** Tiled MMULT that handles boundaries only on the right and bottom edges, 32 × 32 tiles, 1000 × 1000 matrices. Within each block, what is the maximum number of warps that diverge while loading M tiles? a. 32 b. 24 c. 16 d. 8

**Ans: a. 32** → 1000 = 31 × 32 + 8, so in the last phase only lanes 0–7 of each valid row load an M element. Each warp = one tile row; a block above the bottom edge has 32 valid rows → **all 32 warps diverge** (a bottom-edge block only 8).

## Problem 2
**Q:** `PictureKernel` on a 600 × 800 image (m = 600 rows, n = 800 columns) with 16 × 16 blocks. How many warps are generated? (A) 37·16 (B) 38·8·50 (C) 38·50 (D) 38·50·2

**Ans: (B) 38 × 8 × 50** → grid = ceil(800/16) = 50 block columns × ceil(600/16) = 38 block rows; 256 threads = **8 warps** per block.

## Problem 3
**Q:** In Question 2, how many warps diverge? a. 37 + 50·8 b. 0 c. 38·16 d. 50

**Ans: b. 0** → 800 columns divide evenly by 16. The last block row has 8 valid pixel rows; each warp covers **2 rows**, so its first 4 warps are fully in bounds and the last 4 fully out → no warp splits.

## Problem 4
**Q:** Same kernel on an 800 × 600 picture (600 columns, 800 rows). How many warps diverge? a. 50·8 b. 37 + 50·8 c. 38·16 d. 0

**Ans: a. 50 × 8** → 600 / 16 = 37.5: in the rightmost block column only 8 of 16 lanes per row are valid, and each warp spans 2 rows → all 8 warps of each of the 50 right-edge blocks diverge. 800 rows divide evenly.

## Problem 5
**Q:** 799 × 600 picture (600 columns, 799 rows). How many warps diverge? a. (37+50)·8 b. 50·8 c. 37 + 50·8 d. 0

**Ans: c. 37 + 50 × 8** → the right column still gives 400. The bottom block row covers rows 784–799 and only row 799 is out; the last warp spans rows 798–799 → one divergent warp per bottom block. The corner block is already counted → **37** more.

## Problem 6
**Q:** Naive MatrixMulKernel, 16 × 16 blocks, 1000 × 1000 matrix. How many warps diverge? a. 1,000 b. 508 c. 1,008 d. 500

**Ans: d. 500** → grid 63 × 63 (1000 = 62 × 16 + 8). Right-column blocks above the corner: only 8 valid columns → all 8 warps diverge (62 × 8 = 496). Corner block: only 8 valid rows → 4 warps diverge, 4 fully out. Other bottom blocks: whole warps in or out. **62 × 8 + 4 = 500.**

## Problem 7
**Q:** SM limit 1,536 threads and 8 blocks. Which block size gives the most threads? a. 64 b. 512 c. 128 d. 1,024

**Ans: b. 512** → 3 × 512 = 1,536 (full). 64 and 128 are capped by 8 blocks (512 / 1,024 threads); only one 1,024-thread block fits.

## Problem 8
**Q:** Each thread computes two elements; which initialization gives correct, **coalesced** access for the first element in `if (i<n) C[i] = A[i] + B[i];`?
(A) `i=(blockIdx.x*blockDim.x)*2 + threadIdx;` (B) `i=(blockIdx.x*blockDim.x + threadIdx.x)*2;` (C) `i=(threadIdx.x*blockDim.x)*2 + blockIdx.x;` (D) `i=(threadIdx.x*blockDim.x + blockIdx.x)*2;`

**Ans: (A)** (the printed option is missing `.x` after `threadIdx`) → a block covers 2·blockDim.x elements and adjacent threads start at **adjacent** indices. (B) is correct but stride-2, so not coalesced.

## Problem 9
**Q:** Continuing Q8, which statement processes the second element?

**Ans: (D)** `if (i + blockDim.x < n) C[i + blockDim.x] = A[i + blockDim.x] + B[i + blockDim.x];` → second half of the block's segment, adjacent threads still adjacent; the bounds check must use the same index.

## Problem 10
**Q:** For the naive MatrixMulKernel, using the Lecture 5 coalescing criterion, which is true?

**Ans: (D)** `M[Row*Width+k]` is **not** coalesced; `N[k*Width+Col]` and `P[Row*Width+Col]` both are.
- Rule: an access is coalesced if its index = (terms independent of threadIdx.x) + threadIdx.x. Col contains threadIdx.x → adjacent threads read adjacent columns.
- M's index has no threadIdx.x term: lanes of the same row read the **same** address (a broadcast), so it does not count as coalesced under this criterion.

## Programming: Memory Access Patterns (256 × 256, NCU)
Naive (v0) and tiled (v1), TILE_WIDTH = block = 8 × 8, 16 × 16, 32 × 32. Release x64, no printf.

| Kernel | Block | Duration (µs) | Requests | Sectors | **Sectors / req** | L1 hit % | L2 read hit % | DRAM read (KB) | Shared ld wavefronts |
|---|---|---|---|---|---|---|---|---|---|
| naive | 8 × 8 | 89.18 | 1,048,576 | 2,621,353 | 2.50 | 83.0 | 96.5 | 954 | 0 |
| naive | 16 × 16 | 61.57 | 1,048,576 | 2,097,150 | 2.00 | 91.3 | 93.5 | 986 | 0 |
| naive | 32 × 32 | 52.00 | 1,048,576 | 2,621,440 | 2.50 | 95.0 | 89.8 | 897 | 0 |
| tiled | 8 × 8 | 57.73 | 131,072 | 522,462 | 3.99 | 35.1 | 98.5 | 996 | 786,432 |
| tiled | 16 × 16 | 40.29 | 65,536 | 261,580 | 3.99 | 30.2 | 92.0 | 973 | 786,432 |
| tiled | 32 × 32 | 42.27 | 32,768 | 131,072 | 4.00 | 1.0 | 88.1 | 727 | 786,432 |
- Use `lts__t_sector_op_read_hit_rate` for the L2 read hit rate; the overall `lts__t_sector_hit_rate` also counts writes and showed 101.2% for naive 8 × 8. No shared-memory bank conflicts in any kernel.

**Q:** How does block size relate to warp access patterns, coalescing and shared-memory use?
**Ans:**
- A warp covers 4 rows × 8 columns (8 × 8 block), 2 × 16 (16 × 16) or 1 row (32 × 32).
- **Naive**: M needs one sector per row in the warp (broadcast per row), N one sector per 8 columns → expected 2.5 / 2.0 / 2.5 sectors per request, exactly as measured. Only the 32 × 32 N access is a full 128 B line.
- **Tiled**: a warp reads 4 segments of 8 floats, 2 of 16, or 1 of 32 → all sector-aligned → **4 sectors per request**, every fetched byte used.

**Bytes per thread** (requested from code; measured = NCU totals ÷ 65,536 threads):

| Kernel | Block | Global requested | Shared read | L1 sectors | L2 → L1 | DRAM read |
|---|---|---|---|---|---|---|
| naive | 8 × 8 | 2048 | 0 | 1280 | 212 | 14.6 |
| naive | 16 × 16 | 2048 | 0 | 1024 | 88 | 15.0 |
| naive | 32 × 32 | 2048 | 0 | 1280 | 64 | 13.7 |
| tiled | 8 × 8 | 256 | 2048 | 255 | 166 | 15.2 |
| tiled | 16 × 16 | 128 | 2048 | 128 | 89 | 14.9 |
| tiled | 32 × 32 | 64 | 2048 | 64 | 63 | 11.1 |
- Naive requests 2 × 256 × 4 = 2048 B per thread, but L1 hits cut L2 traffic to 64–212 B and DRAM to ~14 B. Tiled requests 2 × (256/TW) × 4 = 256 / 128 / 64 B and reads 2048 B from shared memory; its L1 sectors ≈ requested bytes (fully coalesced, little L1 reuse). The 768 KiB working set fits in L2, so DRAM traffic is similar for both.

**Q:** Any discrepancies? Do the Lecture 5 "complicating factors" explain them?
**Ans:**
- DRAM reads (0.7–1.0 MB) exceed the 512 KiB of input: NCU's default `--cache-control all` flushes caches before each kernel, so inputs come from DRAM; extra reads likely come from DRAM access granularity.
- DRAM writes (0–17 KB) are far below the 256 KiB output: the **write-back L2** still holds P when the kernel ends.
- Caches hide uncoalesced access in the byte counts but don't fix it: NCU reports naive 16 × 16 uses only **18 of 32 bytes per sector**.

## Programming: Corner Turning (MMULTv1b) and Transpose (Extra Credit)
- **Transpose kernel**: 32 × 32 tiles through `tile[TDIM][TDIM + 1]` (padded) → coalesced reads and writes, 4 sectors/request, 0 bank conflicts, 3.1–4.2 µs. Mt stays on the GPU for v1b (no host round trip).
- **v1b**: M stored column-major (Mt); adjacent lanes load adjacent rows of the same M column; the shared tile is stored `[k][row]` and read transposed in the USE phase.
```cuda
template <int TW>
__global__ void mmultCornerTurn(const float* Mt, const float* N, float* P, int W) {
    __shared__ float ds_M[TW][TW];   // indexed [k][row]
    __shared__ float ds_N[TW][TW];
    int tx = threadIdx.x, ty = threadIdx.y;
    int rowBase = blockIdx.y * TW, Row = rowBase + ty, Col = blockIdx.x * TW + tx;
    float Pvalue = 0.0f;
    for (int p = 0; p < W / TW; ++p) {
        ds_M[ty][tx] = Mt[(p * TW + ty) * W + rowBase + tx];   // coalesced: tx along the M column
        ds_N[ty][tx] = N[(p * TW + ty) * W + Col];
        __syncthreads();
        for (int i = 0; i < TW; ++i) Pvalue += ds_M[i][ty] * ds_N[i][tx];   // transposed read
        __syncthreads();
    }
    P[Row * W + Col] = Pvalue;
}
```
- Verification (pass if |cpu − gpu| ≤ max(1e-6, 1e-5 · max(|cpu|, |gpu|))): CPU vs v0 / v1 / v1b all max abs 7.63e-5, max rel 1.08e-6; v1 vs v1b identical; 0 failing elements for every block size.
- Round trip (`QueryPerformanceCounter`, copy in → transpose → v1b → copy out, mean of 10): 0.638–0.682 ms.

| Block | v1 (µs) | v1b (µs) | Transpose (µs) | Sectors/req v1 / v1b | Shared ld inst v1 / v1b |
|---|---|---|---|---|---|
| 8 × 8 | 57.73 | 67.94 | 4.22 | 3.99 / 3.98 | 655,360 / 1,048,576 |
| 16 × 16 | 40.29 | 50.34 | 3.30 | 3.99 / 3.99 | 655,360 / 1,048,576 |
| 32 × 32 | 42.27 | 52.22 | 3.14 | 4.00 / 4.00 | 655,360 / 1,048,576 |

**Analysis:** both v1 and v1b use ~4 sectors per request, because v1 already reads **row-major** M coalesced; corner turning only pays off when M is actually stored column-major. v1b is 18–25% slower and issues **60% more shared-load instructions** (0 bank conflicts): `ds_M[ty][i]` in v1 is contiguous → 4 floats per 128-bit load (1.25·TW loads per phase), while `ds_M[i][ty]` in v1b is strided by TW → one load per element (2·TW per phase).

> 💡 Lesson: coalescing is about the layout **in global memory**. Moving the irregular (transposed) access into shared memory is free of DRAM cost but not of instruction cost.

![EEP524_HW4_corner_turn|700](Picture/EEP524_HW4_corner_turn.png)
*How corner turning makes the M loads coalesced*
