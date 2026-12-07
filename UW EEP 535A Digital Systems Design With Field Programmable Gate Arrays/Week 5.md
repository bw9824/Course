# Traffic Light, Flip-Flop Realities, Number Systems, Adders, Two's Complement

## 1. Traffic Light Controller
**Problem** (posted at the end of Week 4, solved in class this week):
- A busy highway is crossed by a little-used farm road. Sensor **C** = a car is waiting on the farm road.
- No car → the highway stays green.
- Car waiting → highway goes Green → Yellow → Red, and the farm road turns green. The farm road stays green only while cars are there, and never longer than a set interval. Then farm goes Green → Yellow → Red and the highway turns green again.
- Even if farm cars keep waiting, the highway gets at least a set interval of green.
- Interval timer: after a **START** it raises **TS** (short, for yellow) and **TL** (long, for green). They stay true until the next START or reset.
- Professor's handwritten note: everyone who solved this state diagram in class got **+4 points on the midterm** (the Week 4 slide said +5) — know it.

| Input | Meaning | Output | Meaning |
|---|---|---|---|
| C | Car on farm road | HG, HY, HR | Highway green / yellow / red |
| TS | Short interval expired | FG, FY, FR | Farm green / yellow / red |
| TL | Long interval expired | ST (START) | Restart the timer |

**States and transitions**

| State | Lights | Stay while | Go to (and assert ST) |
|---|---|---|---|
| **HG** | HG, FR | `TL' + C'` | **HY** when `C·TL` |
| **HY** | HY, FR | `TS'` | **FG** when `TS` |
| **FG** | HR, FG | `TL'·C` | **FY** when `C' + TL` |
| **FY** | HR, FY | `TS'` | **HG** when `TS` |
- Reset → **HG**.
- **HG → HY uses AND** (`C & TL`): the highway keeps green for **at least** TL, even if a car is already waiting.
- **FG → FY uses OR** (`C' + TL`): the farm road is green **at most** TL, and ends early if no car is left.
- **ST appears only on arrows that change state** → the timer restarts for the next interval.

![EEP535_W5_traffic_light|650](HW/Picture/EEP535_W5_traffic_light.png)

**Mealy vs Moore version**
- Class diagram (Mealy): the lights on an arrow are the lights of the **next** state. Outputs depend on the present state and the inputs, so the lights switch as soon as the condition is true, without waiting for the clock edge.
- Textbook version (lights in the circles, only ST on the arrows): same transitions, but the lights change one clock later, when the state register updates.
![EEP535_W5_mealy_moore_timing|650](HW/Picture/EEP535_W5_mealy_moore_timing.png)

```systemverilog
enum logic [1:0] {HG_S, HY_S, FG_S, FY_S} ps, ns;
always_comb begin                       // Mealy: next state + all outputs
  {HG, HY, HR, FG, FY, FR, START} = '0;
  ns = ps;
  case (ps)
    HG_S: if (C & TL) begin ns = HY_S; {HY, FR, START} = 3'b111; end
          else        begin            {HG, FR}        = 2'b11;  end
    HY_S: if (TS)     begin ns = FG_S; {HR, FG, START} = 3'b111; end
          else        begin            {HY, FR}        = 2'b11;  end
    FG_S: if (~C | TL) begin ns = FY_S; {HR, FY, START} = 3'b111; end
          else         begin            {HR, FG}        = 2'b11;  end
    FY_S: if (TS)     begin ns = HG_S; {HG, FR, START} = 3'b111; end
          else        begin            {HR, FY}        = 2'b11;  end
  endcase
end
always_ff @(posedge clk)
  if (reset) ps <= HG_S; else ps <= ns;
```

## 2. `=` vs `<=`
- `=` **blocking**: assigns immediately, in order (like C).
- `<=` **non-blocking**: first evaluate **all** right-hand sides, then update everything **simultaneously** at the end of the step (like real flip-flops).

```systemverilog
// swap1: blocking                // swap2: non-blocking
val0 = val1;                      val0 <= val1;
val1 = val0;                      val1 <= val0;
out  = val1;                      out  <= val1;
```

| | swap1 (`=`) | swap2 (`<=`) |
|---|---|---|
| val0 | old val1 | old val1 |
| val1 | **old val1** (already overwritten) → no swap ❌ | old val0 → **real swap** ✔ |
| out | old val1 | old val1 |
- In swap2 the two registers really exchange values every clock, and `out` gets the **current** (old) val1.

**Rules in practice**
- `=` in combinational logic (`always_comb`, `assign`).
- `<=` in sequential logic (`always_ff @(posedge clk)`).
- **Never mix** them in one always block.
- Each variable is written in **only one** always block !!!
- Typical FSM split: `always_comb` for output logic, `always_comb` for next-state logic, `always_ff` for `ps <= ns`.

## 3. Flip-Flop Reality 1: Never Gate the Clock
`C = Clock & Enable` feeding the DFF's Clk input looks like a "clock enable", but:
- If **Enable changes while Clock is high**, C gets an **extra rising edge** or a **shortened pulse** → the FF captures at the wrong time (glitch clocks).
- The AND gate adds delay, so this FF is clocked **later** than the others (**clock skew**).
- ⚠️ **NEVER put a logic gate between the clock and a DFF's CLK input.**

![EEP535_W5_gated_clock|650](HW/Picture/EEP535_W5_gated_clock.png)
- ✔ Correct enable: keep the clock clean and put the enable on the **data** path:
```systemverilog
always_ff @(posedge clk)
  if (enable) q <= d;      // otherwise q keeps its value (a mux in front of D)
```

## 4. Flip-Flop Reality 2: Clock Period and When to Apply Inputs
- Every path goes **FF → combinational logic → FF**.
- **Clock period ≥ Tclk→Q + (longest combinational path delay) + Tsetup**. The longest path is the **critical path**; it sets the maximum clock frequency.
- **Apply inputs right after the clock edge.** They then have almost a full period to propagate and settle before the next edge. (This is why testbenches change inputs at `@(posedge clk)` with `<=`.)

## 5. Tsetup, Thold, Clk→Q
![EEP535_W5_setup_hold|600](HW/Picture/EEP535_W5_setup_hold.png)
| Term | Meaning | Effect |
|---|---|---|
| **Tsetup** | Time D must be stable **before** the clock edge | Adds to the critical path (limits clock speed) |
| **Clk→Q** | Time from the clock edge until Q changes | Adds to the critical path |
| **Thold** | Time D must be stable **after** the clock edge | Can be **violated by paths that are too short** (Clk→Q + shortest path must be ≥ Thold) |
- Setup violation → slow the clock down. Hold violation → the clock speed does **not** help; the path must be made longer.

## 6. Flip-Flop Reality 3: External Inputs and Metastability
- External inputs (buttons, sensors) are **not synchronized** to the clock. If D changes right at the edge (violating Tsetup/Thold), Q can go **metastable**: it hovers between 0 and 1 for an unpredictable time before settling.

| Option | Verdict |
|---|---|
| **Single DFF** | Risky: the metastable output goes straight into the logic. |
| **2 DFFs in series** | ✔ Standard **synchronizer**: the first FF may go metastable, but it gets a full clock period to settle before the second FF samples it. The probability of failure becomes tiny. |
| **2 DFFs in parallel** (same external input) | ❌ Worse: the two FFs can resolve to **different** values, so different parts of the circuit see inconsistent inputs. |
- Lab 2 used exactly this: `KEY → DFF → DFF → userInput`.

![EEP535_W5_synchronizer|700](HW/Picture/EEP535_W5_synchronizer.png)

## 7. Number Systems
**Positional value:** digit at position *i* (from the right, starting at 0) is worth `digit × Rⁱ`.
- `2534 = 2·10³ + 5·10² + 3·10¹ + 4·10⁰`
- Base R uses digits `0 … R−1`; hex digits: `A=10, B=11, C=12, D=13, E=14, F=15`.

**To decimal**

| Number | Work | Decimal |
|---|---|---|
| (101110)₂ | 32 + 8 + 4 + 2 | **46** |
| (E32)₁₆ | 14·256 + 3·16 + 2 | **3634** |
| (110101)₂ | 32 + 16 + 4 + 1 | **53** |
| (A6)₁₆ | 10·16 + 6 | **166** |

**Powers of 2:** 2⁰=1, 2¹=2, 2²=4, 2³=8, 2⁴=16, 2⁵=32, 2⁶=64, 2⁷=128, 2⁸=256, 2⁹=512, 2¹⁰=1024 (1K), 2¹¹=2048 (2K), 2¹²=4096 (4K), 2¹³=8192 (8K).

**Decimal → binary, Method 1 (subtract the largest power of 2)**
- 2578 − 2048 (2¹¹) = 530 − 512 (2⁹) = 18 − 16 (2⁴) = 2 − 2 (2¹) = 0 → bits 11, 9, 4, 1 → **(101000010010)₂**
- 289 − 256 (2⁸) = 33 − 32 (2⁵) = 1 − 1 (2⁰) = 0 → bits 8, 5, 0 → **(100100001)₂**

**Decimal → binary, Method 2 (divide by 2, remainders give bits right → left)**
- Why it works: dividing by 2 shifts the number right; the remainder is the bit that falls off (the current LSB).
- 289: 289→144 r**1**, 144→72 r**0**, 72→36 r**0**, 36→18 r**0**, 18→9 r**0**, 9→4 r**1**, 4→2 r**0**, 2→1 r**0**, 1→0 r**1** → read bottom-up: **100100001**
- 85: 85→42 r1, 42→21 r0, 21→10 r1, 10→5 r0, 5→2 r1, 2→1 r0, 1→0 r1 → **1010101**

**Binary ↔ hex (1 hex digit = 4 bits, group from the right)**
- `1110 0011 0101 1101 0011` → **(E35D3)₁₆**
- `(A3FF2A)₁₆` → **1010 0011 1111 1111 0010 1010**
- Decimal → hex: go through binary. 198 = `1100 0110` → **(C6)₁₆**

## 8. Binary Arithmetic
| | Decimal | Binary |
|---|---|---|
| Add | 57892 + 78956 = **136848** | 1010111 + 0100101 = **1111100** (87 + 37 = 124) |
| Subtract | 57892 − 32946 = **24946** | 10100110 − 00110101 = **01110001** (166 − 53 = 113) |
| Multiply | 201 × 214 = **43014** | 1001 × 1011 = **1100011** (9 × 11 = 99) |
- Binary multiply = shift-and-add: for each 1 in the multiplier, add the multiplicand shifted to that position.

## 9. Half Adder
| A | B | Carry | Sum |
|---|---|---|---|
| 0 | 0 | 0 | 0 |
| 0 | 1 | 0 | 1 |
| 1 | 0 | 0 | 1 |
| 1 | 1 | 1 | 0 |
- **Sum = A ⊕ B**, **Carry = A·B** → one XOR + one AND.

## 10. Full Adder
| A | B | CI | CO | S |
|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 |
| 0 | 0 | 1 | 0 | 1 |
| 0 | 1 | 0 | 0 | 1 |
| 0 | 1 | 1 | 1 | 0 |
| 1 | 0 | 0 | 0 | 1 |
| 1 | 0 | 1 | 1 | 0 |
| 1 | 1 | 0 | 1 | 0 |
| 1 | 1 | 1 | 1 | 1 |
- **S = A ⊕ B ⊕ CI** (1 when an odd number of inputs are 1)
- **CO = AB + A·CI + B·CI** (majority: 1 when at least two inputs are 1)
- Implementation: two half adders + an OR: `S = (A ⊕ B) ⊕ CI`, `CO = AB + CI(A ⊕ B)`.

![EEP535_W5_half_full_adder|750](HW/Picture/EEP535_W5_half_full_adder.png)

## 11. Multi-Bit (Ripple-Carry) Addition
- Chain N full adders: CO of bit *i* → CI of bit *i+1*; CI of bit 0 = 0.
- The carry "ripples" from bit 0 to bit N−1 → delay grows with N (this is the critical path).

```systemverilog
module uadd #(parameter WIDTH=8) (out, a, b);
  output logic [WIDTH:0]   out;       // one extra bit for the carry
  input  logic [WIDTH-1:0] a, b;
  always_comb out = a + b;
endmodule

// Add four W-bit numbers: the result needs W+2 bits
module add4 #(parameter W=22) (out, a, b, c, d);
  output logic [W+1:0] out;
  input  logic [W-1:0] a, b, c, d;
  logic [W:0] s1, s2;
  uadd #(.WIDTH(W))   u1 (.out(s1),  .a(a),  .b(b));
  uadd #(.WIDTH(W))   u2 (.out(s2),  .a(c),  .b(d));
  uadd #(.WIDTH(W+1)) u3 (.out(out), .a(s1), .b(s2));
endmodule
```
- `#(parameter …)` makes the module width-generic; override per instance with `#(.WIDTH(…))`.
- Each addition can grow by one bit: two W-bit sums need W+1 bits, the final sum needs W+2.

## 12. Negative Numbers: Sign/Magnitude
- MSB = sign (0 = +, 1 = −), remaining bits = magnitude. `0100 = +4`, `1100 = −4`.
- n bits: range **±(2ⁿ⁻¹ − 1)**; 4 bits → −7 … +7.
- ❌ **Two zeros**: `0000 = +0`, `1000 = −0`.
- ❌ Addition needs sign checks: `+2 + +4` works directly (0110), but `−2 + −4` or mixed signs need compare/subtract logic → too complex.
```
+2 = 0 010
−4 = 1 100
    ------
❌  1 110 = −6 -> (1010 = -2) need compare/subtract logic
```

## 13. Two's Complement
- Idea: choose negatives so that **ordinary binary addition just works**. Define −1 = 0 − 1: `0000 − 0001 = 1111`.
- Check: `0010 (+2) + 1111 (−1) = 1 0001` → drop the carry out → `0001 (+1)` ✔
- **Negate = invert all bits, then add 1.**
- n bits: range **−2ⁿ⁻¹ … 2ⁿ⁻¹ − 1** (4 bits: −8 … +7); **one zero**; MSB = 1 means negative.

| 4-bit | Value | 4-bit | Value |
|---|---|---|---|
| 0000 | 0 | 1000 | −8 |
| 0001 | +1 | 1001 | −7 |
| 0011 | +3 | 1101 | −3 |
| 0111 | +7 | 1111 | −1 |

![EEP535_W5_twos_wheel|420](HW/Picture/EEP535_W5_twos_wheel.png)

## 14. Overflow in Two's Complement
Overflow happens when the true result does not fit in n bits:
- **positive + positive gives a negative**, or **negative + negative gives a positive**.
- Adding numbers of **different signs can never overflow**.

| Sum | Binary | Result | |
|---|---|---|---|
| 5 + 3 | 0101 + 0011 = 1000 | −8 | ❌ overflow |
| −7 + −2 | 1001 + 1110 = (1)0111 | +7 | ❌ overflow |
| 5 + 2 | 0101 + 0010 = 0111 | +7 | ✔ |
| −3 + −5 | 1101 + 1011 = (1)1000 | −8 | ✔ |
- Hardware check: **Overflow = (carry into MSB) ⊕ (carry out of MSB)**.

## 15. Adder/Subtractor
- `A − B = A + (−B) = A + B' + 1` (two’s complement)
- One ripple adder handles both: control signal **SUB**
	- each `Bᵢ` goes through an XOR with SUB → `B` when SUB = 0, `B'` when SUB = 1
	- **CI of bit 0 = SUB** → supplies the "+1"
	- **Overflow = carry into MSB ⊕ carry out of MSB**

![EEP535_W5_add_sub|700](HW/Picture/EEP535_W5_add_sub.png)

## 16. Decimal ↔ Two's Complement
**Decimal → two's complement:** convert |x| to unsigned binary, pad to the width, negate (invert+1) if x is negative.
- 9 → 6-bit: **001001**
- −9 → 6-bit: 001001 → invert 110110 → +1 → **110111** = -32+16+4+2+1 =-9

**Two's complement → decimal:** positive (MSB 0) → convert normally; negative (MSB 1) → negate, convert (invert+1), and add a minus sign.
- `11010` → negative → invert 00101 + 1 = 00110 = 6 → **−6**
- `01101` → positive → **13**

## 17. Sign Extension
To widen an N-bit two's-complement number to M bits (M > N), **copy the sign bit** into the new upper bits.
- `0010` (+2) → 8-bit **00000010**
- `1011` (−5) → 8-bit **11111011** (still −5)
- Verilog: `{{4{x[3]}}, x}` extends a 4-bit `x` to 8 bits; declaring values `logic signed` lets the tools do this automatically.
```systemverilog
	logic signed [3:0] x;   // 4-bit
	logic signed [7:0] y;   // 8-bit
	assign y = x;           // 11111011
```

| `x[3]`      | First bit of  x  | `1`      |
| ----------- | ---------------- | -------- |
| `{4{x[3]}}` | and copy 4 times | `1111`   |
| `{ A, B }`  | Connect  A and B | 11111011 |