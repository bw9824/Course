# Synthesis Methodology with Design Compiler, Soft IP with `generate`

> **Source:** 2023 Fall Lecture 06 *Introduction to Synthesis Flow with Synopsys Design Compiler* (TA Shao-Hua Lian). Exercise: [[Lab/Week 7_Lab 06|Lab06 Huffman Code Operation]]. The Midterm Project is announced this week: [[HW/Week 7_Midterm Project|Maze Router Accelerator]].

## 1. What Design Compiler Does
- Turns RTL into an optimized, **technology-dependent gate-level netlist** (U18 here). The netlist has no `always` or `assign`, only cell instances and wires.
- **Synthesis = Translation + Mapping + Optimization**:
  - translate RTL → **GTECH** (generic, technology-independent gates and DesignWare parts),
  - map GTECH → real cells of the target library, optimizing for timing, area and power.
- Inputs: RTL, libraries (`.db`), constraints (`syn.tcl` / `.sdc`). Outputs: `DESIGN_SYN.v`, `DESIGN_SYN.sdf`, reports, `syn.log`.
- Interfaces: `dc_shell-t` (Tcl, used in the course) or Design Vision GUI (`dv`, or `gui_start` inside dc_shell). Help: `help`, `cmd -help`, `man cmd`.
- Run: `dc_shell-t -f syn.tcl | tee syn.log` (= `./01_run_dc_shell`).

## 2. The 9-Step Flow
![NYCU_ICLAB_W7_dc_flow|850](HW/Picture/NYCU_ICLAB_W7_dc_flow.png)

### 2.1 Libraries
| Variable | Role |
|---|---|
| `target_library` | Cells DC may **use** for mapping (and their timing) |
| `link_library` | Libraries used to **resolve references** (cells, macros like SRAM `.db`) |
| `synthetic_library` | DesignWare (`dw_foundation.sldb`) for good adders / multipliers |
- Synthesize at the **worst-case (slow)** corner so setup is safe.
- A `.lib` (text) / `.db` (compiled) holds per cell: area, pins, delay tables (input transition × output load), leakage and internal power.

### 2.2 Reading the design
| | `read_file` / `read_verilog` | `analyze` + `elaborate` |
|---|---|---|
| Formats | Any (incl. netlists) | VHDL / Verilog RTL |
| Parameters | Can't set | `elaborate TOP -param "W=8"` |
| Store results | No | In design libraries |
- Then `current_design TOP`. Lab06 requires **analyze + elaborate**.

### 2.3 Design objects (for `get_*` commands)
| Object | Example | Command |
|---|---|---|
| Design | `TOP` | `get_designs` |
| Cell (instance) | `U_ADD1` | `get_cells` |
| Reference | the module a cell points to (`ADDER`) | — |
| Port (of the design) | `in1`, `clk` | `get_ports`, `all_inputs`, `all_outputs` |
| Pin (of a cell) | `U_ADD1/AIN` | `get_pins` |
| Net | `bus0` | `get_nets` |
| Clock | `clk` | `get_clocks` |

### 2.4 Environment
- **Operating condition = PVT** (process, voltage, temperature). Synthesize at the slow corner; sign off at slow and fast.
- **Wire-load model** estimates wire R/C before layout (`set_wire_load_model -name "umc18_wl50"`); mode `top`, `enclosed` or `segmented`. Lab06: **top** mode.
- Interface: `set_drive 1.5 [all_inputs]`, `set_load 0.05 [all_outputs]` (labs use 0.05 pF output load).

### 2.5 Constraints
| Kind | Commands | Note |
|---|---|---|
| **Design rules** (from the library, can only be tightened) | `set_max_transition`, `set_max_capacitance`, `set_max_fanout`, `set_fanout_load` | Higher priority than optimization |
| **Optimization** | `create_clock`, `set_input_delay`, `set_output_delay`, `set_max_delay` (comb. only), `set_clock_latency`, `set_clock_uncertainty`, `set_propagated_clock`, `set_fix_hold`, `set_false_path` | Timing first, then area |
- `set_ideal_network {clk}`: DC treats the clock as ideal (no delay / transition) until CTS.
- `set_fix_hold clk`: let DC fix hold. Usually left to after CTS.
- `set_false_path -from A -to B`: path never happens functionally → no check. Use with care.

![NYCU_ICLAB_W7_io_delay|800](HW/Picture/NYCU_ICLAB_W7_io_delay.png)

```tcl
create_clock -name clk -period $CYCLE [get_ports clk]
set_input_delay  -clock clk [expr $CYCLE*0.5] [remove_from_collection [all_inputs] [get_ports {clk rst_n}]]
set_output_delay -clock clk [expr $CYCLE*0.5] [all_outputs]
set_load 0.05 [all_outputs]
```
(Lab06: input delay of `clk` and `rst_n` = 0.)

### 2.6 Compile strategy and multiple instances
- Top-down (everything at once), bottom-up (sub-blocks first), or mixed.
- A sub-design used by several cells must be resolved first:

| Method | How | Trade-off |
|---|---|---|
| `uniquify` (default) | Copy + rename per instance | More memory / time, each copy optimized separately |
| compile-once-`dont_touch` | Compile one copy, `set_dont_touch` the others | Fast; no per-instance optimization |
| `ungroup` | Flatten into the parent | **Best QoR**; harder ECO |
- `compile` = standard; **`compile_ultra`** = auto-ungroup + strong datapath optimization (used in the labs). `compile` keeps more RTL names, which helps gate-sim debugging.

### 2.7 Reports
| Command | Read for |
|---|---|
| `report_constraint -all_violators` | Any MET / VIOLATED |
| `report_area` | Combinational, non-combinational, macro (black box), total cell area |
| `report_timing` | Critical path: startpoint, each cell delay, **data arrival**, **data required**, **slack** |
| `report_area -designware -hierarchy` | Area per sub-module / DW part |
- Reading a timing report: `clock edge + clock network delay` → each cell's incremental delay → arrival time; required = next edge − library setup; **slack = required − arrival ≥ 0**.
- Glitch-suppression messages in gate-sim (in `umc18_neg.v`): add `-nontcglitch` to the run script. Exclude bad cells with `set_dont_use [get_lib_cells "slow/JKFF*"]`.

### 2.8 Save
```tcl
change_names -hierarchy -rules verilog         ;# layout-friendly names
write -format verilog -hierarchy -output DESIGN_SYN.v
write_sdf -version 3.0 DESIGN_SYN.sdf
```
- Gate-sim: `$sdf_annotate("DESIGN_SYN.sdf", u_DESIGN);` in TESTBED with the cell library `umc18_neg.v`.

## 3. `generate` for Scalable Soft IP
- `generate for` (genvar) creates N **instances / always blocks**; a plain `for` unrolls inside one block.
- Access a net inside the loop: `loop_name[i].wire_name` (e.g. `loop_1[0].tmp_result`).
- `if` inside `generate` selects **structure** (which circuit is built), not run-time logic.
- `generate for` indices must count **up**.

```verilog
module adder #(parameter LENGTH = 16) (
  input  [LENGTH-1:0] a, b,
  output [LENGTH:0]   sum );
  wire [LENGTH-1:0] c;
  genvar i;
  generate
    for (i = 0; i < LENGTH; i = i + 1) begin : loop_fa
      if (i == 0) FA u0 (.a(a[i]), .b(b[i]), .cin(1'b0),   .sum(sum[i]), .cout(c[i]));
      else        FA u1 (.a(a[i]), .b(b[i]), .cin(c[i-1]), .sum(sum[i]), .cout(c[i]));
    end
  endgenerate
  assign sum[LENGTH] = c[LENGTH-1];
endmodule

adder #(8)  add_8bit  (.a(a0), .b(b0), .sum(sum_8bit));   // same RTL, different sizes
adder #(16) add_16bit (.a(a1), .b(b1), .sum(sum_16bit));
```
