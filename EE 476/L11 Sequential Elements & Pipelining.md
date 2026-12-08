# Sequential Elements, Pipelining & Static Timing

## Big Picture
- Setup and hold are defined from the **t_DC → t_CQ "pushout" curve** of a latch, not from "did it latch the right value".
- **Pipelining** cuts the critical path with flip-flops — limited by **granularity** and the **sequencing overhead** (t_pcq + t_setup + jitter).
- STA = two checks per FF pair:
  - **Setup (max)**: `T_clk + t_skew − t_pd − (t_pcq + t_jitter + t_setup) > 0` → limits frequency.
  - **Hold (min)**: `t_ccq + t_cd − t_skew − t_jitter − t_hold > 0` → independent of T_clk, **fatal if violated**.
- Async inputs → **metastability** → use a **synchronizer** (2+ flops). Reset / enable / multi-bit FF variants.

> Note: the slide files here start mid-lecture ("More on Setup & Hold"); the earlier part (motivation, timing diagram, D-latch / SR-latch / master-slave FF designs) is not in the folder. See L04 §10–11 for the latch/FF basics.

---

## 1. Nomenclature
| Symbol | Meaning |
|---|---|
| t_DQ | Data-to-Q delay (latch transparent, clk stable) |
| t_CQ | Clock-to-Q delay (D stable) |
| t_DC | Time from D change to the latching clock edge |
| t_pcq / t_ccq | **Propagation** (max) / **contamination** (min) clock-to-Q |
| t_pd / t_cd | Max / min combinational logic delay |
| t_setup / t_hold | Setup / hold time |

## 2. Setup & Hold — What Really Happens
**Charge-based latch** (loaded transmission gate): bad design — unbuffered output, and leakage can destroy the state.
- **Setup violated**: data arrives too late → not enough time to fully charge/discharge Q.
- **Hold violated**: next data arrives too early → corrupts the just-latched Q.

**Buffered latch (with keeper loop) — self-correction**
- If setup is violated: as clk closes, the input path weakens (G1 turns off, R1 ↑) while the keeper (G3/G4) strengthens → the keeper may **pull Q back** to the old value → **write fails**.
- A large enough t_DC lets the inverter loop resolve to the **new** value.

**Pushout effect**
```
t_CQ
 ↑   │╲
 │   │ ╲            Resolves to Q ← D (new)
 │   │  ╲___________
 │   │
 └───┴──────────────→ t_DC
  ↑ threshold: below it, loop resolves back to Q_prev
```
- Smaller t_DC (data closer to the edge) → **larger t_CQ**.

**Definitions**
| | Defined by | Not defined by |
|---|---|---|
| **t_setup** | Point where the t_DC–t_CQ pushout curve has slope **−1** | "Latches correctly" (t_CQ → ∞ there) or min t_CQ (t_setup → ∞) |
| **t_hold** | Time for the loop to resolve **back to the previous** value | "Stays at previous value" or min t_CQ |
- Setup check: `t_DC > t_setup`. Hold check: `t_CD,next > t_hold`. **t_hold can be negative.**

## 3. Pipelining Example
Two paths between launch and capture FFs (gate delays in ps):
```
Path 1:  8 → 8 → 12 → 12 → 20 → 18     = 78
Path 2: 15 → 25 → 15 →  8 →  7 → 10     = 80   ← critical (t_max)
```
1. Compute max delay: **t_max = 80**.
2. Ideal per-stage delay = t_max / n (2 stages → 40).
3. Use it as a **hint**, then **min-max** the resulting stage delays (all paths must be cut at the same pipeline boundary).

| Stages | Best max stage delay | Cut example |
|---|---|---|
| 2 | **40** | P1: `8+8+12+12 = 40 │ 20+18 = 38`; P2: `15+25 = 40 │ 15+8+7+10 = 40` |
| 3 | 40 (> 80/3) | Any 3-way cut of P2 has a stage ≥ 40 (e.g. `15 │ 25 │ 15+8+7+10`) — no gain over 2 stages |
| 4 | 25 (> 80/4) | P2: `15 │ 25 │ 15+8 │ 7+10` |
| 8 | ✗ impossible | Only 6 gates per path; adding buffers adds delay |

**Challenges**
1. **Granularity** — can't cut a critical path indefinitely; diminishing returns.
2. **Register & clocking tax** — t_setup, t_clk2q, clock uncertainty (jitter), skew per stage.
3. **Hold fixes** — buffers on short paths may hurt max timing.
4. **Area & power** overhead of extra flops.
5. May require (significant) **logic changes**.

## 4. Max (Setup) Constraint
```
t_arrival,clk_capture − t_arrival,D > t_setup
T_clk − (t_pcq + t_pd) > t_setup
setup slack = T_clk − t_pcq − t_pd − t_setup > 0
⇒ T_clk,min = t_pcq + t_pd + t_setup
```

## 5. Min (Hold) Constraint
```
t_arrival,D − t_arrival,clk_capture,prev > t_hold
t_ccq + t_cd − 0 > t_hold
hold slack = t_ccq + t_cd − t_hold > 0
```
- Prevents F2 from capturing data that F1 launched **in the same clock edge**.
- **T_clk doesn't appear** → you can't fix hold by slowing the clock.

## 6. Clock Jitter
- Edge-to-edge time variation; applies to **every sink and every cycle independently** (±½ t_jitter per edge).
```
setup slack = T_clk − t_pd − (t_pcq + t_jitter + t_setup)     ← "sequencing overhead"
hold  slack = t_ccq + t_cd − t_jitter − t_hold
```

## 7. Clock Skew
- Spatial difference in clock arrival between **one pair** of sinks: `t_skew = t_clk,capture − t_clk,launch`.
```
setup slack = T_clk + t_skew − t_pd − (t_pcq + t_jitter + t_setup)
hold  slack = t_ccq + t_cd − t_skew − t_jitter − t_hold
```
| Skew | Setup | Hold |
|---|---|---|
| Positive (capture clock late) | **Helps** | **Hurts** |
| Negative | Hurts | Helps |

## 8. Time Borrowing (Useful Skew)
- Intentionally delay a capture clock by τ (e.g. a buffer on CLK1) → stage 1 gets T_clk + τ, stage 2 gets T_clk − τ.
- **Allocate skew across stages** to balance uneven pipeline stage delays.

## 9. Hold Fix
- Reduce clock skew.
- **Insert buffer cells** on the short path (may hurt max timing if that logic is shared).

## 10. PVT Corners
- Transistor performance varies device-to-device and over time.
| Variation | Examples |
|---|---|
| **P**rocess | Oxide thickness, transistor size, doping |
| **V**oltage | IR drop, crosstalk |
| **T**emperature | Higher T → lower mobility (typically) → slower |
- Analyses: best/worst-case corners, statistical models. Setup checked at slow corner, hold at fast corner.

## 11. Metastability
- If D changes right at the edge, the latch node sits near the **metastable point** of the inverter loop (not the same as the inversion point) and takes arbitrarily long to resolve.
- Intrinsic to every latch/FF; quantified by **MTBF** (higher = better):
```
MTBF = T_c · e^((T_c − t_setup)/τ_s) / (N · T_0)
```
| | |
|---|---|
| T_c | Clock period |
| N | Async events per second |
| T_0, τ_s | Intrinsic timing parameters of the flop |
- MTBF grows **exponentially** with the time allowed to resolve.

## 12. Asynchronous Signals & CDC
- External events (reset, button presses) — arrival time unknown, can't be verified with STA.
- **Clock domain crossing (CDC)** between launch/capture clocks:

| Relationship | Description |
|---|---|
| Synchronous | Same source, same freq & phase (skew/jitter only) |
| Mesochronous | Same freq & phase, but skew may exceed 1 cycle |
| Plesiochronous | Same nominal freq, different sources → drifting phase |
| Asynchronous | Different sources, unknown freq/phase |

## 13. Synchronizer
- Simplest: **2-stage flop chain**. F1 may go metastable; its output level is almost certainly not exactly F2's metastable point → F2 resolves quickly. More stages = higher MTBF.
- Real designs use special flops with high small-signal gain near metastability.
- Typical uses: **async reset synchronization**, CDC.

## 14. Flip-Flop Variants
```systemverilog
// Synchronous active-low reset
always_ff @(posedge clk) begin
  if (~reset) Q <= '0;
  else        Q <= D;
end

// Asynchronous active-low reset
always_ff @(posedge clk or negedge reset) begin
  if (~reset) Q <= '0;
  else        Q <= D;
end

// Enabled flip-flop (mux feedback, or clock gating – see L09)
always_ff @(posedge clk) begin
  if (en) Q <= D;
end
```
**Multi-bit flip-flop** (several bits share one clock network)
- ✅ Less area & power, lower and more controlled skew.
- ❌ Routing restrictions.

> 💡 Async reset: assert asynchronously, but **de-assert synchronously** (through a synchronizer) — otherwise reset release itself can cause metastability.
