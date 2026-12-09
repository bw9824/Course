# SystemVerilog I: Design Constructs (types, arrays, struct/enum/union, always_*, interface)

> **Source:** 2023 Fall Lecture 09 *Introduction to SystemVerilog & Advanced Testbench* (Jui-Huang Tsai). Exercise: [[Lab/Week 11_Lab 09|Lab09 Tea House]]. Verification half (OOP, randomization) continues in [[Week 12]].

## 1. Why SystemVerilog
- IEEE 1800, "the third generation of Verilog", fully backward compatible with Verilog-2001.
- One language for both design and verification teams; higher abstraction for reuse; testbenches grow fastest, so they need OOP, randomization, coverage, and libraries such as UVM.
- IClab file split from now on: `TESTBED.sv` (connects, clock, dump) · `PATTERN.sv` (program: stimulus, checks, assertions, coverage) · design `.sv` · `INF.sv` (interface) · `Usertype_BEV.sv` (types package).

## 2. Data Types
| Type | States | Default | Use |
|---|---|---|---|
| `logic` (= `reg`) | 4 (0 1 X Z) | X | **Almost all RTL**; works in `assign` and procedural blocks |
| `bit`, `byte`, `shortint`, `int`, `longint` | 2 (0 1) | 0 | Testbench; `int` for `for` loop counters |
| `integer` | 4 | X | Verilog-2001 legacy |
- Synthesis treats 2-state types as 4-state. In RTL they can hide X problems and cause simulation/synthesis mismatches.

## 3. Packed vs Unpacked Arrays
![NYCU_ICLAB_W11_arrays|850](HW/Picture/NYCU_ICLAB_W11_arrays.png)

## 4. User-Defined Types
| Construct | What it is | Example |
|---|---|---|
| `typedef` | A name for a type | `typedef logic [6:0] Score;` |
| `struct` | Group of fields (like a C struct; use `packed` to make it one vector) | `student A1; A1.Math[1] = 87;` |
| `enum` | Named values; illegal assignments are caught | `typedef enum logic [2:0] {IDLE, READ, CALC} state_t;` |
| `union` | One storage, several views | 6 bits seen as `A[2:0]` (2-bit chunks) or `B[1:0]` (3-bit chunks) |
| `package` | Shares types/functions across modules | `import Usertype::*;` |
- Enum values can be given or auto-incremented: `{a=0, b=1, c, d=5}` gives c = 2. **Duplicate values are errors**: `{a=0, b=1, c, d=2}` fails because c is already 2.
- Use enum for FSM states: waveform viewers show the names, and mismatched widths are flagged.

## 5. Procedural Blocks That State Intent
| Block | Intent | Tool checks |
|---|---|---|
| `always_comb` | Combinational | Warns if a latch is inferred; runs once at time 0 |
| `always_ff @(posedge clk or negedge rst_n)` | Flip-flops | Warns on non-FF logic |
| `always_latch` | Intentional latch | |
- Inside a `program` (testbench), use `initial` + `forever @(...)` instead of `always`.

## 6. Interface and Modport
![NYCU_ICLAB_W11_interface|850](HW/Picture/NYCU_ICLAB_W11_interface.png)

```systemverilog
interface INF(input bit clk);
  logic rst_n, sel_action_valid, out_valid;
  Data  D;                                   // union / struct from the package
  modport PATTERN_inf(input  out_valid, ..., output rst_n, sel_action_valid, D);
  modport BEV_inf    (input  rst_n, sel_action_valid, D, ..., output out_valid, ...);
endinterface
module BEV(input clk, INF.BEV_inf inf);
  always_ff @(posedge clk or negedge inf.rst_n) ...
```
- An interface is a bundle of wires that, unlike a struct, can be a port. A modport gives each user its own direction view.

## 7. Quick Reference
| Want | SystemVerilog |
|---|---|
| Combinational block | `always_comb` |
| FSM states | `typedef enum logic [N:0] {...} state_t;` |
| Bundle many ports | `interface` + `modport` |
| Share types between files | `package` + `import` |
| Index-friendly multi-byte vector | packed array `logic [3:0][7:0] w;` |
