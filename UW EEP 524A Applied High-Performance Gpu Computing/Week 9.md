# Week 9 – Tensor Cores on the Turing T4: mma.sync, Fragments, ldmatrix

> **Lecture 9 (Tue Dec 1, 2026).** The last new technical topic usable in the project. Tensor cores compute a whole small matrix product per **warp instruction**. The lecture builds up from one `mma.sync` issued by one warp, through the per-lane **fragment layout**, to a progression of five GEMM kernels (v1 hand-loaded → v5 production-style 128 × 128 tiles), and ends with what it takes to use them in the ResNet-18 engine (tier T4, FP16 category; [[Final Project]]). Lecture 10 (FlashAttention, Mamba selective scan; [[Week 10]]) is not needed for the project.
>
> **Logistics**
> - Leaderboard updated: T0, T1 and T2 entries now posted. Presentation time slots finalized (on the course website under Files).
> - Proposals and all homeworks graded.
> - **Design spec now due Sun 12/6.** Q1/Q2: do the best you can with what you know now (pseudocode requirement removed). Q3/Q4 rescoped to baselines of the **T0 starter kernels**, used later as the reference in the final report.
> - Tiers 1+ open until **Tue 12/15, 5 PM**; code is frozen from then (presentations start that day).

---

## 1. Tensor Cores on the T4
| | |
|---|---|
| Generation | 2nd-gen tensor cores (Turing, CC 7.5) |
| Tensor cores | **8 per SM, 320 per GPU** |
| Peak | **65 TFLOP/s FP16** (vs 8.1 TFLOP/s FP32 on the CUDA cores) |
| Granularity | **warp-level** `mma` instructions (Hopper and Blackwell move to warpgroup / async forms) |
- An ordinary core does d = a × b + c: 3 numbers in, 1 out. A tensor core does **D = A·B + C** on small tiles: **1,024 multiply-adds per instruction** (m16n8k8).
- The trick inside is the same as all of this course: **reuse**. Every input value feeds many products without being fetched again.

## 2. The Instruction: `mma.sync.m16n8k8`
```
mma.sync.aligned.m16n8k8.row.col.f32.f16.f16.f32  D, A, B, C;
```
| Piece | Meaning |
|---|---|
| `mma` | matrix multiply-accumulate |
| `.sync .aligned` | whole warp, together; every lane must execute the same instruction (diverged lanes → undefined) |
| `m16n8k8` | A 16×8 · B 8×8 → D 16×8 (Turing also has m16n8k16 for FP16; K is fixed by the data type: 16 for fp16, 8 for tf32, 32 for fp8/int8) |
| `.row.col` | A row-major, B column-major → **both operands K-contiguous**; the only legal combination for m16n8k* |
| `.f32.f16.f16.f32` | types of D, A, B, C: FP16 inputs, **FP32 accumulate** (mixed precision) |
- C and D are the same registers: the instruction adds into them. Start at zero → D = A·B.
- In SASS it shows up as `HMMA.1688.F32`.

## 3. Number Formats
| Format | Exp / mantissa bits | First CC | Accumulate | Typical use |
|---|---|---|---|---|
| FP16 | 5 / 10 | 7.0 Volta | FP16 or FP32 | training, inference |
| INT8 · INT4 · B1 | — | 7.5 Turing | INT32 | quantized inference |
| TF32 | 8 / 10 | 8.0 Ampere | FP32 | drop-in for FP32 code (one flag in cuBLAS / PyTorch) |
| BF16 | 8 / 7 | 8.0 Ampere | FP32 | training (FP32 range) |
| FP64 | 11 / 52 | 8.0 Ampere | FP64 | HPC |
| FP8 E4M3 / E5M2 | 4/3 · 5/2 | 8.9 Ada · 9.0 Hopper | FP32 or FP16 | LLM training and serving |

| | FP32 (binary32) | FP16 (binary16) |
|---|---|---|
| Sign / exponent / fraction | 1 / 8 / 23 (bias 127) | 1 / 5 / 10 (bias 15) |
| Significand precision | 24 bits ≈ 7.2 digits | 11 bits ≈ 3.3 digits |
| Largest finite | 3.4 × 10³⁸ | **65,504** |
| Machine epsilon | 2⁻²³ ≈ 1.19 × 10⁻⁷ | 2⁻¹⁰ ≈ 9.77 × 10⁻⁴ |
| Integers exact up to | 2²⁴ = 16,777,216 | 2¹¹ = 2,048 |
- **Why accumulate in FP32**: 11 × 11-bit significands = 22 bits → every FP16 product is exact in FP32; rounding only happens in the long sum over K. FP16 accumulate is for inference only.
- The test harness uses integer inputs in {−2..2}: products ≤ 4, sums over K = 4608 ≤ 18,432 ≪ 2²⁴ → every FP32 partial sum is exact → **zero tolerance** testing.

## 4. Working with `half`
```cuda
#include <cuda_fp16.h>
__half h = __float2half(f);       float f2 = __half2float(h);
// two adjacent fp16 values in one 32-bit register: LOWER index -> LOW 16 bits (little-endian)
__device__ __host__ __forceinline__ uint32_t pack_half2(const __half2 h2) {
    return *reinterpret_cast<const uint32_t*>(&h2);
}
a[0] = pack_half2(*reinterpret_cast<const __half2*>(&A[g * K + 2 * t]));   // A[g][2t], A[g][2t+1]
```
- Registers are drawn high-bit-first, memory low-address-first → the pictures look reversed. **Trust the rule: lower index → low half.**

## 5. Inline PTX
```cuda
asm volatile("mma.sync.aligned.m16n8k8.row.col.f32.f16.f16.f32 "
             "{%0,%1,%2,%3}, {%4,%5}, {%6}, {%0,%1,%2,%3};\n"
             : "+f"(d[0]), "+f"(d[1]), "+f"(d[2]), "+f"(d[3])   // C in, D out
             : "r"(a[0]), "r"(a[1]), "r"(b));                   // packed fp16 pairs
```
| Constraint | Meaning |
|---|---|
| `"r"` | 32-bit integer register |
| `"l"` | 64-bit register (pointer) |
| `"f"` / `"d"` | fp32 / fp64 register |
| `"n"` | compile-time immediate |
| `=` / `+` | write-only / read-and-write |
| `volatile` | never deleted, duplicated or reordered |
| `"memory"` clobber | touches memory the compiler can't see |
- Operand numbers count **outputs first, then inputs**.

> ⚠️ Three mistakes that compile: a **generic** pointer passed to a `.shared` instruction (convert with `__cvta_generic_to_shared`); `"r"` where `"f"` was meant (bits passed as an integer); no `volatile` with unused outputs → the statement disappears.

## 6. Fragment Layout (m16n8k8)
A **fragment** = the piece of an operand one lane holds in registers. The instruction is warp-collective: no lane has the whole operand.

| Operand | Elements | Per lane | Registers per lane |
|---|---|---|---|
| A 16×8 fp16 | 128 | 4 | 2 |
| B 8×8 fp16 | 64 | 2 | 1 |
| C/D 16×8 fp32 | 128 | 4 | 4 |
- 7 registers in per lane, **1,024 multiply-adds out**.

Split the lane: **g = lane >> 2** (group 0–7), **t = lane & 3** (position 0–3). Lane 13 → g = 3, t = 1.

| Register | Holds |
|---|---|
| a[0] | A[g][2t], A[g][2t+1] |
| a[1] | A[g+8][2t], A[g+8][2t+1] |
| b | B[2t][g], B[2t+1][g] |
| d[0], d[1] | D[g][2t], D[g][2t+1] |
| d[2], d[3] | D[g+8][2t], D[g+8][2t+1] |
- **A**: g picks the row, t the column pair. **B**: roles flip, g picks the column, t the row pair. Both: two **K-neighbours** in one register.
- Lane 13: A[3][2], A[3][3], A[11][2], A[11][3]; b = {B[2][3], B[3][3]}.
- **D comes back in A's layout** → the output of one mma can be the A input of the next with no reshuffle (the register-level trick behind FlashAttention's softmax(QKᵀ)·V).
- **Why B is stored as `Bt[n][k]`**: a lane's B pair differs in k → store B with k fastest (column-major) so the pair is one 32-bit load. `Bt[n][k]` holds B[k][n]; no transpose happens anywhere. Same layout as `nn.Linear` weights [out, in] ("TN GEMM"). This is what `.row.col` means.

**Fragment size rule**: A bits per lane = K·w/2, B = K·w/4, C = 4·w_C (M = 16, N = 8, w = input bits). K·w is constant (128 or 256 bits) across tf32 / f16 / bf16 / fp8 / int8 / int4 / b1 → fixed register contract; the 4-register FP32 accumulator is exactly the size of the A fragment.

**Debug trick (tags)**: fill A[r][c] = 1024 + 16r + c, Bt with 1536 + 16k + n. FP16 values in [1024, 2048) have a fixed exponent, so the hex digits read as coordinates (A → `0x64rc`, B → `0x66kn`). Lane 5: a[0] = `0x64136412` = A[1][3] high, A[1][2] low. Check in Nsight VSE: Lanes window → Locals (hex display) → Disassembly (`HMMA.1688.F32 R4, R8, R10, R4`).

![EEP524_W9_lane_grid|700](HW/Picture/EEP524_W9_lane_grid.png)
*g = lane >> 2, t = lane & 3*

![EEP524_W9_fragments|700](HW/Picture/EEP524_W9_fragments.png)
*Which lane holds each element of the m16n8k8 fragments*

## 7. Single-Warp Kernel
```cuda
__global__ void mma_single_warp(const half* A, const half* Bt, float* D) {
  int lane = threadIdx.x, g = lane >> 2, t = lane & 3;
  uint32_t a[2], b;
  a[0] = pack_half2(*(const __half2*)&A[(g    ) * 8 + 2*t]);
  a[1] = pack_half2(*(const __half2*)&A[(g + 8) * 8 + 2*t]);
  b    = pack_half2(*(const __half2*)&Bt[g * 8 + 2*t]);
  float d[4] = {0, 0, 0, 0};
  mma_m16n8k8(d, a, b);
  D[(g  )*8 + 2*t] = d[0];  D[(g  )*8 + 2*t + 1] = d[1];     // same map as A
  D[(g+8)*8 + 2*t] = d[2];  D[(g+8)*8 + 2*t + 1] = d[3];
}
// launch <<<1, 32>>>: one block, one warp, one instruction
```

## 8. Scaling Up
1. **Longer K**: loop `k += 8`, reload the 4 + 2 values, issue one mma per step, accumulate into the same d[].
2. **More tiles per warp**: e.g. `acc[2][4]` = two 16×8 tiles side by side, reusing the same `a`.
3. **Warps share tiles in shared memory**: copy A and B tiles once per block, every warp reads them.
4. **`ldmatrix`**: one instruction fills a whole fragment from shared memory.
5. **Double buffering**: start the next tile's copy before computing this one.

Hierarchy: block of D (group of warps + one shared tile) → warp tile (a few 16×8 pieces in registers) → instruction tile 16×8×8 looped over K.

## 9. Five-Kernel Progression
All solve D[M][N] = A[M][K]·B[K][N], FP16 in, FP32 out, same host harness.

| Kernel | New idea |
|---|---|
| v1 | `mma.sync`, fragments loaded by hand from **global** memory (one warp per 16×8 tile, no reuse) |
| v2 | same loads from a **shared tile** used by 4 warps (32×32 block, 2×2 warps, 16×16 each) |
| v3 | **`ldmatrix`** replaces the hand loads |
| v4 | v3 + **register double-buffering** (next tile's global loads overlap the MMAs) |
| v5 | production-scale 128 × 128 GEMM (`gemm_turing`) |

**v1** per K-step of 8, per lane: 3 × 32-bit loads + 1 mma (1,024 MACs per warp). Break-it tests: dropping the `+8` in a[1] fails half the elements from (8, 0); swapping A's pair order alone fails everything, doing it to B too passes again (consistency, not order).

**v2 traffic** (M = N = K = 1024): v1 reads A N/8 = 128× and Bt M/16 = 64×; v2 reads each 32× (4× less for A, 2× less for Bt); 128×128 tiles → 8× and 8×.
```cuda
constexpr int BM = 32, BN = 32, BK = 32, PAD = 8, LDS = BK + PAD;   // rows of 40 halves = 80 B
__shared__ __align__(16) half sA[BM][LDS], sB[BN][LDS];
*(uint4*)&sA[ld_row][ld_col] = *(const uint4*)&A[(bm + ld_row) * K + k0 + ld_col];  // 16 B per thread
```

**Why rows are 40 halves (80 B)**
| Access | 64 B rows (no pad) | 80 B rows (PAD = 8) |
|---|---|---|
| v2, 32-bit loads: bank of lane (g, t=0) | 16g mod 32 → only 2 values → **4-way** conflict | 20g mod 32 → 32 distinct → 1 wavefront |
| v3, `ldmatrix` 16-B group per row | 4r mod 8 → only 0 and 4 → **4-way** | 5r mod 8 → 8 distinct → 1 phase |
- Rule for `ldmatrix`: per 8-lane phase, ⌊addr/16⌋ mod 8 must be a permutation of 0..7. A row stride that is a multiple of 128 B fails 8-way.
- Alternative without padding: **XOR swizzle** (atom ^= row % 8); Hopper's TMA writes that swizzle in hardware.
- Measure: `l1tex__data_bank_conflicts_pipe_lsu_mem_shared_op_ld.sum` (set PAD = 0 → count jumps ~4×).

**v3 `ldmatrix`** (`ldmatrix.sync.aligned.m8n8.x2/.x4[.trans].shared.b16`): unit = 8×8 tile of 16-bit values; lanes 8j..8j+7 supply the row addresses of tile j (16 B rows, aligned). Per lane per k-step: 4 × LDS.32 → 2 × LDSM.x2, same fragments bit for bit. `.trans` only needed if K is not contiguous. Verify: `inst_executed_op_shared_ld` ↓, `inst_executed_op_ldsm` ↑, SASS LDS → LDSM.

**v4**: in v3 the warp that computes is the warp that loads and it uses the loaded value immediately → stall, then compute with nothing in flight (tensor cores busy maybe ~30% of a step). Turing fix: issue the next tile's global loads, compute, then store them (**register double-buffering**, ~8 extra registers per thread). Ampere adds `cp.async` (not available on sm_75).

![EEP524_W9_padding_rows|700](HW/Picture/EEP524_W9_padding_rows.png)
*The 8 rows of an ldmatrix phase must hit 8 different 16 B bank groups*

## 10. v5: `gemm_turing` on the T4
| Parameter | Value |
|---|---|
| Block tile / BK | 128 × 128 / 32 |
| Warps, warp tile | 8 (2 × 4), 64 × 32 |
| Accumulators | acc[4][4][4] = 64 fp32 per lane |
| Shared memory | 80 B padded rows, 20 KB |
| Staging | LDG → registers → STS, next tile prefetched |
| Per k8 step | 3 × `ldmatrix.x4` + 16 × m16n8k8 per warp |
| Registers, blocks/SM | 128, 2 (0 spills) |
| Grid order | groups of 8 M-tiles (`tile_coords`) for L2 reuse |
- Block-level intensity: 128·128·32·2 FLOP / ((128 + 128)·32·2 B) = **64 FLOP/B**, vs the T4 tensor-core ridge **65 T / 320 G ≈ 203 FLOP/B** → the tile relies on **L2 reuse** across blocks.

**Measured (4096 × 4096 × 2048)**
| Version | ms | TFLOP/s |
|---|---|---|
| natural grid order | 4.69 | 14.6 |
| grouped raster (8 M-tiles) | 3.57 | **19.2** |
- Clock during the run: **1,290 MHz** → 36.5% of the 53 TFLOP/s available at that clock.
- Stall profile: **MIO throttle 41.7%**, barrier 17.6%, math-pipe throttle 10.9%, long scoreboard 4.3%. Tensor pipe active 44.7%, DRAM 66%, L2 hit 81.6%.
- Diagnosis: not latency-bound (prefetch hides DRAM), not bandwidth-bound; bound on the **shared-memory instruction queue** (3 ldmatrix.x4 + 4 conflicted STS.128 per 16 MMAs).
- Padding fixed the `ldmatrix` reads (0 load conflicts) but **not the 16-byte stores**: 8.65 M store conflicts (2-way: lanes 0 and 7 of a quarter-warp collide on 80 B rows). **Check every access pattern that touches the layout.**
- Next steps: swizzle instead of padding; a second shared-memory stage (fewer barriers); bigger warp tiles (fewer `ldmatrix` per MMA). Revised kernel `gemm_turing2`: 2 stages × 16 KB = 32 KB SMEM, 214 registers (0 spills), 2 blocks/SM.

![EEP524_W9_tc_hierarchy|700](HW/Picture/EEP524_W9_tc_hierarchy.png)
*block tile → warp tile → mma tile*

## 11. Using Tensor Cores in the ResNet-18 Engine
**Shape classes (B = 64, fp16 operands and output, 128×128×32 tiles)**
| Shape class | M | N | K | AI (FLOP/B) | Bound |
|---|---|---|---|---|---|
| stem 7×7 s2 | 802,816 | 64 | 147 | 45 | memory |
| stage 1, 3×3 | 200,704 | 64 | 576 | 58 | memory |
| stage 2, 3×3 | 50,176 | 128 | 576 · 1152 | 105–115 | memory |
| stage 3, 3×3 | 12,544 | 256 | 1152 · 2304 | 206–226 | ridge |
| stage 4, 3×3 | 3,136 | 512 | 2304 · 4608 | 370–402 | compute |
| downsample 1×1 | 50,176 … 3,136 | 128 … 512 | 64 … 256 | 43–162 | memory |
| fc | 64 | 1000 | 512 | 54 | memory |
- Ceiling vs FP32: stem, stage 1 and fc gain ~**2×**, stage 2 ~4×, stages 3–4 ~**8×**; all 20 convs together ~3.9×. Tensor cores earn their keep in stages 3–4.
- Explicit im2row costs 2·M·K_pad bytes written then read: stem + stage 1 at B = 64 ≈ 490 MB ≈ 3 ms, **more than their GEMMs**.
- The FP16 weight file is a convenience: loading FP32 and converting once with `__float2half` (round-to-nearest-even) should give identical bits.

**Six requirements for a project tensor-core GEMM**
1. **Any M and N** (M = 49·B … 12544·B, N ∈ {64, 128, 256, 512, 1000}) → predication / zero-fill on tails. Proof: exact test on e.g. 1568 × 1000.
2. **K-padding contract** with im2row: K_pad multiple of 32, decide once who writes the zeros (stem K = 147 → 160).
3. **Fused epilogue**: out = relu?(acc + bias[n] + residual?[m][n]), written as fp16 NHWC (D[m][n] row-major already is NHWC).
4. **No half-empty tiles for N = 64**: a second tile shape (e.g. 128×64) chosen per layer.
5. **Enough blocks for 40 SMs**: stage 4 at B = 32 is 52 blocks (1.3 waves); fix with batch, split-K or a smaller tile (aim for ≥ 2 waves).
6. **Source passes the forbidden-name scan**, comments included.

| Stage 4 at batch | M | CTAs (128×128) | Waves (2 blocks/SM × 40) |
|---|---|---|---|
| 16 | 784 | 28 | 0.7 |
| 32 | 1,568 | 52 | 1.3 |
| 64 | 3,136 | 100 | 2.5 |
| 32 + split-K ×2 | 1,568 | 104 | 2.6 |

**The 70 W card**: back to back, Kernel 1 ran at 1,335 MHz and the revised kernel at 810 MHz with the same wall time. Short benchmarks barely touch the power cap; a seconds-long ResNet run lives on it → read the achieved SM clock before comparing runs.

**Testing discipline**
- Exact integer tests, **one feature per test**: 128×128×32 (baseline), 1568×128×64 (M tail), 128×1000×512 (N tail), 128×64×160 (K pad + 128×64 tile), 256×256×64 per epilogue switch; then full stage 4 at your batch; then the whole network through `check.py`.
- No timing until every exact test passes; profile (stalls, DRAM %, L2 hit, bank conflicts) before optimizing.
- **compute-sanitizer** (ships with the CUDA Toolkit): `memcheck` (out-of-bounds / misaligned accesses, missing tail predication), `initcheck` (K-pad columns never zeroed), `racecheck` (missing `__syncthreads` in staging), `synccheck` (early return before a barrier).
```
compute-sanitizer --tool memcheck --padding 64 --error-exitcode 1 gemm_resnet.exe --int --M 1568 --N 128 --K 64
```
- `ldmatrix` and m16n8k8 need **sm_75**; profile and score on `-arch=sm_75`, other GPUs can hide a Turing bug.

---

## 12. Takeaways
- A tensor-core instruction is a **warp instruction on small fixed tiles**; each lane holds a fixed sliver, given by g = lane >> 2 and t = lane & 3.
- Results come back in **A's layout**; everything bigger is loops and reuse (shared tiles, `ldmatrix`, double buffering).
- FP16 inputs with **FP32 accumulation**: products are exact, rounding only in the sum over K.
- Padding (80 B rows) or XOR swizzle removes bank conflicts, but check **every** access (loads and stores).
- On the T4 the production-style kernel reaches ~19 TFLOP/s, limited by the shared-memory instruction queue and by the clock under the 70 W cap.
- For ResNet-18, tensor cores matter most in stages 3–4; the stem and stage 1 stay memory-bound, and tails, K padding, tile shape and wave count must be handled explicitly.
