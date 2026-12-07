# Moore vs. Mealy, ASM / ASMD Charts, Registers, Counters, Memory

## 1. Moore vs. Mealy
- **Moore:** outputs depend on the **state** only → written in the state (`00/1`).
- **Mealy:** outputs depend on **state + inputs** → written on the transition (`0/1`). More flexible.
- Any FSM can be written either way; use either in this class unless told otherwise.

### Conversions (not testable)
- **Moore → Mealy:** copy each state's output onto **every transition entering** that state.
- **Mealy → Moore:** harder; if the incoming transitions of a state have different outputs, **split** the state.
- Example: turnstile, locked until a Husky ID swipe (H), locks again after you push through (P). Light: 0 = red, 1 = green.

![EEP535_W7_moore_mealy_conversion|650](HW/Picture/EEP535_W7_moore_mealy_conversion.png)
- Top (Moore → Mealy): U outputs 1, so every arrow into U (H·P' and P') gets /1; every arrow into L gets /0.
- Bottom (Mealy → Moore): state 10 is entered with /0 (from 01) and /1 (its own 1-loop), so it splits into 10/0 and 11/1.

### Moore vs. Mealy outputs (turnstile)
```systemverilog
assign out_moore = (ps == U);
assign out_mealy = ~P & ((ps == U) | H);   // (ps==L & H & ~P) | (ps==U & ~P)
```
![EEP535_W7_turnstile_wave|600](HW/Picture/EEP535_W7_turnstile_wave.png)
- **Moore:** outputs change **synchronously** with the state (only at clock edges).
- **Mealy:** an input change causes an **immediate** output change (out_mealy follows P inside the cycle).

## 2. Control and Datapath
- Signals in a synchronous digital system (SDS):
  - **Data:** information being processed.
  - **Control:** signals that coordinate the operations.
- Split the system into two circuits:
  - **Datapath** ("the brawn"): registers + functional units that manipulate data.
  - **Control** ("the brain"): an FSM that tells the datapath what to do.
  - Control → datapath: **control signals**. Datapath → control: **status signals**.
- FIFO buffer from last lecture: register file = **datapath**; FIFO control circuit (w_addr, r_addr, full, empty) = **control**.

## 3. Algorithms in Hardware (RTL Design)
| Software (sequential algorithm) | Hardware |
| ------------------------------- | -------- |
| Variables = memory locations | **Registers** hold intermediate data |
| Order of statements = order of operations | **Control FSM** orders the register operations |
| Computation | **Datapath**: combinational logic on the register inputs |
- = **register-transfer level (RTL)** design → result is an **ASM** or **FSMD** (FSM with datapath).

### RTL operations
- Form: `r_dest ← f(r_src1, r_src2, …, r_srcn)` (registers, f = combinational function).
- Examples: `r1 ← 0`, `r2 ← r1`, `r2 ← r2 >> 3`, `i ← i + 1`, `d ← s1 + s2 + s3`, `y ← a * a`.
- **Timing:**
  1. At the clock edge all registers update (after T_clk→Q).
  2. During the cycle the values propagate through `f()`.
  3. At the **next** edge the result is stored in `r_dest`.
- Example `a ← a − b + 1` (b = 3): subtractor + incrementer feed a_reg's D → a_reg: **9 → 7 → 5**, one step per clock.

## 4. ASM Charts
| Symbol                            | Meaning                                                              |
| --------------------------------- | -------------------------------------------------------------------- |
| **State box** (rectangle)         | state name + **Moore** outputs / actions (every clock in this state) |
| **Decision box** (diamond)        | condition on inputs → 0 / 1 exits                                    |
| **Conditional output box** (oval) | **Mealy** outputs / actions, only on that path                       |
| **ASM block**                     | 1 state box + all decision and conditional boxes on its exit paths   |
- Only the outputs that are **1** are written; everything not written is 0.
- Rules for an ASM block:
	- Every valid input combination → **exactly one** exit path.
	- **No internal feedback** (a path may not loop back inside the same block; it must go to a state box).

### Worked Example #1 (Moore)
- A/z=0: w=0 stay, w=1 → B. B/z=0: w=0 → A, w=1 → C. C/z=1: w=1 stay, w=0 → A.

![EEP535_W7_asm_ex1|330](HW/Picture/EEP535_W7_asm_ex1.png)

### Worked Example #2 (Mealy)
- A: w=0/z=0 stay, w=1/z=0 → B. B: w=1/**z=1** stay, w=0/z=0 → A → only one oval.

![EEP535_W7_asm_ex2|330](HW/Picture/EEP535_W7_asm_ex2.png)

### Example #3: threeOnes (out = 1 iff the last 3 inputs were all 1)
- Class version: **Moore**, 4 states = how many 1s in a row: **S0 → S1 → S11 → S111**.
- Each state: `in = 1` → next state; `in = 0` → back to S0.
- S111 holds the Moore output **out = 1** in its state box and stays there while `in = 1`.
- (A Mealy version needs only 3 states: put `out = 1` in an oval on the `in = 1` exit of S11.)

![EEP535_W7_asm_threeOnes|330](HW/Picture/EEP535_W7_asm_threeOnes.png)

### Example #4: mixed Moore + Mealy
- 1 input X; Moore outputs Ya, Yb, Yc; Mealy outputs Z1, Z2.
- S0/Ya: X' → S0, X → S1. S1/Yb: X → S2, X' → S0. S2/Yc: X/**Z2** → S2, X'/**Z1** → S0.

![EEP535_W7_asm_ex4|380](HW/Picture/EEP535_W7_asm_ex4.png)

## 5. ASMD Charts
- **ASMD** = ASM chart + RTL operations (A**S**M with a **D**atapath). Timing is confusing → it is **not a flowchart**.
- **School of thought #1:** RTL operations written wherever an output can be (e.g. `A ← A + 1` inside the state box).
- **School of thought #2 (used in this class):** write the **control signal** in the box (e.g. `incr_A`) and the **RTL operation** next to it (`A ← A + 1`) → control and datapath stay separate.

### ASMD hardware
- State transitions and RTL operations are both clocked → think **registers**.
- Each data register's D input = a **MUX** of all possible new values, selected by the current state (and conditions).
- Hardware Example #1:

| State | RTL | r1_next (MUX input) |
| ----- | --- | ------------------- |
| s0 (00) | `r1 ← 8` | 8 |
| s1 (01) | `r1 ← r1 + r2` | adder output |
| s2 (10) | `r1 ← r1 << 2` | shifter output |
| s3 (11) | – | r1 (hold) |
- Hardware Example #2 (s0: `r1 ← r1 − 1`; if a > b then `r2 ← r2 + a` else `r2 ← r2 + b`): r1 MUX picks r1−1 in s0; r2 MUX picks r2+a / r2+b by the comparator `a > b` in s0, else holds.

### ASMD timing
- Everything in one ASM block happens **simultaneously at the next clock edge** → changes appear when you **exit** the state, not when you enter it.
- Example (a = 2, b = 3, r1 = 4, r2 = 5, enter s0): during s0 r1 and r2 still show 4 and 5; at the exit edge **r1 = 3** (4 − 1) and **r2 = 8** (a > b false → 5 + b) at the same time.

## 6. Design Example #1 (Mano)
- **Spec:** flip-flops E, F; 4-bit up-counter A = A3A2A1A0; active-low `reset_b` → `S_idle`, stay while Start = 0.
  - Start = 1 → clear A and F, then A increments every clock.
  - A2 = 0 → E ← 0, keep counting.
  - A2 = 1 → E ← 1; if A3 = 0 keep counting, else wait one clock, set F ← 1 and go back to `S_idle`.
- **Block diagram:** Controller (inputs Start, status A2, A3) → control signals `clr_E, set_E, set_F, clr_A_F, incr_A` → Datapath (A, E, F).

![EEP535_W7_design1_asmd|480](HW/Picture/EEP535_W7_design1_asmd.png)

### Timing (sequence of operations)
| A3 A2 A1 A0 | E | F | Condition | State |
| ----------- | - | - | --------- | ----- |
| X X X X | 1 | X | Start | S_idle |
| 0000 | 1 | 0 | A2=0, A3=0 | S_count |
| 0001, 0010, 0011 | 0 | 0 | | S_count |
| 0100 | 0 | 0 | A2=1, A3=0 | S_count |
| 0101, 0110, 0111 | 1 | 0 | | S_count |
| 1000 | 1 | 0 | A2=0, A3=1 | S_count |
| 1001 … 1011 | 0 | 0 | | S_count |
| 1100 | 0 | 0 | A2=1, A3=1 | S_count |
| 1101 | 1 | 0 | | S_F |
| 1101 | 1 | 1 | | S_idle |
- E shows the A2 of the **previous** clock (it is set from A2 while A is incremented at the same edge).

### Controller logic (S_idle = 00, S_count = 01, S_F = 11)
| P1 P0 | Start A2 A3 | N1 N0 | set_E | clr_E | set_F | clr_A_F | incr_A |
| ----- | ----------- | ----- | ----- | ----- | ----- | ------- | ------ |
| 00 | 0 X X | 00 | 0 | 0 | 0 | 0 | 0 |
| 00 | 1 X X | 01 | 0 | 0 | 0 | 1 | 0 |
| 01 | X 0 X | 01 | 0 | 1 | 0 | 0 | 1 |
| 01 | X 1 0 | 01 | 1 | 0 | 0 | 0 | 1 |
| 01 | X 1 1 | 11 | 1 | 0 | 0 | 0 | 1 |
| 11 | X X X | 00 | 0 | 0 | 1 | 0 | 0 |
- `N1 = P1'·P0·A2·A3` (S_count, A2·A3)
- `N0 = P1'·P0'·Start + P1'·P0 = P1'·(P0 + Start)`
- `set_E = P1'·P0·A2`, `clr_E = P1'·P0·A2'`
- `set_F = P1·P0` (= P1, since 10 is unused)
- `clr_A_F = P1'·P0'·Start`, `incr_A = P1'·P0`

**Controller in SystemVerilog (written in class)**
```systemverilog
enum logic [1:0] {S_idle, S_count, S_F = 2'b11} ps, ns;

always_ff @(posedge clk)
  if (~reset_b) ps <= S_idle;          // active-low reset
  else          ps <= ns;

always_comb
  case (ps)
    S_idle:  ns = Start     ? S_count : S_idle;
    S_count: ns = (A2 & A3) ? S_F     : S_count;
    S_F:     ns = S_idle;
  endcase

assign set_E   = (ps == S_count) & A2;    // outputs
assign clr_E   = (ps == S_count) & ~A2;
assign set_F   = (ps == S_F);
assign clr_A_F = (ps == S_idle) & Start;
assign incr_A  = (ps == S_count);
```

## 7. Registers
- **Register:** n flip-flops sharing a clock → holds an n-bit value.
- **Controlled register:**

| Reset | Load | Action |
| ----- | ---- | ------ |
| 0 | 0 | Q = old Q |
| 1 | 0 | Q = 0 |
| 0 | 1 | Q = D |
- Per bit: `D_i = Reset' · (Load ? D_i : Q_i)` → a MUX in front of each DFF (enable on the D side, not on the clock).

### Shift register
- DFFs in a chain: `In → Q0 → Q1 → Q2 → Q3 → Out`, one position per clock.

| clk | In | Q0 | Q1 | Q2 | Q3 / Out |
|---|---|---|---|---|---|
| 0 | I0 | X | X | X | X |
| 1 | I1 | I0 | X | X | X |
| 2 | I2 | I1 | I0 | X | X |
| 3 | I3 | I2 | I1 | I0 | X |
| 4 | … | I3 | I2 | I1 | I0 |
- After 4 clocks the first input I0 reaches the output.
- **Parallel vs. serial transfer:** parallel = all bits in one clock; serial = 1 bit per clock on 1 wire (shift register converts).
- **Shift register with parallel load:**

| Shift | Load | Action |
| ----- | ---- | ------ |
| 0 | 0 | Q = old Q |
| 1 | 0 | Shift |
| X | 1 | Parallel load |
- Parallel → serial → parallel (two 4-bit shift registers): sender **loads** D3..D0 (1 cycle), then both **shift** for 4 cycles (sender's Q0 → receiver's serial in) → after 4 shifts the receiver holds the 4 bits in parallel.

## 8. Counters
- Register that goes through a fixed state sequence. n-bit binary counter: 0 … 2ⁿ − 1. Up = +1, down = −1.
- 3-bit up counter: 000 → 001 → … → 111 → 000.

**Binary up-counter implementation (class)**

| PS2 PS1 PS0 | NS2 NS1 NS0 |
|---|---|
| 000 | 001 |
| 001 | 010 |
| 010 | 011 |
| 011 | 100 |
| 100 | 101 |
| 101 | 110 |
| 110 | 111 |
| 111 | 000 |
- From the K-maps:
	- `NS0 = PS0'`
	- `NS1 = PS1 ⊕ PS0`
	- `NS2 = PS2 ⊕ (PS1·PS0)`
- General rule: **`NS(n−1) = PS(n−1) ⊕ (PS(n−2) · … · PS0)`**. A bit flips when all lower bits are 1.
- Complex counter (class drawing): each bit has a MUX in front of its DFF choosing hold / count (the XOR above) / 0 / parallel input D.
- **Complex binary counter:**

| Load | Count | Action |
| ---- | ----- | ------ |
| 0 | 0 | Q = old Q |
| 0 | 1 | Up count |
| 1 | 0 | Reset |
| 1 | 1 | Load parallel |

### Arbitrary sequence counter
- Sequence `000 → 010 → 100 → 101 → 111 → 110 → 001 → 011 → 000`: write the next-state table, then K-maps per bit.

| Q2 Q1 Q0 | D2 D1 D0 |
| -------- | -------- |
| 000 | 010 |
| 001 | 011 |
| 010 | 100 |
| 011 | 000 |
| 100 | 101 |
| 101 | 111 |
| 110 | 001 |
| 111 | 110 |
- `D2 = Q2·Q1' + Q2·Q0 + Q2'·Q1·Q0'`
- `D1 = Q2'·Q1' + Q2·Q0`
- `D0 = Q1'·Q0 + Q2·Q0'`

### Counters in SystemVerilog
```systemverilog
module upcounter #(parameter WIDTH=8)
  (out, incr, reset, clk);

  output logic [WIDTH-1:0] out;
  input  logic             incr, reset, clk;

  always_ff @(posedge clk) begin
    if (reset)      out <= '0;          // synchronous reset
    else if (incr)  out <= out + 1'b1;  // count only when enabled
  end
endmodule
```

## 9. Memory
- **RAM** (random access memory): read/write. **ROM**: read-only.
- 64×8 RAM: 6 address bits (A5–A0) → 64 words, 8 data bits (D7–D0), + Write.
- **RAM cell:** stores 1 bit; updates from Input only when its **row is selected** → a D latch/FF with enable = row select (· Write).
- **8×4 RAM:** a **3:8 decoder** on A2 A1 A0 selects one row (enabled by Write for writes); each row has 4 cells (In3–In0); the selected row drives Out3–Out0 (MUX / tri-state per column).
- **RAM example:** 32-picture animation on a 7-segment display → 32 × 7 memory (one word per picture, bit i = segment Li); a counter steps the address on a slow clock and the data drives the display.

### Memories in SystemVerilog
```systemverilog
module memory16x6 (data_out, data_in, addr, we, clk);
  output logic [5:0] data_out;
  input  logic [5:0] data_in;
  input  logic [3:0] addr;
  input  logic       we, clk;

  logic [5:0] mem [15:0];             // 16 words x 6 bits

  always_ff @(posedge clk) begin
    data_out <= mem[addr];            // synchronous read
    if (we)
      mem[addr] <= data_in;           // synchronous write
  end
endmodule
```
- Both statements use `<=` → on a write, `data_out` gets the **old** word at that address (read-before-write); data_out is valid one clock after the address (same idea as the M10K RAM in Lab 3).

> 💡 ASMD workflow (Lab 3): state box → FSM state; RTL operation → datapath register + MUX; diamond → status signal; control signal name in the box, RTL next to it. Registers change at the **exit** edge of the state.
