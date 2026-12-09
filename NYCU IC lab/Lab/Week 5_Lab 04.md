# Week 5 – Lab 04: Siamese Neural Network (SNN)

> **Context.** The first "AI chip" lab. Everything is IEEE-754 floating point, built from DesignWare FP IPs (Lecture 04). You choose the clock period, so the FOM `Area × Latency × Cycle time` makes this the first real **architecture trade-off** (how many FP units, how deep to pipeline). TAs rate it ★★★; past students call it the hardest trade-off of the semester.
> Sources: 2023 Fall Lab04 spec; HsuChiChen's version log (2023 Fall); BoooC's tips (2024 Fall CNN version, rank 2/138).

---

## 1. The assignment

### 1.1 Rules
| Item | Requirement |
|---|---|
| Top / file | `SNN` / `SNN.v` |
| Reset | Async active-low, given once |
| Clock | Your choice, ≤ 50 ns, step 0.1 ns; same value in `PATTERN.v` and `syn.tcl` |
| Latency | ≤ 1000 cycles (in_valid ↓ → out_valid ↑) |
| Area | ≤ 5,500,000 µm²; synthesis < 3 h |
| Accuracy | `\|golden − ans\| / \|golden\| < 0.002` |
| Must use | At least one DesignWare FP IP (checked in `SNN.resource`) |
| Output | `out` for **1 cycle** with `out_valid`; 0 otherwise; never overlaps `in_valid` |
| Grading | Function 70 % + **Area × (Latency × Cycle time)** 30 % |
| Forbidden names | `error, fail, pass, congratulation, latch, DW_fp` |

### 1.2 Inputs
| Signal | Width | Cycles | Content |
|---|---|---|---|
| `Img` | 32 (FP) | 96 | Two 4×4×3 images (raster order), range ±0.5–255 |
| `Kernel` | 32 (FP) | 27 | One 3×3×3 kernel, range ±0–0.5 |
| `Weight` | 32 (FP) | 4 | 2×2 FC weight, range ±0–0.5 |
| `Opt` | 2 | 1 (first cycle) | Padding + activation |

## 2. The network

![NYCU_ICLAB_Lab04_snn|850](../HW/Picture/NYCU_ICLAB_Lab04_snn.png)

| Step | Operation | Output |
|---|---|---|
| 1 | Padding width 1: **replication** (copy edge pixels) or **zero** | 6×6×3 |
| 2 | Convolution with the 3×3×3 kernel (sum over 3 channels) | 4×4×1 |
| 3 | Max-pooling 2×2, stride 2 | 2×2 |
| 4 | Fully connected: 2×2 feature × 2×2 weight (matrix multiply), flatten | 4×1 |
| 5 | Min-max normalization `(x − min) / (max − min)` | 4×1 in [0, 1] |
| 6 | Activation: sigmoid or tanh → **encoding vector** | 4×1 |
| 7 | L1 distance of the two encodings `Σ \|pᵢ − qᵢ\|` | 1 value → `out` |

**Operation count per image:** conv 16 × 27 = 432 multiplies + adds; FC 8 multiplies + 4 adds; normalization 4 subtracts + 4 divides (or 1 reciprocal + 4 multiplies); activation 4 × (exp, add, divide).

## 3. Design approach

**Decide the direction first.** The input stage alone takes 96 cycles and you can't shorten it, so **latency after `in_valid` ↓ and cycle time** are what you control:

| Lever | Effect |
|---|---|
| Compute while inputs arrive | The conv of image 1 can start as soon as its first rows arrive → most work hidden under the 96 input cycles |
| Number of FP multipliers / adders | More units = less latency but much more area |
| Pipeline depth of the MAC | Shorter cycle time, longer latency |
| Sharing `div` / `exp` | They're the biggest IPs: **share them**, or replace them |

**Concrete tricks (from past students)**
- `fp_div` is the largest and slowest IP. Replace `a / b` with `a × recip(b)` when one reciprocal can be reused (normalization divides 4 values by the same `max − min`).
- Share the `exp` and `div` units between the two images and between sigmoid / tanh: `tanh(x) = (1 − e^(−2x)) / (1 + e^(−2x))` uses the same `exp` + `div` structure as `sigmoid(x) = 1 / (1 + e^(−x))`.
- Remove stages that cost a cycle but no hardware (HsuChiChen removed separate pooling / wait states).
- A pipelined MAC (multiplier → adder) shortens the critical path. With very low latency the schedule gets irregular; one big cycle counter that schedules every input is acceptable.
- "Shift register + systolic array" is a robust conv structure.
- Don't trust a borrowed PATTERN blindly: check every spec line yourself (for example "out = 0 when out_valid = 0").

**HsuChiChen's log (2023 Fall, area in µm²)**
| Version | Change | Area | Latency | Clock |
|---|---|---|---|---|
| v1 | Working | 2,217,136 | 34 | 50 ns |
| v2 | Remove pooling / wait states | 2,214,039 | 32 | 50 ns |
| v4 | Merge normalization + activation (+1 divider) | 2,498,924 | 27 | 50 ns |
| v5 | One 4×4 image buffer instead of two | 2,151,081 | 27 | 50 ns |
| v7 | Pipeline the L1 step (4 subtractors → 1) | 2,136,194 | 27 | 40 ns |
| v8 | 6-input add as 4 two-input adders | 2,117,520 | 27 | 40 ns |

## 4. Floating point in RTL simulation
- Waveform tools round FP values for display; the computation itself is exact IEEE.
- To check by hand, convert the 32-bit pattern: `0x3DB2A045` = `0011 1101 1011 0010 1010 0000 0100 0101` ≈ **0.08721975**.
- In PATTERN / Python: `struct.unpack('>f', bytes.fromhex('3db2a045'))`.

## 5. Lab04 in other semesters
| Semester | Title |
|---|---|
| 2021 Spring | Artificial Neural Network |
| 2022 Spring / 2024 Spring / 2024 Fall | CNN |
| 2023 Spring | Simple RNN |
| 2023 Fall | Siamese Neural Network (also reused for Lab08 low power) |

## 6. Takeaways
- FP IPs are huge. Count them before you write RTL; the IP count decides most of the area.
- Hide computation under the input phase; it's free latency.
- Pick the cycle time with the FOM in mind: a 20 % shorter clock is worth it only if area grows by less than ~20 %.
- This lab's network returns in Lab08 (clock gating), so a clean, well-structured version pays off twice.
