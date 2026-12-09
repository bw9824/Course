# Final Project – ResNet-18 Inference Engine on the Tesla T4

> **Context.** The final project replaces the naive kernels of a complete, correct, deliberately slow ResNet-18 **inference** engine (no training, no backprop) with faster ones, one optimization **tier** at a time. It was introduced in Lecture 6 (Nov 10); Lectures 7–9 map onto the tiers ([[Week 7]] conv as GEMM, [[Week 8]] register tiling, [[Week 9]] tensor cores). Sources: the project spec (`Au26_GPUCompute_ResNet18_FinalProject_Spec.pdf`), the L6 intro slides, the in-class updates, our proposal and our design specification.
>
> My team: **Team 12 (G12)**: Karry Cheng, Andy Lee, Brian Su. FP32 category, batch 64. Result: **T3 at 1,006.4 images/s** (54× the starter).

---

## 1. Timeline
| Date | Item | Late days? |
|---|---|---|
| Mon 11/16 | Teams of exactly 3 formed (auto-assigned 11/17); starter kit released | ✗ |
| Fri 11/20 | **Proposal** (2 pages) | ✓ |
| Sun 11/22, 11:59 PM | **T0 smoke-test** submission (the unmodified starter) | ✗ |
| Fri 11/27 | Presentation slot sign-up; final cut-off for late homework | ✗ |
| 11/22 – 12/15 | Tier 1+ submissions (any time, resubmit to improve) | – |
| Sun 12/6 | **Design specification** (spec said 12/2; moved to 12/4 in L8, then 12/6 in L9) | ✓ |
| Fri 12/11, Sun 12/13 | Leaderboard updates (L10); final board Tue night / Wed after the freeze | – |
| **Tue 12/15, 5:00 PM** | **Leaderboard freeze = final code** (last valid submission is graded) | ✗ |
| Tue 12/15 – Thu 12/17 | Team presentations, 6:30–8:45 PM, **10 min + 5 min Q&A** | ✗ |
| Thu 12/17, 11:59 PM | **Final report** with code analysis | ✗ |
- Code is frozen before presentations so no team copies ideas from other talks.
- Grade split (Lecture 1): project = 50% of the course; inside it proposal 10%, design spec 30%, final code + results + presentation + report 60%. Bonus points for leaderboard winners (overall and per tier).

## 2. What We Get
**Data pack** (`C:\resnet18\resnet18_pack` on the AWS T4 image; verify SHA-256 first)
- ResNet-18 weights in **FP32 (~47 MB) and FP16**, **BatchNorm already folded** into W′, b′ → no BN kernels.
- ImageNet 10-class subset (3,925 images): `debug` (8), `dev` (500), `val` (all). Develop on dev; val for real runs.
- Reference labels, reference logits and **per-layer reference activations** (debug one layer at a time); a JSON manifest of every layer and shape.

**Starter kit**: `main` → arg parser → `run_engine` → manifest → executor builds ops (conv, normalize, max pool, avg pool, fc, top-k) → kernels in `src/kernels` (direct conv, explicit im2col + naive GEMM, the rest). Tools: `check.py` (correctness gate), `submit.py` (packs the zip + `submission.json` with file hashes).

## 3. Rules
- **No vendor or third-party compute libraries.** The grader scans every source and CMake file (comments included) for library names and fails the submission.
- Grading builds **sm_75 only** on the course T4 (g4dn.xlarge). Instructions the T4 lacks (cp.async, bf16, m16n8k16 fp16 MMA shape, wgmma) fail the build.
- **Correctness gate first**: per-layer and end-to-end agreement with the reference within tolerance; a fast wrong kernel scores 0 and never appears on the board.
- Categories: **fp32** and **fp16** (reduced precision, opened by T4). Submit **one tier per zip**; declare it with `submit.py --tier`. Staff verify the declared tier against the design spec and report.

## 4. The Network as GEMMs
Every conv = one GEMM: out[M × N] = A[M × K] · Wᵀ with **M = B·OH·OW, N = C_out, K = kh·kw·C_in**; epilogue = bias (+ residual) + ReLU.

| Shape class (B = 64) | M | N | K | Notes |
|---|---|---|---|---|
| stem 7×7 s2 | 802,816 | 64 | 147 | C_in = 3 → no vector loads |
| stage 1, 3×3 | 200,704 | 64 | 576 | tall and narrow |
| stage 2, 3×3 | 50,176 | 128 | 576 · 1152 | |
| stage 3, 3×3 | 12,544 | 256 | 1152 · 2304 | |
| stage 4, 3×3 | 3,136 | 512 | 2304 · 4608 | few blocks → wave quantization |
| downsample 1×1 | 50,176 … 3,136 | 128 … 512 | 64 … 256 | |
| fc | 64 | 1000 | 512 | |
- 3.63 GFLOP (1.81 GMAC) per image → FP32 ceiling on the T4 (8.1 TFLOP/s) ≈ **2,231 images/s**. Ridge ≈ 25 FLOP/B (FP32), ≈ 203 FLOP/B (FP16 tensor cores).
- Explicit im2col at B = 64 writes and reads back ~462 MB per stage-1 conv → the case for implicit GEMM.

![EEP524_FP_resnet18|700](Picture/EEP524_FP_resnet18.png)
*ResNet-18 forward pass and the shape after each stage*

## 5. Tier Ladder (from the spec)
| Tier | When | What |
|---|---|---|
| **T0** Baseline | smoke test | build, pass `check.py`, profile; submit the unmodified starter |
| **T1** Batched GEMM | L3–L6 | NHWC + batching; im2col + own SMEM-tiled SGEMM; bank-conflict-free tiles; bias/ReLU in the epilogue |
| **T2** Implicit GEMM | L7 | no im2col buffer (gather in the tile load); residual add fused; per-shape launch configs |
| **T3** Register tiling | L8 | thread coarsening, 2-D block/register tiles (Boehm 4–5), float4 loads, tile sizes per shape class |
| **T4** Tensor cores | L9 | FP16 WMMA / mma.sync, FP32 accumulate; opens the fp16 category |
| **T5** Fusion and tuning | stretch | stem + maxpool fused, downsample sharing the input read, warp-shuffle avgpool / top-5, fewer launches, autotuning |
- "A solid team reaches Tier 3 with good Nsight Compute evidence; Tier 4 separates the top of the board."
- Leaderboard ranks images/s within each category (overall and by tier); each team shown by its best valid run; top-1 / top-5 error also reported.

## 6. Deliverables
| Deliverable | Content |
|---|---|
| Proposal (2 pages) | team + work breakdown, T0 baseline, tier roadmap, batch size and why |
| Design spec | per planned kernel: design, data types, memory, techniques; tuning matrix; T0 baseline timings (CPU reference, host timer, CUDA events); NCU analysis of `conv_direct` and `conv_im2col` with NCU's top recommendations and estimated speedups, compared to the host/event timings |
| Final code | last valid submission before the freeze |
| Presentation | kernel designs, tier-by-tier images/s and fraction of roofline, NCU evidence, problems and fixes, "one more week" |
| Final report | each kernel's design, NCU reports / rooflines per kernel per tier, ablation table tier → images/s, per-layer time before/after, remaining gap to the roofline, which kernels are still the starter's, final work breakdown |

**Lecture 10 clarification** ([[Week 10]]): the report is a written, formatted version of the talk.
| Item | Presentation | Report |
|---|---|---|
| Tiers | discuss each tier submitted | **manifest of all tiers + kernel source file names** |
| Code review | kernel design / structure, key code sections | same + **strengths and what could be improved** |
| Optimization | NCU results; metrics that **guided** each change and **confirmed** the gain (occupancy, bank conflicts, global loads, sectors/request) | same |
| Challenges | solved → how; unsolved → outcome / status | same + anything not covered in the talk |
- Staff will inspect the fastest kernels to verify the declared tier. No FP16 entries had been seen as of L10.

## 7. Profiling Protocol
- Release build with `-lineinfo`; run Nsight Compute **as Administrator**; debug set, batch 8 for per-layer checks.
- One batch = 20 conv launches → `--launch-count 20` for direct / implicit conv, 40 for explicit im2col (transform + GEMM per layer).
- Starter direct conv (L7 demo): far below the roof, L1 hit 96%, L2 97%, DRAM < 1%, **uncoalesced loads** (NCU's top finding).
- Timing: CUDA events per op (`ENGINE_TIMING`-style instrumentation) + host `std::chrono`; read the achieved SM clock before comparing runs (the 70 W T4 throttles under long runs).

## 8. Our Project (Team 12)
**Roles (proposal):** Karry: tiled SGEMM, register tiling, per-shape tuning. Andy: implicit GEMM, fused epilogue, tensor cores. Brian: non-conv kernels, fusion, verification, profiling, submissions. Batch **64** (stage 4 has only 49 pixels per image; a small batch can't fill 40 SMs).

**T0 baseline (dev, B = 64):** direct 26,935 ms/pass = **18.6 img/s**; explicit im2col 7.9% slower. Convolutions = 99.9% of GPU time at 62–67 GFLOP/s (≈ 0.8% of peak). CPU reference (1 core): 38–58× slower than the GPU on the 3×3 layers.

**NCU on the starter (first 3×3 layer)**
| Kernel | Main finding | NCU est. speedup |
|---|---|---|
| conv_direct | 4 of 32 bytes used per sector; LG-queue stalls 97% of cycles; SM 6% busy | 87% (coalescing), 99% (pipelines) |
| im2col | coalesced, cheap (0.68 ms = 2.2% of the conv); limited by 64-bit index math | 32% (local) |
| gemm_naive | same uncoalesced W reads as direct conv | 87% / 98.8% |

**Tier progression**
| Tier | Kernel | Key change | img/s |
|---|---|---|---|
| T0 | `conv_direct` | starter | 18.6 (B = 32) |
| T1 | im2col + `gemm_tiled<32>` | SMEM tiles, threads along K (coalesced), +1 padding, fused epilogue, 2-D 32-bit im2col | 205.2 |
| T2 | `conv_igemm<TILE>` | gather in the tile load (no 472 MB buffer), per-tile tap decode, +4 padding for LDS.128, TILE 16 for small grids | 245.4 |
| T3 v1 | `conv_igemm_rt` | 256 threads, 8×8 / 8×4 register tiles, float4, per-shape L/M/S configs | 854.4 |
| T3 v2 | | double-buffered SMEM + register staging, conflict-free thread → output map | 906.4 |
| T3 v3 | | stem decode table, warp-per-class fc, warp-per-image top-5, float4 maxpool (fc 13.2 → 0.7 ms, top-5 10.8 → 0.14 ms per pass); split-K tested and left off | 969.3 |
| T3 v5 | | stem on a 256×64×8 tile (W), stage 1 back on M | **996.0 (B = 64), 1,006.4 (B = 128, submitted)** |
- NCU on T2 showed the next limit: **MIO throttle ~50%** of stalls, SMEM pipe 80%+, FMA pipe 25% → exactly the Week 8 argument for register tiling.
- Tile configs (T3): L = 128×128×8 (8×8), M = 128×64×16 (8×4), S = 64×64×16 (4×4), W = 256×64×8 (8×8); registers 128 / 80 / 64 / 128 (stem 162), 0 spills on the default paths.

**Lessons**
- **Measure before optimizing.** A 32-bit im2col rewrite gave +2.6%, prefetching in T2 +0%; NCU later showed im2col was only 2.2% of the conv time. The NCU-ranked fixes (coalescing, SMEM reuse, register tiling) gave the big steps.
- Every 5–15% run-to-run swing on the T4 can be clock/thermal, not code → A/B in the same session.
- Small "non-conv" kernels mattered at T3: fc + top-5 + maxpool were ~7% of the pass.
- Keep a CPU emulation path (`-DCPU_EMULATION`) and per-layer checks; verify every change before timing.

![EEP524_FP_tiers|700](Picture/EEP524_FP_tiers.png)
*Team 12 img/s by tier*

---

## 9. Takeaways
- The whole project is **conv → GEMM**, then make the GEMM fast: SMEM tiling → implicit gather → register tiling → tensor cores.
- Correctness gate and the forbidden-name scan come before speed; submit one tier per zip.
- Batch size, tile shape per layer and wave count decide how full the 40 SMs are.
- Profile every tier with NCU; the report needs that evidence tier by tier.
