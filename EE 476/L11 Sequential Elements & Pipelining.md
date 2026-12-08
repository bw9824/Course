# Sequential Elements, Pipelining & Static Timing

> Note: the course folder has "L11 Contd" and "L11 Contd 2" only. The first part of the lecture (motivation, timing diagram, D-latch / SR-latch / master-slave FF circuit design) isn't in the folder — see L04 §10–11 for the latch & flip-flop basics.

## 1. Nomenclature
| Symbol | Meaning |
|---|---|
| t_DQ | Data-to-Q delay (stable CLK, latch transparent) |
| t_CQ | Clock-to-Q delay (stable D) |
| t_DC | Time from the D change to the latching clock edge |
| t_pcq / t_ccq | **Propagation** (max) / **contamination** (min) clock-to-Q |
| t_pd / t_cd | Max / min combinational logic delay |
| t_setup / t_hold | Setup / hold time |

## 2. More on Setup & Hold
**Charge-based latch example**: loaded transmission gate (the inverter in front represents the previous driver, not part of the latch).
- Not a great design: (1) **unbuffered output**, (2) **leakage** may destroy the latched state.
- **Setup violated**: data arrives too late to fully charge/discharge Q.
- **Hold violated**: the **next** data arrives too early and damages the already latched Q.

**Buffered latch — self-correction** (when violating setup time)
- G1 turns off → drive strength on the charge path decreases (R1 ↑).
- G4 turns on → drive strength on the discharge path increases (R4 ↓).
- The retaining inverter G3 may **win** over G1 and pull Q back to the retained state → **write fails**.
- A large enough t_DC lets the inverter loop resolve to the **correct** value. Increasing t_DC accelerates this "resolution" and reduces t_CQ; in other words, **decreasing t_DC increases t_CQ** — the "**pushout**" effect.
- Below a threshold, the loop resolves to the **previous** value.

![EE476_L11_pushout|750](Picture/EE476_L11_pushout.png)

| | Defined by | Not defined by |
|---|---|---|
| **t_setup** | The point of **negative unit gain** on the t_DC − t_CQ pushout curve | "Latching the correct value" (t_CQ → +∞ there); minimum t_CQ (t_setup → +∞) |
| **t_hold** | The time it takes to resolve **back to the previous value** | "Staying at previous value" (t_CQ → +∞); minimum t_CQ (t_hold → −∞) |
- Setup check: `t_DC > t_setup`. Hold check: `t_CD,next > t_hold`. **t_hold can be negative.**

## 3. Pipelining
How to pipeline this into 2 stages? (gate delays in ps)

![EE476_L11_pipeline|850](Picture/EE476_L11_pipeline.png)
1. Compute max delay: `t_pd1 = 8+8+12+12+20+18 = 78`, `t_pd2 = 15+25+15+8+7+10 = 80` → **t_max = 80**.
2. Per-stage max delay `t = t_max / n = 80/2 = 40`.
3. Use the per-stage delay **as a hint**, then **min-max** all the new stage delays (all paths cut at the same register boundary).

| Stages | Best max stage delay | Why |
|---|---|---|
| 2 | **40** | P1: `8+8+12+12 = 40 │ 20+18 = 38`; P2: `15+25 = 40 │ 15+8+7+10 = 40` |
| 3 | **40** > 80/3 | Any 3-way cut of P2 still has a stage ≥ 40 (e.g. `15 │ 25 │ 15+8+7+10`) |
| 4 | **25** > 80/4 | P2: `15 │ 25 │ 15+8 │ 7+10` |
| 8 | ✗ can't do | Only 6 gates per path. Adding inverters may increase total delay (recall inverter-chain sizing); diminishing returns |

**Pipelining summary — challenges**
1. **Granularity**: cannot chop up the critical path indefinitely.
2. **Register & clocking tax** (not a terminology!): t_setup, t_clk2q, t_clk-uncertainty, t_clk-skew per stage.
3. **Hold fix** may be required → buffer insertion → may increase max delay.
4. **Area and power** overheads of the added circuits.
5. May require **logic changes**, sometimes significantly.
- Practice: Final exam 2024, Q4.

## 4. Static Timing Analysis: Max (Setup) Constraint
![EE476_L11_setup_hold|850](Picture/EE476_L11_setup_hold.png)
```
t_arrival,clk_capture − t_arrival,D > t_setup
⇒ T_clk − (t_pcq + t_pd) > t_setup
t_setup-slack = T_clk − t_pcq − t_pd − t_setup  > 0
⇒ T_clk,min = t_pcq + t_pd + t_setup
```

## 5. Min (Hold) Constraint
```
t_arrival,D − t_arrival,clk_capture-prev > t_hold
(t_ccq + t_cd) − 0 > t_hold
t_hold-slack = t_ccq + t_cd − t_hold  > 0
```
- Prevents F2 from capturing data that F1 launched **in the same clock cycle**!!
- **T_clk doesn't appear** → slowing the clock cannot fix a hold violation.

## 6. Clock Jitter
- Applies to **ALL clock sinks** independently and to **ALL clock cycles** independently (±½ t_jitter per edge).
```
t_setup-slack = (T_clk ± ½t_jitter) − (±½t_jitter + t_pcq + t_pd) − t_setup
              = T_clk − t_pd − (t_pcq + t_jitter + t_setup)        ← pipelining (sequencing) overhead
t_hold-slack  = (±½t_jitter + t_ccq + t_cd) − (±½t_jitter) − t_hold
              = t_ccq + t_cd − t_jitter − t_hold
```

## 7. Clock Skew & Time Borrowing
- Applies to **one pair** of clock sinks (and all cycles independently): `t_skew = t_arrival,clk_capture − t_arrival,clk_launch`.
```
t_setup-slack = T_clk + t_skew − t_pd − (t_pcq + t_jitter + t_setup)
t_hold-slack  = t_ccq + t_cd − t_skew − t_jitter − t_hold
```
| Skew | Setup | Hold |
|---|---|---|
| Positive (capture clock later) | **Helps** | **Hurts** |
| Negative | Hurts | Helps |

![EE476_L11_skew|850](Picture/EE476_L11_skew.png)
- **Time borrowing**: allocate t_skew across pipeline stages to accommodate **imbalanced stage delays** (delay CLK1 by τ → stage 1 gets T + τ, stage 2 gets T − τ).

## 8. Hold Fix
- Reduce clock skew.
- **Insert buffer cells** on the short path — may sometimes hurt max timing.

![EE476_L11_hold_fix|650](Picture/EE476_L11_hold_fix.png)

## 9. PVT Corners (Variations and Operating Conditions)
- Transistor performance varies device-to-device and over time → **Process–Voltage–Temperature corners** capture these variations; various models incl. best/worst-case and statistical analyses.

| Variation | Examples |
|---|---|
| **P**rocess | Oxide thickness, transistor size, doping concentration … |
| **V**oltage | IR drop, crosstalk, … |
| **T**emperature | Higher temperature → lower mobility (typically!) → slower |

## 10. Metastability
- Intrinsic to **every** latch & flip-flop: if D changes right at the edge, the cross-coupled loop sits near its **metastable point** (A = B = V_m) and takes an unbounded time to resolve to Q ⇐ Q_prev or Q ⇐ D.
- ⚠️ Don't confuse the metastable point with the inversion point of a single inverter.
- Typically measured by **mean time between failures** (the higher the merrier), which also depends on clock frequency:
```
MTBF = T_c · e^((T_c − t_setup)/τ_s) / (N · T_0)
```
| | |
|---|---|
| T_c | Clock period |
| N | Number of asynchronous events expected per second |
| T_0, τ_s | Intrinsic timing characteristics of a specific latch/flip-flop |

## 11. Asynchronous Signals & Clock Domain Crossing (CDC)
- External events (user inputs: reset, button push, …) — unpredictable arrival time, **not verifiable with static timing analysis**.
- CDC is defined between a pair of launch–capture clocks:

| Relationship | Description |
|---|---|
| **Synchronous** | Same clock source (same frequency & phase), but skew/jitter exist |
| **Mesochronous** | Same frequency & phase, but large skew (e.g. > 1 cycle) possible |
| **Plesiochronous** | Same **nominal** frequency, different clock sources → unknown/varying phase; frequency may drift a little from nominal |
| **Asynchronous** | Different clock sources, unknown frequency/phase differences |

## 12. Synchronizer
- "Synchronize" a signal = take an async input and produce a sync output.
- Simplest: multiple flip-flops, e.g. a **2-stage synchronizer**: F1's metastability voltage is almost guaranteed to differ from that of F2, so F2 takes shorter to resolve. **More stages = faster resolution** (higher MTBF).
- Typically specially designed gates with higher small-signal gains around metastability.
- Typical uses: **synchronizing an async reset** signal, **CDC**.

![EE476_L11_sync_meta|850](Picture/EE476_L11_sync_meta.png)

## 13. Flip-Flop Variants
```systemverilog
// Synchronous active-low reset
always_ff @(posedge clk)
begin
  if (~reset) begin
    Q <= 'b0;
  end else begin
    Q <= D;
  end
end

// Asynchronous active-low reset
always_ff @(posedge clk or negedge reset)
begin
  if (~reset) begin
    Q <= 'b0;
  end else begin
    Q <= D;
  end
end

// Enabled flip-flop
always_ff @(posedge clk)
begin
  if (en) begin
    Q <= D;
  end
end
```
- Enabled FF implementations: **multiplexer design** (mux feeds Q back when en = 0) or **clock-gating design** (AND en into the clock — see L09).

**Multi-bit flip-flop** (e.g. bits share the clock network)
- ✅ Reduced area & power; lower & controlled clock skew.
- ❌ Routing restrictions.

> 💡 Async reset: assert asynchronously, but **de-assert through a synchronizer** — otherwise reset release itself can cause metastability.
