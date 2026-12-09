# Midterm Week: Exam Review (Weeks 1–7)

> 2023 Fall Week 8: study days, then the **midterm exam** (6 %, lecture content) and the **online test** (8 %) on Saturday. No new lecture. This page is my one-page review of Weeks 1–7; each item links back to the full note.

## 1. Flow and Folders (Weeks 1–2)
- Cell-based flow: spec → RTL → pre-sim → synthesis → gate-sim (SDF cell delays) → APR → post-sim (wire delays) → DRC / LVS → tape-out.
- Folder ↔ step: `01_RTL` VCS · `02_SYN` DC · `03_GATE` · `04_MEM` · `05_APR` Innovus · `06_POST`.
- PPA → lab FOMs: `Area`, `Area × Latency`, `Area × Latency × CT`, `Area² × Latency × CT`.

## 2. Verilog Rules That Get Tested (Weeks 2–3)
| Rule | Why |
|---|---|
| One signal ← one always block | Multiple drivers aren't synthesizable |
| `always @*` must assign on every path (`else`, `default`) | Otherwise **latch** |
| `=` in combinational, `<=` in sequential, never mixed | Race / wrong hardware |
| No `initial` in the design | Not synthesizable |
| Signed op needs **all** operands signed | One unsigned operand → unsigned operation |
| `if/else if` = priority chain, `case` = parallel mux | Timing |
| `$random % 7` can be negative; use `$urandom` / unsigned | Stimulus bugs |
| `==` gives X on X/Z; `===` doesn't | Use `===` in checkers |
| `` `timescale 1ns/100ps `` rounds 1.25 ns to 1.3 ns | Use enough precision |
| `generate for` = N instances; `for` = unrolled in one block | Structure vs loop |

## 3. Timing (Weeks 5, 7)
```
setup:  T + t_skew ≥ t_pcq + t_pd + t_setup      (clock period matters)
hold:   t_ccq + t_cd ≥ t_hold + t_skew            (clock period does NOT matter)
input delay  = t_clk→Q(ext) + T_C1               output delay = T_C4 + t_setup(ext)
```
- Setup fix: pipeline / less logic / slower clock. Hold fix: add delay (after CTS).
- Pipelining improves **throughput**; latency per item stays the same or grows. Ideal speed-up = number of stages if balanced.
- Reading `report_timing`: arrival (sum of increments) vs required (edge − setup) → slack.

## 4. Synthesis (Week 7)
| Topic | Key point |
|---|---|
| Synthesis | Translate (GTECH) + map + optimize |
| Libraries | target (map to), link (resolve refs incl. SRAM `.db`), synthetic (DesignWare) |
| Read | `analyze` + `elaborate` (parameters) vs `read_file` |
| Environment | PVT corner (synthesize slow), wire-load model (top / enclosed / segmented), drive / load |
| Constraints | Design rules (max tran / cap / fanout, from library) > optimization (clock, IO delay, max delay, false path) |
| Multiple instances | uniquify / dont_touch / ungroup (best QoR) |
| compile_ultra | Auto-ungroup, datapath optimization |

## 5. Memory and IP (Weeks 5–6)
- Soft (RTL) / firm (netlist) / hard (GDS) IP; DesignWare = operator inference or instantiation (`DW02_mult #(8,8)`, `DW_fp_*`).
- SRAM: synchronous, one access per port per cycle, WEB 0 = write; register the output; words × bits → address width ⌈log₂ words⌉.

## 6. Verification (Week 4)
- Preliminary (spec) → random → corner cases; directed vs random coverage curves.
- Task (timing control, not synthesizable) vs function (zero time, synthesizable).
- Event queue: active (`=`, RHS of `<=`, `$display`) → inactive (`#0`) → NBA update → monitor (`$strobe`, `$monitor`).

## 7. AXI (Lab03, MP)
- Transfer when VALID & READY both high; VALID never waits for READY.
- 5 channels: AR, R (read); AW, W, B (write). Burst length = AxLEN + 1; INCR burst; xLAST marks the last beat.

> Online test write-up: [[HW/Week 8_Online Test|Train Departure]].
