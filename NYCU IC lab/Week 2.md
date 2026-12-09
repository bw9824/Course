# Cell-Based Design Flow, Verilog Basics, Combinational Circuits

> **Source:** 2023 Fall Lecture 01 *Cell Based Design & Combinational Circuit* (TA Lin-Hung Lai). Exercise: [[Lab/Week 2_Lab 01|Lab01 Supper MOSFET Calculator]].

## 1. Why Build Hardware?
- **Profiling** = measure where a program spends its time. Move only the hot spot into hardware.
- Example: steps (1)–(4), 1000 runs take 100 s; step (3) is O(n²) and takes 70 s. Put (3) into an ASIC that is 100× faster: 0.7 s compute + 0.3 s communication → total **31 s**.

![NYCU_ICLAB_W2_profiling|700](HW/Picture/NYCU_ICLAB_W2_profiling.png)

| | ASIC | FPGA |
|---|---|---|
| What | Dedicated datapath + controller, fabricated | Reprogrammable logic in the field |
| Speed / power | Best | Lower |
| Cost / time | Mask cost, months to fabricate | No fabrication; limited routing resources |

## 2. Full-Custom vs Cell-Based
| | Cell-based | Full-custom |
|---|---|---|
| Building blocks | Pre-designed **standard cells** + macros (SRAM, IP) | Every transistor by you |
| Pro | **Fast** design, lower risk | Full design freedom (large designs, best PPA) |
| Con | Less freedom | Slow |
| Course focus | ✔ | ✗ |

![NYCU_ICLAB_W2_flows|750](HW/Picture/NYCU_ICLAB_W2_flows.png)

**Cell-based flow step by step**

| Step | Input → output | Tool | Check |
|---|---|---|---|
| RTL design | Spec → Verilog | editor | — |
| Pre-sim (RTL sim) | Verilog + PATTERN | VCS / irun + nWave/Verdi | Function correct? |
| Synthesis | RTL → **gate-level netlist** | Design Compiler | Area, critical path, `.sdf` delays |
| Gate-sim | Netlist + SDF | VCS | Still correct **with cell delays**? |
| APR | Netlist → layout | Innovus | Floorplan → placement → routing |
| Post-sim | Layout netlist + SDF | VCS | Correct **with wire delays**? |
| Verification | Layout | Calibre | **DRC** (design rules), **LVS** (layout vs schematic) |
| Tape-out | GDSII → foundry | — | Fabrication, packaging, testing |

- Analogy from the slides: RTL = plan the furniture; synthesis = pick furniture from a catalog (the cell library datasheet); P&R = place it in the room; fabrication = build the room.
- **DesignWare** = Synopsys IP library (adders, multipliers, FP units…). Datasheets: `evince .../dw/doc/datasheets/dw01_add.pdf`.

## 3. HDL Mindset
- Verilog **describes hardware**: imagine the circuit first, then write code. All modules and all `always` / `assign` blocks run **in parallel**, not top to bottom like software.

**Naming conventions**
| Rule | Example |
|---|---|
| Signals lowercase, constants UPPERCASE | `data_in`, `CYCLE` |
| `clk` / `rst` substrings | `clk`, `rst_n` |
| Suffix `_n` active-low, `_z` tri-state, `_a` async | `rst_n` |
| FSM current / next state | `state_cs`, `state_ns` |
| Same name for a signal and the port it connects to | `.data(data)` |

- Identifiers are case-sensitive and cannot start with a digit (`12_reg` is illegal).

## 4. Data Types
**4-value logic:** `0`, `1`, `X` (unknown), `Z` (high-impedance / floating). **Avoid X and Z in your design.**

| | `wire` | `reg` |
|---|---|---|
| Default value | Z | X |
| Assigned by | `assign` (continuous) | `always` / `initial` (procedural) |
| Typical use | Port connections, combinational logic | Outputs of always blocks |
| Is it a flip-flop? | No | **Only if** assigned in `always @(posedge clk)` |

```verilog
reg C;
always @(*)          C = a + b;    // reg, but pure combinational (no FF)
always @(posedge clk) C <= a + b;  // reg that becomes a flip-flop
```
- **Arrays** (`reg [7:0] mem [0:1023]`) are bad for back-end verification → use a **memory macro** (Week 6) instead of big register arrays.

## 5. Ports and Instances
| Port | Inside the module | Connected from outside |
|---|---|---|
| `input` | wire only | wire or reg |
| `output` | wire or reg | wire only |
| `inout` | wire only | wire only (tri-state) |

```verilog
FA U01 (A, B, CIN, SUM, COUT);                                   // by order: fragile
FA U01 (.a(A), .b(B), .cin(CIN), .sum(SUM), .cout(COUT));        // by name: use this
```

## 6. Numbers and Operators
**Format `<size>'<base><value>`**
| Literal | Stored as | Note |
|---|---|---|
| `4'd10` | 1010 | |
| `6'hca` | 00 1010 | Too many bits → **left bits truncated** |
| `6'ha` | 00 1010 | Too few → zero-filled |
| `12'hz` | zzzz zzzz zzzz | Z / X fill with Z / X |
| `11` | 32'd11 | Default = 32-bit decimal |
| `-8'd3` ✔ / `8'd-3` ✗ | | Minus goes in front |

- Signed: `wire signed [7:0] a;` (2's complement). **If any operand is unsigned, the whole expression is unsigned.** A common bug when you expect a negative result.
- Shifts: `>>` / `<<` logical (fill 0); `>>>` / `<<<` arithmetic (sign-fill, for `signed` only). `4'b1000 >>> 2 = 4'b1110`.

| Group | Operators | Result |
|---|---|---|
| Bitwise | `~ & \| ^ ~^` | vector |
| Logical | `! && \|\|` | 1 bit |
| Reduction | `&a ~&a \|a ~\|a ^a` | 1 bit (e.g. `^a` = parity) |
| Equality | `== !=` | X if any bit is X/Z |
| Case equality | `=== !==` | Always 0/1 (use in PATTERN) |
| Concatenation | `{b, c}`, `{2{c}}` | `{b[3:0],1'b0}` = `b << 1` |

## 7. Conditional Description
| Construct | Hardware | Use when |
|---|---|---|
| `if / else if` | **Priority** chain of muxes | Inputs arrive at different times; priority is required |
| `case` | One wide mux | No priority needed (usually faster) |
| `? :` | 2:1 mux | In `assign` |

![NYCU_ICLAB_W2_if_vs_case|750](HW/Picture/NYCU_ICLAB_W2_if_vs_case.png)

## 8. Coding Style Rules (Synthesizable Design)
1. **One signal = one always block.** Two blocks driving `A` = multiple drivers → not synthesizable.
2. **No `initial` in the design**. `initial` is for PATTERN only.
3. **No combinational loops** (`A = B; B = A;`).
4. **Assign every output on every path** of `always @*` (add `else` / `default`), otherwise you get a **latch**.

![NYCU_ICLAB_W2_latch|750](HW/Picture/NYCU_ICLAB_W2_latch.png)

- Blocking vs non-blocking: `always @*` with assignments in **topological order** using `=`; `assign` statements can be in any order.

## 9. Simulation Environment
![NYCU_ICLAB_W2_testbed|650](HW/Picture/NYCU_ICLAB_W2_testbed.png)

```verilog
`timescale 1ns/10ps
`include "MUX2_1.v"
`include "PATTERN.v"
module TESTBED;
  wire out, a, b, sel;
  MUX2_1  mux (.out(out), .a(a), .b(b), .sel(sel));
  PATTERN pat (.out(out), .a(a), .b(b), .sel(sel));
endmodule
```
- Run: `irun TESTBED.v -define RTL -debug` (later labs: `./01_run_vcs_rtl`). Waveform: `nWave &` / Verdi; `Shift+L` reloads the FSDB.
- Dump waveforms in PATTERN: `$fsdbDumpfile("x.fsdb"); $fsdbDumpvars;` (`$fsdbDumpMem` for arrays).
- Stuck simulation: `Ctrl+C` suspends, `jobs` lists jobs, `kill %N` ends one.

## 10. Lab01 Performance Hints (from past students)
- Lab01 is single-cycle combinational; the score is **area**. A long critical path forces DC to use big, fast cells, so shortening the path also saves area.
- Share arithmetic units, and use `case` instead of priority `if` chains where priority isn't needed.
