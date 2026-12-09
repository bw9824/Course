## Practice: Complex Number Calculator (CNC)

**Q:** Implement a calculator for two complex numbers `a+bi` and `c+di`. `IN[7:0]` (signed 8-bit, −128…127) delivers `a, b, c, d` on 4 consecutive cycles while `IN_VALID` is high; `MODE` (valid on the first cycle) selects 0 = add, 1 = subtract, 2 = multiply. Output `e` then `f` on 2 consecutive cycles as signed 17-bit `OUT[16:0]` with `OUT_VALID` high. Make it as small as possible.

| Spec | Value |
|---|---|
| Top / file | `CNC` / `CNC.v` |
| Reset | **Synchronous**, active-low, given only once (must return to IDLE by itself) |
| Clock / IO delay | 6 ns / 3 ns, output load 0.05 |
| Latency | < 100 cycles; next pattern 1–3 cycles after `OUT_VALID` ↓ |
| Rules | Inputs change at ↓clk, outputs checked at ↓clk; `OUT_VALID` low after reset and never during `IN_VALID` |

**Ans:**

| Mode | e (real) | f (imag) |
|---|---|---|
| 0 add | a + c | b + d |
| 1 sub | a − c | b − d |
| 2 mul | **ac − bd** | **ad + bc** |
- Width: a product of two 8-bit signed values needs 16 bits; a sum of two products needs 17 → `OUT[16:0]`. **Sign-extend** before adding.
- Smallest hardware = **one multiplier + one adder/subtractor reused over several cycles** (the "accumulator" hint).

![NYCU_ICLAB_Lab02_cnc|750](Picture/NYCU_ICLAB_Lab02_cnc.png)

```verilog
// datapath sketch (signed!)
reg  signed [7:0]  a, b, c, d;
reg  signed [16:0] acc;
wire signed [15:0] prod = op_x * op_y;            // both operands signed
always @(*) begin
  case (step)                                     // pick operands per cycle
    0: begin op_x = a; op_y = c; end              // acc = a·c
    1: begin op_x = b; op_y = d; end              // e   = acc − b·d
    2: begin op_x = a; op_y = d; end              // acc = a·d
    default: begin op_x = b; op_y = c; end        // f   = acc + b·c
  endcase
end
```
- For add/sub, skip the multiplier: `e = a ± c`, `f = b ± d` (still through the same adder if you want minimum area).
- Pitfall: `reg [3:0] C;` mixed with a signed operand makes the multiply **unsigned**. Declare every operand `signed`.
