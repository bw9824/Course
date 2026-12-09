# Low-Power Design, Clock Gating, PrimeTime Power, Sequential Equivalence Checking

> **Source:** 2023 Fall Lecture 08 *Low Power Design*, *Introduction to Power Simulation Using PrimeTime*, *Sequential Equivalency Checking with JasperGold* (TA Hsien-Chi Peng). Exercise: [[Lab/Week 10_Lab 08|Lab08 Low-Power SNN]]. Midterm Project due this week.

## 1. Why Low Power
- More power → higher temperature → less reliability (can permanently damage the chip); battery life for portable devices.

## 2. Where Power Goes
```
P_total   = P_static + P_dynamic
P_static  = I_leakage × V_dd             (sub-threshold ≫ reverse-bias, gate leakage)
P_dynamic = α × (P_switching + P_short-circuit),   P_switching = C_L × V_dd² × f
```
| Component | Cause | Reduce by |
|---|---|---|
| Sub-threshold leakage | Transistor not fully off; grows with temperature and lower V_t | High-V_t cells, lower V_dd, power gating |
| Gate / reverse-bias leakage | Thin oxide / junctions | Process choice |
| Switching | Charging C_L each toggle | Lower **V_dd** (quadratic), less C, fewer toggles (**α**) |
| Short-circuit | PMOS and NMOS both on during slow edges | Balanced, sharp rise/fall times |
- At RTL, the knob you own is **α (switching activity)**: clock gating, data gating, avoiding useless toggles.

## 3. Techniques by Level
| Technique | Saves | Cost / issue |
|---|---|---|
| **Multi-V_t** | Leakage: high-V_t cells off the critical path, low-V_t only where speed is needed | Library support |
| **Multi-voltage** (SVS, MVS, **DVFS**) | Dynamic (V²): run non-critical blocks at lower V_dd | **Level shifters** between domains; DVFS raises V before f and lowers f before V |
| **Power gating** | Leakage of idle blocks (sleep mode) | Power switches, **isolation** cells (clamp outputs of the off block), **retention** registers, a power-control sequencer |
| Pipelining / parallelism | Same throughput at lower f or V_dd | More area |
| **Clock gating** | Clock-tree and register switching | Glitch-free gating cell, careful enable logic |

## 4. Clock Gating
![NYCU_ICLAB_W10_clock_gating|850](HW/Picture/NYCU_ICLAB_W10_clock_gating.png)

**Two styles (from the slides)**
| | Gated clock, bypass data (ASIC) | Bypass clock, gated data (FPGA) |
|---|---|---|
| How | `GATED_OR` cell stops the clock when `G_sleep = 1` | Clock always runs; `if (!G_chk_en)` blocks updates |
| Saves | Clock pin + register power | Only downstream data toggling |
| Equivalence | The two must use the **same** condition | |

```verilog
`ifdef SUPPORT_POWER_DOWN
  wire G_sleep = ~(reset | ctrl1 | ~ctrl2);      // = NOT(any update condition)
  wire G_clock;
  GATED_OR GATED_G (.CLOCK(clock), .SLEEP_CTRL(G_sleep), .CLOCK_GATED(G_clock));   // Lab08: SLEEP_CTRL = G_sleep & cg_en
`else
  wire G_clock = clock;
`endif
always @(posedge G_clock) begin                   // data path unchanged
  if (reset)       ...
  else if (ctrl1)  ...
  else if (~ctrl2) ...
end
```
- `G_sleep` must be **exactly** the complement of the block's update condition. Otherwise the gated and ungated designs differ, and SEC fails.
- Generate the sleep signal from a flip-flop on ↑clk. With OR gating it then changes while the clock is **high**, which is glitch-free.
- **OR gating is preferred**: the gated clock rests high, so the FF's master latch doesn't toggle with D; with AND gating it rests low and the master latch keeps toggling.
- Put the gate in its own module and `set_dont_touch` it, so DC doesn't merge it with other logic.
- Placement: gating near registers = fine-grained control, harder skew; gating high in the tree = turns off a whole sub-tree, simpler skew, less area.

## 5. Measuring Power with PrimeTime PX
- Flow: synthesized netlist + SDF + **switching activity** from gate-level simulation (`.fsdb`) → `pt_shell` power analysis → report (internal, switching, leakage, total).
- In Lab08: `04_PTPX/01_run_ptpx` (no gating) and `02_run_cg_ptpx` (gating on) → `Report/SNN_POWER`, `Report/SNN_CG_POWER`. More patterns = more accurate activity, but a bigger `.fsdb`.

## 6. Sequential Equivalence Checking (SEC)
| | CEC / LEC | SEC |
|---|---|---|
| Question | Same function at outputs **and every state element**? | Same behavior at the **outputs** over time? |
| Needs matching registers | Yes | No |
| Works after | Synthesis, small ECOs | Clock gating, retiming, pipelining, re-partitioning |

![NYCU_ICLAB_W10_sec|750](HW/Picture/NYCU_ICLAB_W10_sec.png)

- **Miter**: connect SPEC and IMP to the same unconstrained inputs and prove the outputs are always equal → replaces weeks of regression simulation.
- JasperGold flow: `check_sec -setup` (compile both, build miter, auto-map inputs / outputs / black boxes) → `-interface` (sanity check) → `-generate_verification` → `-prove` → `-signoff`.
- Recommended use: refine a verified golden RTL step by step (pipeline → retime → clock gating), proving each step with SEC. Clock gating is the classic "sweet spot".
