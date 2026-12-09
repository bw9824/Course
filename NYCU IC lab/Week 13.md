# Functional Formal Verification with JasperGold (SVA, coverage, ABVIP, scoreboard)

> **Source:** 2023 Fall Lecture 11 *Functional Formal Verification with Cadence JasperGold*. Exercise: [[Lab/Week 13_Lab 11|Lab11 formal bug hunt (bonus)]]. Builds on the SVA of [[Week 12]] and the SEC flow of [[Week 10]].

## 1. Verification Methods
| Method | Covered in |
|---|---|
| RTL simulation with testbench | Lab03, Lab10 |
| **Formal verification** | This week (and SEC in Lab08) |
| Power-aware simulation, emulation / FPGA prototyping, static timing | Other labs / industry |

## 2. What Formal Does
![NYCU_ICLAB_W13_formal|850](HW/Picture/NYCU_ICLAB_W13_formal.png)

- At every cycle formal tries **all** values on inputs and undriven wires, and all values of uninitialized registers in the first cycle. It is like `$random` everywhere, but exhaustive.
- Three kinds of properties drive it:

| Directive | Meaning to the tool |
|---|---|
| `assert property` | Must never fail → Proven or CEX |
| `cover property` | Show me a trace where this happens → Covered or Unreachable |
| `assume property` | Only consider stimulus where this holds (input constraints) |
- **Over-constraining** (too many / wrong assumes) hides real bugs. Check covers are still reachable.
- **Undetermined** = bounded proof: safe for N cycles from reset. Good enough if N exceeds the design's sequential depth.

## 3. SVA for Formal (the small useful subset)
| Need | SVA |
|---|---|
| if…then, same cycle | `A \|-> B` |
| if…then, next cycle | `A \|=> B` |
| within N cycles | `A \|-> ##[1:N] B` |
| eventually | `A \|-> ##[0:$] B` (liveness) |
| repetition | `A [*3]`; "not twice in a row": `not (A [*2])` |
| at most one hot | `$onehot0({g0, g1, g2})` |
| count | `$countones(valid & dirty) <= 4` |
| history | `$past(x)`, `$stable(x)`, `$rose(x)`, `$fell(x)` |
- Write the intent in plain language first: "A and B never high together", "after X, Y within N cycles".
- **Glue logic**: small Verilog trackers (flags, counters, FIFOs) that make properties simple. Formal treats them like any other logic. Example (SOP/EOP packets): keep an `in_packet` flag; then `vld && eop |-> in_packet || sop`, `vld && sop |-> !in_packet`, `in_packet |-> vld`.
- **Nondeterministic constant**: an undriven `wire [7:0] DVAL` with `assume property (DVAL == $past(DVAL))`. Formal tries every value, so a single property checks data integrity for all data:
```systemverilog
assert property (REQ && ACK && DATA_IN == DVAL |-> ##[0:$] CS && WR && DATA_OUT == DVAL);
```

## 4. JasperGold Tcl Flow
```tcl
clear -all
analyze -sv bridge.sv top.sv          ;# compile
elaborate -top top                    ;# build hierarchy
clock clk
reset !rst_n
assume ...                            ;# legal inputs (or stopat ... for cut points)
prove -all                            ;# run engines on asserts and covers
```
- Run: `jg` (GUI), `jg run.tcl`, `jg -batch run.tcl`.
- Double-click a CEX to get its waveform. Debug it like a simulation failure.

## 5. Formal Coverage
| Kind | Question |
|---|---|
| Stimuli coverage | Is the code **reachable** under my assumptions? (catches over-constraint) |
| Checker coverage, COI | Is the code in the **cone of influence** of some assertion? (holes = unchecked logic) |
| Checker coverage, proof | Is it covered by full or bounded proofs? |
- `check_cov -measure`, then `check_cov -report` or the Coverage Summary view.

## 6. ABVIP and Scoreboard
- **ABVIP** (Assertion-Based Verification IP): a ready-made set of protocol assertions, for example for AMBA AXI. It runs as master, **slave**, or monitor; connect it in a top module or with `bind`, and configure it with `defparam`.
- **Jasper scoreboard** (`jasper_scoreboard_3`): watches DUV input and output data and catches **dropped, duplicated, reordered, or corrupted** packets. Key parameters: `CHUNK_WIDTH`, `IN_CHUNKS`, `OUT_CHUNKS`, `SINGLE_CLOCK`, `ORDERING` (`JS3_IN_ORDER` / `JS3_OUT_OF_ORDER`), `MAX_PENDING`. Run `jasper_scoreboard_3 -init` before analyzing files that use the `JS3_*` macros.
