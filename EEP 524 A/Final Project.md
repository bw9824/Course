# EEP 524 Final Project - ResNet-18 Inference Engine (T4)

> Sources: Lecture 6 (11/10) and Lecture 7 (11/17) live lectures. Slides and the full spec are on the Teams channel **"Final Project ResNet 18"** and on the class page → Files → final project resnet.

## Big Picture
- Build a **fast forward-pass (inference) engine for ResNet-18** on the AWS **Tesla T4**. No training, no backprop, no gradients.
- You get a **complete, correct, deliberately naive starter engine**. Your job: **replace the naive kernels with faster ones**, one optimization **tier** at a time.
- Every tier is checked for **correctness first** (`check.py`), then submitted to a class **leaderboard** (`submit.py`).
- Core idea of the whole project: **convolution → GEMM** (im2col / implicit GEMM), then make the GEMM fast (SMEM tiling → register tiling → tensor cores).
- Expected effort: about **10-15 h/week** (similar to homework).

---

## 1. Teams
- **Exactly 3 people per team** (72 students → 24 teams).
- Sign-up deadline was **Mon 11/16**; everyone not in a team was **auto-assigned on Tue 11/17**. Check your team on the class page (People → Groups).
- Team number is random (only used on the leaderboard). You may rename your team.

## 2. Timeline
| Date | Item | Late days? |
|---|---|---|
| Mon 11/16 | Team formation due, **starter kit released** | ✗ |
| **Fri 11/20** | **Project proposal** (2 pages, Canvas) - moved from 11/18 | ✓ |
| **Sun 11/22** | **T0 smoke-test submission** (first leaderboard entry) | - |
| TBA (soon after) | Presentation time sign-up | ✗ |
| 11/23 - 12/15 | Tiers T1 … TN (about one tier per week, follows L8-L9) | - |
| **~Tue 12/1** | **Design specification** | ✓ |
| **Tue 12/15** | **Leaderboard freeze + final code due** | ✗ |
| Tue 12/15 - Thu 12/17 | Team presentations (3 days, 8 teams/day) | ✗ |
| **Thu 12/17 EOD** | **Final report** | ✗ |

- Items marked ✗ (asterisk on the slide) **cannot use late days**.
- Code is frozen before presentations so nobody copies ideas from other teams' talks.
- Late homework (HW1-HW4) final cut-off: **Fri 11/27**.

## 3. Deliverables and Grading
| Deliverable | What |
|---|---|
| Proposal (≤ 2 pages) | Team members; **planned tiers**; **work breakdown** (who does what); **profiling metrics** you plan to use; references |
| Design spec | More detailed analysis of the kernels and approaches you plan for each tier |
| Leaderboard snapshots | T0 + one per completed tier (resubmit any time to improve) |
| Final code | Whatever is on the leaderboard at the 12/15 freeze |
| Presentation | **15 min per team = 10 min talk + 5 min Q&A** |
| Final report | Per-tier optimizations, **NCU profiling evidence**, results |

- Lecture 1 split: final project = **50% of the course grade**; inside it: proposal 10%, design spec 30%, final report + code + results + presentation 60%. In L6 the instructor described "final code, presentation and final report" as roughly equal and the majority of the grade.
- **Bonus points** for leaderboard rankings: an overall fastest winner **and** a winner per tier.

## 4. What You Get
**Data pack** (verify with the **SHA-256 checksums** first; the updated AWS T4 image will have it pre-installed)
- ResNet-18 **weights in FP32 and FP16** (~47 MB FP32). **BatchNorm already folded** into W′, b′ → no BN kernels needed.
- Dataset: **ImageNet 10-class subset** (~3,925 images, ~591 MB): `debug` (8 images), `dev` (500), `val` (full set).
  - Use **dev** while developing; **val** only for real submissions.
- Reference labels, **reference logits**, and **per-layer reference activations** (debug each layer separately).
- **Manifest** (JSON) describing every layer and shape, plus a reader for it.

**Starter kit**
- Executor (host code): `main` → arg parser → `run_engine` → loads manifest → builds ops (conv, normalize, max pool, avg pool, fully connected) → launches kernels.
- Naive but correct **templated kernels for every layer** (`src/kernels`): direct conv and explicit im2col (transform + GEMM).
- Tools: `check.py` (correctness gate), `submit.py` (packs a submission), setup scripts; README, Getting Started, spec.
- Whole model + data fit on the T4 → no host round trips needed during inference.

## 5. Rules
- **Not allowed**: cuBLAS, cuDNN or any other prebuilt NVIDIA compute library, **Thrust**, Boost, any third-party GPU compute library. `check.py` scans for them and fails the gate.
- Write your own kernels. Templates are encouraged (one kernel for **float / half** and for different layer shapes).
- You may develop on another GPU, but **grading runs on the AWS T4** → don't tune for a different architecture.
- **Correctness gate**: per-layer max error vs. reference within tolerance. A fast but wrong kernel scores **0**; a failed run never appears on the leaderboard.

## 6. Tiers
| Tier | Content | Knowledge from |
|---|---|---|
| **T0** | Smoke test: build, `check.py`, profile, `submit.py` → baseline entry. **Required before any other tier.** | now |
| **T1** | Replace the naive GEMM with a **shared-memory tiled (batched) GEMM** | L3-L5 |
| **T2** | **Implicit GEMM** (no materialized patch matrix) | L7 |
| **T3** | **Register tiling** (2-D register blocking, vector loads) | L8 |
| **T4** | **Tensor cores, FP16** | L9 |
| Bonus | Extra tier for very ambitious teams | - |

- Tiers are ranked **separately**. Pick and report your **batch size** (it matters: deep layers have small M → "batch-starved").

## 7. Leaderboard Metrics
- Correctness gate (must pass)
- **Images/second** (throughput)
- **Top-1 / Top-5 error**
- Tier, and **how close each kernel gets to the roofline** at its AI
- Averaged over multiple runs on the same T4; only visible inside the class.

## 8. Profiling Tips (from L7 demo)
- Profile **every tier** with Nsight Compute; it guides tuning and is required evidence in the report.
- ResNet-18 here = **20 conv/FC layers** → use `--launch-count 20` for the direct conv kernel, **40** for explicit im2col (transform + GEMM per layer). Profile with the **debug set, batch 8**.
- Starter direct conv on L7 demo: AI ≈ 67 but far below the roof; L1 hit 96%, L2 hit 97%, DRAM < 1%; **16 sectors/request on loads** (uncoalesced) vs 4 on stores → NCU flags "uncoalesced global accesses".

## 9. Suggested Steps
1. Join Teams channel, download data pack + starter kit, check SHA-256.
2. Read README → Getting Started → spec. Build `engine.exe`, run `check.py` on dev.
3. Profile with NCU → find the hottest layers.
4. Meet the team, split work, write the **proposal (due Fri 11/20)**.
5. Submit **T0 (by Sun 11/22)**, then roughly one tier per week; always re-run `check.py` after each kernel swap.
