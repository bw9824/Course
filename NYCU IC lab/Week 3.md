# Sequential Circuits, FSM, Timing, Synthesis, Generate

> **Source:** 2023 Fall Lecture 02 *Sequential Circuits* (TA Yen-Teng Chuang). Exercise: [[Lab/Week 3_Lab 02|Lab02 Calculation on the Coordinates]]; practice: [[HW/Week 3_Lab02 Practice|Complex Number Calculator]].

## 1. Why Sequential?
- Spec: "push the button → toggle the light". The output depends on **history**, so the circuit needs **state** → registers (flip-flops).
- A real design = combinational logic doing the computing + flip-flops storing the results between cycles.

## 2. Latch vs Flip-Flop
| | Latch | D flip-flop |
|---|---|---|
| Trigger | **Level**: CLK = 1 → Q follows D | **Edge**: Q takes D only at ↑CLK |
| Timing analysis | Hard (transparent window) | Easy |
| In IClab | ❌ never (synthesis must report no latch) | ✔ |

![NYCU_ICLAB_W3_latch_vs_ff|750](HW/Picture/NYCU_ICLAB_W3_latch_vs_ff.png)

**How latches sneak in (combinational `always @*`)**
- Incomplete `if` (no `else`) or `case` (no `default`) → the signal must hold its value → latch.
- `else a = a;` inside `always @*` is also a latch / feedback.
- Combinational feedback (`assign a = a + 1;`) → oscillation, not allowed.
- Inside `always @(posedge clk)` "keep the old value" is fine: that's a flip-flop with an enable.

**X / Z propagation:** `0 & X = 0`, `1 | X = 1`, otherwise X spreads. Reset every register that feeds control logic; otherwise X propagates through the design.

## 3. Blocking vs Non-Blocking
```verilog
always @(posedge clk) begin     // non-blocking: 3-stage shift register
  q1 <= in;  q2 <= q1;  out <= q2;
end
always @(posedge clk) begin     // blocking: all three become "in" → one FF
  q1 = in;   q2 = q1;   out = q2;
end
```
| Rule | |
|---|---|
| Sequential block | `<=` |
| Combinational block | `=` |
| Never mix `=` and `<=` in one block | |
| One signal driven from **one** always block | |
| Separate combinational and sequential logic | `always @*` computes, `always @(posedge clk)` stores |
| Don't pack unrelated registers into one always block | Except shift registers / registers with the same behaviour |

## 4. Reset
![NYCU_ICLAB_W3_reset|750](HW/Picture/NYCU_ICLAB_W3_reset.png)

| | Synchronous | Asynchronous |
|---|---|---|
| Syntax | `always @(posedge clk)` + `if (reset)` | `always @(posedge clk or negedge rst_n)` |
| Pros | Filters reset glitches | Immediate; no clock needed; less area |
| Cons | Needs a clock; may need a pulse stretcher; more area; longer data path | A noisy reset line can reset by mistake; reset release can cause metastability |
- **Lab rule:** the spec says which one. Lab02 exercise = **asynchronous active-low**; the Lab02 practice = synchronous active-low.
- The pattern resets **only once**, before the first pattern, so the design must return to IDLE by itself after each pattern.

## 5. Finite State Machine
**Mealy vs Moore**
![NYCU_ICLAB_W3_mealy_moore|800](HW/Picture/NYCU_ICLAB_W3_mealy_moore.png)

**Coding style: three separate parts**
```verilog
parameter IDLE = 2'd0, S1 = 2'd1, S2 = 2'd2, S3 = 2'd3;   // readable names

always @(posedge clk or negedge rst_n)           // 1) current state
  if (!rst_n) cs <= IDLE; else cs <= ns;

always @(*) begin                                // 2) next state
  case (cs)
    IDLE:    ns = in_valid ? S1 : IDLE;
    S1:      ns = (cnt == 3) ? S2 : S1;
    ...
    default: ns = IDLE;                          // no default → latch!
  endcase
end

always @(posedge clk or negedge rst_n)           // 3) output logic (registered)
  if (!rst_n)           out <= 0;
  else if (cs == S3)    out <= value;
  else                  out <= 0;
```
- The FSM is the **controller**; the datapath registers do the work. (Same control/datapath split as EEP 535 ASMD.)

## 6. Timing: Setup, Hold, Metastability
- **Setup**: data must be stable for t_setup **before** ↑CLK. **Hold**: stable for t_hold **after** ↑CLK.
- Violation → the FF may go **metastable** (output hovers, then settles randomly).
- In the DC timing report both setup and hold **slack must be non-negative** ("MET").
- Path budget: `T_clk ≥ t_clk→Q + t_comb,max + t_setup` (more in Week 5 / Week 9).

## 7. Logic Synthesis and Design Compiler
- **Synthesis = translation + mapping + optimization**: RTL → generic logic → cells from the target library → optimized for the constraints.
- For one function there's a curve: tight clock (short latency) → large area; loose clock → small area.

![NYCU_ICLAB_W3_synthesis|750](HW/Picture/NYCU_ICLAB_W3_synthesis.png)

| Lab02 exercise constraint | Value |
|---|---|
| Clock period | 12 ns |
| Latency limit | ≤ 100 cycles (from in_valid ↓ to out_valid ↑) |
| Practice (CNC) | 6 ns clock, input/output delay 3 ns, output load 0.05 |

## 8. `for` Loops and `generate`
| | Plain `for` (integer i) | `generate for` (genvar i) |
|---|---|---|
| Where | Inside **one** always block | Outside, replicates whole blocks / instances |
| Result | Loop is **unrolled** into one block | N separate always blocks / N module instances |
| Typical use | Reset an array, shift register | Copy a module N times |

```verilog
integer i;                                   // unrolled shift register
always @(posedge clk) begin
  temp[0] <= data;
  for (i = 0; i < 3; i = i + 1) temp[i+1] <= temp[i];
end

genvar g;                                    // 3 copies of module A
generate
  for (g = 0; g < 3; g = g + 1) begin : gen_a
    A uA (.in(in[g]), .out(out[g]));
  end
endgenerate
```
- The loop bound must be a **constant**; otherwise synthesis can't unroll it.

## 9. Signed Arithmetic Reminder (practice note)
- A signed multiplication needs **both** operands `signed`. `A * C` with `C` unsigned → unsigned multiply.
- `{A[3], A[3:1]} * B` is also unsigned (concatenation result is unsigned). Use `$signed(...)` when in doubt.
