# SystemVerilog II: Verification (OOP, randomization, coverage, assertions) + SuperLint

> **Source:** 2023 Fall Lecture 09 (second half: OOP, randomization), Lecture 10 *SystemVerilog Verification* (Jui-Huang Tsai), *Introduction to JasperGold SuperLint*. Exercise: [[Lab/Week 12_Lab 10|Lab10 Coverage & Assertion]].

## 1. Why Not Exhaustive Simulation
- A 32-bit adder has 2⁶⁴ input pairs. At 1 ns per check that is ≈ 585 years.
- So the goal is enough **confidence**: constrained-random stimulus + **coverage** to measure what was tested + **assertions** to catch violations the moment they happen.

## 2. OOP and Randomization
```systemverilog
class Order;
  rand  Bev_Type  bev;          // any legal value, may repeat
  randc Bev_Size  size;         // cyclic: every value once before repeating (≤ 16 bits)
  rand  logic [7:0] box;
  constraint c_size { size inside {L, M, S}; }
  constraint c_box  { box dist { [0:9] := 5, [10:255] := 1 }; }    // weighted
endclass
Order o = new();
initial repeat (N) begin
  void'(o.randomize());          // returns 1 on success
  drive(o);
end
```
| Item | Note |
|---|---|
| `rand` vs `randc` | Random with repeats vs exhaust all values first |
| Constraints | `inside {...}`, `!(x inside {...})`, `dist`, implication `->`, `if/else` |
| Hooks | `pre_randomize()` / `post_randomize()` |
| `std::randomize(var) with {...}` | Randomize a plain variable without a class |
| `program` block | Testbench code; runs in the reactive region, so it avoids races with the design |
- A class = data + constructor (`new`) + methods; each object does one job (stimulus generator, driver, checker …).

## 3. Functional Coverage
![NYCU_ICLAB_W12_coverage|850](HW/Picture/NYCU_ICLAB_W12_coverage.png)

| Concept | Syntax / meaning |
|---|---|
| Sample event | `covergroup cg @(posedge clk iff inf.out_valid);` or call `cg.sample()` |
| Auto bins | Default 64 bins; `option.auto_bin_max = 32` |
| Explicit bins | `bins b[] = {[0:15]};`, `bins hi = {[8:15]};` |
| Transition bins | `bins t[] = ([0:2] => [0:2]);` (9 transitions) |
| `ignore_bins` / `illegal_bins` | Exclude values / flag values that must never occur |
| Cross | `cross cp_a, cp_b;` = all combinations |
| `option.at_least` | Hits needed for a bin to count (default 1) |
| Progress | `$get_coverage()`; Cadence **IMC** shows per-bin details |
- **Code coverage** (line, block, branch, expression, toggle, FSM) comes from the simulator. **Functional coverage** is what you write: it lists the features that must be exercised.

## 4. Assertions (SVA)
| Type | When checked | Form |
|---|---|---|
| Immediate | When the statement runs (like an `if`) | `assert (expr) else $fatal(...);` |
| Concurrent | Every clock, over many cycles | `assert property (@(posedge clk) disable iff (!rst_n) A \|-> ##[1:4] B);` |

![NYCU_ICLAB_W12_sva|850](HW/Picture/NYCU_ICLAB_W12_sva.png)

- Sequences combine with `and` (both match, ends at the later end), `intersect` (both match with the **same** start and end), `or`.
- Severity: `$fatal` (stop), `$error`, `$warning`, `$info`.
- Built-in assertion-like checks already exist: `always_comb`/`always_ff`, `unique`/`priority case`, enums.

**Typical IClab checks written as SVA**
```systemverilog
// out_valid exactly one cycle
assert property (@(posedge clk) inf.out_valid |=> !inf.out_valid);
// no overlap of input valids (one-hot or zero)
assert property (@(posedge clk) $onehot0({inf.sel_action_valid, inf.type_valid, inf.size_valid,
                                          inf.date_valid, inf.box_no_valid, inf.box_sup_valid}));
// complete -> no error
assert property (@(posedge clk) (inf.out_valid && inf.complete) |-> inf.err_msg == No_Err);
// all outputs zero after reset (asynchronous: check right at the reset edge)
always @(negedge inf.rst_n) #(1) assert (inf.out_valid === 0 && ...) else $fatal(...);
```

## 5. JasperGold SuperLint
| Group | Examples |
|---|---|
| Lint: NAMING, FILEFORMAT, CODINGSTYLE | Unused / undriven signals, file name ≠ module name |
| SIM_SYNTH, SYNTHESIS | Incomplete sensitivity list, `initial` in RTL |
| STRUCTURAL, RACES | FFs without reset; same register written in two always blocks |
| **Auto-formal** | Overflow, bus contention, unreachable case/dead code, **combinational loops**, **FSM deadlock / livelock / unreachable states**, out-of-bound index, stuck-at signals, reachable X-assignment |
- Flow: configure rules → analyze + elaborate → (auto-formal: set clock/reset) → run checks → review and waive.
- Auto-formal finds bugs **without a testbench**. Run it before the first simulation.
