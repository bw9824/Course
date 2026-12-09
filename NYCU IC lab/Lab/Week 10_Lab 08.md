# Week 10 – Lab 08: Low-Power Siamese Neural Network (clock gating)

> **Context.** Take the Lab04 SNN, add one new layer (equalization), and build **two versions**: `SNN_wocg` (no clock gating) and `SNN` (with `GATED_OR` clock gating controlled by `cg_en`). Then prove they're equivalent with **JasperGold SEC** and show ≥ 20 % power reduction with PrimeTime PX. TAs rate it ★★.
> Sources: 2023 Fall Lab08 spec; past students' tips (2024 Fall Self-Attention version, 2023 Fall).

---

## 1. The assignment

### 1.1 Rules
| Item | Requirement |
|---|---|
| Files | `EXERCISE/SNN.v` (gated), `EXERCISE_wocg/SNN_wocg.v` (not gated) |
| New input | `cg_en`: 1 = gating active, 0 = registers follow `clk` |
| Gating cell | `GATED_OR`, instance names `GATED_xxx`; synthesize it first |
| Accuracy | Relative error < 0.01 |
| Clock | ≤ 70 ns, step 0.1 ns, **same** in both versions |
| Limits | Latency ≤ 1000 cycles; area ≤ 7,000,000 µm²; synthesis < 4 h; **no memory**; no latch except the gating latch |
| Power | `(P_cg_off − P_cg_on) / P_cg_off ≥ 20 %`, otherwise fail |
| Grading | Function 65 % (both versions pass gate-sim) + SEC 15 % (2 runs, no 2nd demo) + Performance 20 % = **Latency × Power_cg² × Area** |

### 1.2 What changed from Lab04
CNN branch: conv → **equalization** → max-pool → FC → normalization (then activation and L1 as before).

| Equalization | Detail |
|---|---|
| Operation | 3×3 **mean filter** on the 4×4 feature map, with padding (zero or replication per `Opt`) |
| Example (zero padding, top-left) | (5880 + 4859 + 7451 + 5125) / 9 = 2590.6 |
| Format | Still IEEE-754 (the spec's integers are only for illustration; no rounding) |

## 2. Gating plan
- Gate register groups that are idle most of the time. Candidates in this network:

| Register group | Busy only during |
|---|---|
| Image / kernel / weight input buffers | Input phase |
| Conv accumulators | Conv phase |
| Equalization / pooling / FC / normalization registers | Their own phase |
| Output register | Last cycle |

- For each group: `sleep = cg_en & ~(update condition of that group)`. One `GATED_OR` instance per group (use `generate` for many).
- If the power reduction is < 20 %, combinational toggling is the problem: add **data gating** (force operator inputs to 0 when unused), and zero-gating for multiplies by 0.

## 3. Workflow that avoids SEC pain
1. Finish and optimize **SNN_wocg** first.
2. Copy it and add only the gating cells + `cg_en`. Don't touch the datapath.
3. Make each `sleep` condition match the `if` that updates those registers **exactly**. A mismatch shows up as an SEC counter-example or a JG run that never finishes.
4. Run SEC (`JG/01_run`, `02_run` → prove all properties), then PTPX for both versions.
- Optimizing after gating means changing two designs in lockstep. Do the optimization first.

## 4. Lab08 in other semesters
| Semester | Low-power target |
|---|---|
| 2023 Spring / 2023 Fall | Siamese neural network |
| 2024 Spring (as Lab11) | Siamese neural network |
| 2024 Fall | Self-attention (ReLU zeros → zero-gating helps) |

## 5. Takeaways
- Clock gating = the RTL-level power knob; its enable is the exact inverse of the register update condition.
- Prove the gated design equivalent formally (SEC) instead of re-simulating everything.
- Power² × Area × Latency: fewer registers and short activity windows beat clever arithmetic here.
