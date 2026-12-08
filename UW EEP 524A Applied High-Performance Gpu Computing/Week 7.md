# Week 7 – Convolution as GEMM: Direct, im2col / im2row, Explicit vs Implicit, Register Tiling, CUDA Events

> **Lecture 7 (Tue Nov 17, 2026).** Convolution layers as GEMM: direct convolution, im2col / im2row, explicit vs implicit GEMM, vector loads and fused epilogues, plus CUDA Event timers and a walk through the project starter kit. Lectures 7–9 map directly onto the project tiers T1–T4 ([[Final Project]]).
>
> **Logistics**
> - Teams assigned; **starter kit released 11/16** (Teams channel "Final Project ResNet 18").
> - **Proposal moved to Fri 11/20** (Canvas link opens 11/17 ~10 PM). Meet your team this week and split the work.
> - **Late homework cut-off: Fri 11/27.**
> - T0 smoke-test submission next (zip, likely on Canvas - TBA). Presentation sign-up coming.
> - Next lectures: L8 register tiling in detail, L9 tensor cores.

---

## 1. Notation (watch the overloaded N and K)
| Symbol | Meaning |
|---|---|
| N (or B) | batch size |
| C (Cᵢ) | input channels |
| K (Cₒ) | output channels / number of filters |
| H, W | input height, width |
| R, S | filter height, width |
| P, Q | output height, width |
| stride, pad, dilation, groups (= 1 here) | conv parameters |
| M_G, N_G, **K_G** | GEMM dims (C = A·B, M×N = M×K · K×N); **K_G = reduction dimension** |
- Layouts list dims slowest → fastest: **NCHW** (W contiguous) vs **NHWC** (channels contiguous). Same for weights (KCRS vs KRSC) and outputs.

**Conv parameters**
- **Stride**: how far the window moves per output pixel.
- **Padding**: zeros around the image; "**valid**" (no pad, 3×3 → P = H − 2) vs "**same**" (pad 1 for 3×3, stride 1 → P = H).
- **Dilation**: gaps between filter taps → larger receptive field at the same FMA count.
```
P = floor((H + 2·pad − dil·(R − 1) − 1) / stride) + 1      (same for Q with W, S)
```
- Technically a **cross-correlation** (filter not flipped).

**Cost model (FP32)**
```
FLOPs = 2 · N · K · P · Q · C · R · S
compulsory bytes = 4 · (N·C·H·W + K·C·R·S + N·K·P·Q)
AI = FLOPs / bytes
```
- ResNet-50 stage example: 7.4 GFLOP / 51.5 MB ≈ **144 FLOP/B** (compute-bound).
- With explicit im2col the extra patch-matrix bytes can drop AI by > 10× → memory-bound.

![EEP524_W7_conv_gemm_dims|700](HW/Picture/EEP524_W7_conv_gemm_dims.png)
*M = B·OH·OW, N = Cout, K = kh·kw·Cin*

## 2. Direct Convolution
- CPU reference = **7-loop nest**: outer 4 loops over N, K, P, Q (one output each); inner 3 loops over C, R, S (the reduction).
- Naive GPU kernel: **outer 4 loops → grid, inner 3 → per-thread loop**.
  - `grid = (ceil(P·Q / 256), K, N)`, 256 threads/block, one thread per output pixel.
  - Use `size_t` for offsets (products overflow 32 bits); `const float* __restrict__` (no aliasing → compiler can cache in registers / use read-only path); `__fmaf_rn` guarantees a single-rounding FMA.
  - Bounds check on the input coordinates (skip padding taps).
- Profile (RTX 4090): loads along W coalesced, L1/L2 hit rates very high, DRAM throughput tiny; **~25 instructions per FMA** (indexing + bounds checks); 40 registers, 93% occupancy, but only **~3% of peak** → occupancy alone isn't the answer.

## 3. im2col / im2row
**Toy example**: 1 channel, 4×4 input, 3×3 filter, valid → 2×2 output. Each output pixel's 3×3 patch becomes one **column** of the patch matrix X (9 × 4). W is 1 × 9. **Y = W · X** (1 × 4) = output in row-major order.

| | im2col (orientation 1) | im2row (orientation 2) |
|---|---|---|
| Input layout | NCHW | **NHWC** (channels fastest) |
| Patch matrix | X_col: **CRS × NPQ** | X_row: **NPQ × RSC** |
| GEMM | Y = W (K×CRS) · X_col | Y = X_row · Wᵀ (RSC×K) |
| Output | K × NPQ → host reorders to NKPQ | **NPQK** directly (no reorder) |
| Reduction dim | CRS | RSC |
- Same math, different layout → different coalescing and **vectorization** (contiguous channels allow `float4`).
- Follow the layout the starter kit uses or results will be wrong.
- Forward prop, **dgrad** and **wgrad** (backprop) are all GEMMs of W, X and ∂L/∂Y; the project only needs **forward**.

![EEP524_W7_im2col_toy|700](HW/Picture/EEP524_W7_im2col_toy.png)
*im2col on a 4×4 input with a 3×3 filter*

## 4. Explicit GEMM Kernels
**E1 / E2 transform kernel** (no FLOPs, only data movement)
- One thread per patch-matrix element; compute (c, r, s) and (n, p, q) with `/` and `%`, map to input (h, w) with stride/pad/dilation, bounds check → copy one value or 0.
- Each row of X_col = one (channel, filter tap) at all output positions; padding zeros are never stored, the thread writes them.
- Coalescing drops as the gaps between filter rows grow; im2row keeps channels contiguous.

**E3 GEMM kernel** (layout-agnostic as long as A and B conform)
- Template params: block tile **BM = BN = 64, BK = 8**; thread tile **TM = TN = 4**; 256 threads.
- Stage 1: each thread loads 2 elements of A and B into shared memory (out of bounds → 0), `__syncthreads()`.
- Stage 2: load 4 values of A and 4 of B from SMEM into **registers**, compute the **4×4 = 16 outer-product FMAs** register-to-register; `__syncthreads()`, next BK slice.
- **Epilogue**: `C = α·acc + β·C` (skip β term if 0). In a network layer the epilogue = bias + ReLU (+ residual) **fused** into the same kernel → no extra launch or global round trip.

## 5. Implicit GEMM (I1 / I2)
- Patch matrix **never exists**; the GEMM computes the input indices on the fly and loads the needed pixels straight from X into its SMEM tile. Weights are loaded normally.
- **I1** (im2col): the B tile is the virtual X_col. **I2** (im2row): the A tile is the virtual X_row.
- Compute core identical to E3; epilogue simplified (α = 1, β = 0).
- **I2 + NHWC → vector loads**: `float4` moves 16 B in one instruction (`LDG.128` / `STS.128`, also for SMEM → register tile of weights).
  - Requires **16-byte alignment and contiguous data** - more brittle, back to explicit SIMD.
  - Fewer memory instructions → same AI, but the kernel moves **up vertically** on the roofline.
- NVCC hoists loop-invariant index math automatically.
- Conv variants (pointwise 1×1, depthwise, grouped, patchify, …) are still in heavy use and mostly map to GEMM. BN folding and epilogue fusion covered on extra slides.

![EEP524_W7_explicit_implicit|700](HW/Picture/EEP524_W7_explicit_implicit.png)
*Explicit writes the patch matrix to DRAM; implicit gathers it inside the GEMM kernel*

## 6. CUDA Events (accurate kernel timing on the GPU)
```cuda
cudaEvent_t a, b;
cudaEventCreate(&a);  cudaEventCreate(&b);
cudaEventRecord(a);
kernel<<<grid, block>>>(...);
cudaEventRecord(b);
cudaEventSynchronize(b);
float ms;  cudaEventElapsedTime(&ms, a, b);   // milliseconds between a and b
cudaEventDestroy(a);  cudaEventDestroy(b);
```
- Times only GPU work (no host↔device copy). Wrap in a small timer class (create in constructor, destroy in destructor, `start()` / `stop()`). The project harness already has event timers.

## 7. Starter Kit Walk-Through
- `include/`, `src/`, `src/kernels/` (direct conv, im2col transform + GEMM, other layer kernels).
- `main` → arg parser → `run_engine` → manifest (JSON) → executor builds ops: conv, normalize, max pool, avg pool, FC → `engine.exe`.
- Data pack: debug (8), dev (500), val (full); verify SHA-256; README → Getting Started → package T0 with `submit.py`.
- **Profiling**: `--launch-count 20` for direct conv (20 layers), **40** for explicit im2col (2 kernels per layer); use the debug set, batch 8. Grid size shrinks layer by layer.
- Demo (direct conv): AI ≈ 67, far below the roof; L1 96% / L2 97% hit, DRAM < 1%; loads **16 sectors/request** (uncoalesced), stores 4 → NCU summary flags uncoalesced global access. im2col transform kernel has ~0 AI; its GEMM sits closer to the roofline.

---

## 8. Takeaways
- A CNN conv layer: **N** images × **C** channels × H×W → **K** filters of size C×R×S → output N×K×P×Q. Each filter is **3-D** (spans all input channels), summed + bias.
- Conv FLOPs are high and AI can be large (ResNet-50 layer ≈ **144 FLOP/B**) → good fit for GPUs **if** bytes stay minimal.
- **im2col identity**: rearrange input patches into a matrix → conv becomes one **GEMM**.
- **Explicit** = materialize the patch matrix in DRAM (transform kernel + GEMM kernel, many redundant bytes). **Implicit** = gather patches on the fly into shared memory inside the GEMM (one kernel) → what production uses.
- Faster GEMM ladder: SMEM tiles → **register tiles** (L8) → **tensor cores** (L9). Vector loads (`float4`) and **fused epilogues** move kernels *up* the roofline at the same AI.
