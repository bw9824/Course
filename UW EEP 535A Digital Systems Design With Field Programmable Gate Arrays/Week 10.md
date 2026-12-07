# Week 10 – ASMD Design Examples: Multiplier, Divider, Mean, Sorting

> **Context.** Week 7 introduced ASM / ASMD charts and the control–datapath split (also used in Lab 3's binary search and Lab 4). Week 10 practices that method on four classic sequential algorithms. Each one uses **a small amount of hardware reused over many clock cycles** (one adder, one comparator, one register file) instead of a large combinational circuit: cheaper in hardware, slower in time.
>
> The slides for this week only exist as the blank (WEB) version, with the ASMD charts, tables and controller equations left for class. The charts, tables and equations below are worked solutions written for these notes (traces checked by simulation in Python), not the professor's handwriting.

---

## 1. ASMD review

### 1.1 Review questions (with answers)

| Question | Answer |
|---|---|
| Where can **control signals** be found? | **State boxes** (Moore) and **conditional output boxes** (Mealy) |
| Where can **status signals** be found? | **Decision boxes** |
| Where can **external input signals** be found? | **Decision boxes** |
| What is the **first** thing a path meets in an ASM block? | The **state box** (every block starts with exactly one) |
| What can be found **outside** ASM blocks? | Nothing: every state, decision and conditional box belongs to some block |
| What can **RTL operations** be attached to? | **Control signals** (e.g. `Add_regs: {C,A} ← A+B`) |

### 1.2 ASMD design process (8 steps)
1. From the description or pseudocode, identify datapath components, control signals and status signals.
2. *(optional)* Draw the control–datapath block diagram.
3. *(optional)* Write a state outline: states and transitions.
4. Draw state boxes, decision boxes and the paths between them.
5. Add Moore outputs in state boxes and Mealy outputs in conditional boxes.
6. Group them into ASM blocks.
7. Attach RTL operations to the control signals.
8. Debug: check decision edge cases and **when** each operation happens.

> **Timing rule to remember:** an RTL operation in a state happens on the **next clock edge** (on leaving the state). A decision in the same block still sees the **old** register value.

---

## 2. Sequential binary multiplier (shift-and-add)

**Q:** Build an n-bit × n-bit multiplier that uses **one n-bit adder** and a shift register. Adding takes one clock, shifting takes one clock.

**Key points**
- The product of two n-bit numbers is at most **2n bits** wide.
- An n-bit adder has inputs A[n−1:0], B[n−1:0] and outputs Sum[n−1:0] plus carry C.
- There are **n** shift-and-add rounds. A counter P counts down from n, and the circuit stops when P = 0.

**Tricks (from the slides)**
- If the current multiplier bit Q[0] = 0, **skip the add**.
- Instead of shifting the multiplicand left, shift the **partial sum right**.
- Reuse the multiplier register for the low half of the product: treat **{C, A, Q}** as one (2n+1)-bit shift register.

**Specification**

| Part | Details |
|---|---|
| Datapath | {C, A, Q} shift register (1 + n + n bits); B = multiplicand; Q = multiplier; n-bit adder: {C,A} ← A + B; counter P (⌈log₂(n+1)⌉ bits) |
| Inputs / outputs | Start, Reset → Ready, Done |
| Status signals | **Q[0]**, **P_Zero** (P = 0) |
| Control signals | **Load_regs, Add_regs, Shift_regs, Decr_P** |

### 2.1 ASMD chart

![EEP535_W10_multiplier_asmd|450](HW/Picture/EEP535_W10_multiplier_asmd.png)

### 2.2 Controller logic

| Signal | Equation |
|---|---|
| Load_regs | S_idle · Start |
| Decr_P | S_add |
| Add_regs | S_add · Q[0] |
| Shift_regs | S_shift |
| Ready | S_idle |
| Done | S_shift · P_Zero |

### 2.3 Worked trace: 11010111 (215) × 00010111 (23)

| Operation (completed) | C | A | Q | P |
|---|---|---|---|---|
| Initialize | 0 | 00000000 | 00010111 | 1000 |
| Q[0]=1 → add, P−1 | 0 | 11010111 | 00010111 | 0111 |
| Shift right | 0 | 01101011 | 10001011 | 0111 |
| Q[0]=1 → add, P−1 | 1 | 01000010 | 10001011 | 0110 |
| Shift right | 0 | 10100001 | 01000101 | 0110 |
| Q[0]=1 → add, P−1 | 1 | 01111000 | 01000101 | 0101 |
| Shift right | 0 | 10111100 | 00100010 | 0101 |
| Q[0]=0 → skip, P−1 | 0 | 10111100 | 00100010 | 0100 |
| Shift right | 0 | 01011110 | 00010001 | 0100 |
| Q[0]=1 → add, P−1 | 1 | 00110101 | 00010001 | 0011 |
| Shift right | 0 | 10011010 | 10001000 | 0011 |
| Q[0]=0 → skip, P−1 | 0 | 10011010 | 10001000 | 0010 |
| Shift right | 0 | 01001101 | 01000100 | 0010 |
| Q[0]=0 → skip, P−1 | 0 | 01001101 | 01000100 | 0001 |
| Shift right | 0 | 00100110 | 10100010 | 0001 |
| Q[0]=0 → skip, P−1 | 0 | 00100110 | 10100010 | 0000 |
| Shift right → **Done** | 0 | 00010011 | 01010001 | 0000 |

Product = {A, Q} = 0001 0011 0101 0001 = **4945** = 215 × 23 ✓

### 2.4 Datapath SystemVerilog (from the slides)
```systemverilog
module datapath #(parameter WIDTH=8)
                (product, Q, P, multiplicand, multiplier, clk,
                 Load_regs, Shift_regs, Add_regs, Decr_P);
   output logic [2*WIDTH-1:0] product;
   output logic [WIDTH-1:0]   Q, P;            // note: unnecessary bits for P
   input  logic [WIDTH-1:0]   multiplicand, multiplier;
   input  logic clk, Load_regs, Shift_regs, Add_regs, Decr_P;

   logic C;
   logic [WIDTH-1:0] A, B;

   always_ff @(posedge clk) begin
      if (Load_regs) begin
         A <= 0; C <= 0; P <= WIDTH;
         B <= multiplicand;
         Q <= multiplier;
      end
      if (Decr_P)     P <= P - 1;
      if (Add_regs)   {C, A} <= A + B;
      if (Shift_regs) {C, A, Q} <= {C, A, Q} >> 1;
   end // always_ff

   assign product = {A, Q};
endmodule
```

---

## 3. Division circuit (long division, restoring)

**Q:** Implement binary long division with one "compare and subtract" unit.

**Algorithm (from the slides)**
1. Extend the dividend to double width with leading 0s, and align the divisor with its leftmost bit.
2. If the current dividend window ≥ divisor: subtract, and the quotient bit = 1. Otherwise keep the window, and the quotient bit = 0.
3. Bring down the next dividend bit (shift the divisor right by one).
4. Repeat until every dividend bit is used.

**Tricks:** skip the subtraction when the window < divisor. Shift the **dividend left** instead of the divisor right. Reuse the low half of the dividend register for the **quotient**.

**Specification**

| Part | Details |
|---|---|
| Datapath | {R, Q} 2n-bit register (R = remainder window, Q = dividend, then quotient); B = divisor; compare-and-subtract: `q_bit = (R ≥ B)`, `R_tmp = (R < B) ? R : R−B`; shifter: `R_nxt = {R_tmp[n−2:0], Q[n−1]}`, `Q_nxt = {Q[n−2:0], q_bit}`; counter P |
| Inputs / outputs | Start, Reset → Ready, Done |
| Status signals | **P_Zero** |
| Control signals | **Load_regs, Enable_RQ, Finish_RQ, Decr_P** |

### 3.1 ASMD chart

![EEP535_W10_divider_asmd|450](HW/Picture/EEP535_W10_divider_asmd.png)

### 3.2 Controller logic

| Signal | Equation |
|---|---|
| Load_regs | S_idle · Start |
| Enable_RQ | S_div · P_Zero' |
| Decr_P | S_div · P_Zero' |
| Finish_RQ | S_div · P_Zero |
| Ready | S_idle |
| Done | S_div · P_Zero |

`Enable_RQ` loads {R_nxt, Q_nxt}: subtract, then shift in the next bit. The last step, `Finish_RQ`, loads {R_tmp, Q_nxt}: subtract **without** shifting, so R holds the final remainder.

### 3.3 Worked trace: 1111 (15) ÷ 0010 (2)

| Op (done) | B | R | Q | q_bit | R_tmp | R_nxt | Q_nxt | P |
|---|---|---|---|---|---|---|---|---|
| Initialize | 0010 | 0000 | 1111 | 0 | 0000 | 0001 | 1110 | 0100 |
| Enable_RQ | 0010 | 0001 | 1110 | 0 | 0001 | 0011 | 1100 | 0011 |
| Enable_RQ | 0010 | 0011 | 1100 | 1 | 0001 | 0011 | 1001 | 0010 |
| Enable_RQ | 0010 | 0011 | 1001 | 1 | 0001 | 0011 | 0011 | 0001 |
| Enable_RQ | 0010 | 0011 | 0011 | 1 | 0001 | 0010 | 0111 | 0000 |
| **Finish_RQ** | 0010 | **0001** | **0111** | | | | | 0000 |

Quotient Q = 0111 = **7**, remainder R = 0001 = **1** (15 = 2·7 + 1) ✓

Each row shows the register values **before** that operation and the combinational values computed from them.

### 3.4 Datapath SystemVerilog (from the slides)
```systemverilog
// assignments
assign q_bit = (R >= B);
assign R_tmp = (R < B) ? R : R-B;
assign R_nxt = {R_tmp[WIDTH-2:0], Q[WIDTH-1]};
assign Q_nxt = {Q[WIDTH-2:0], q_bit};

// datapath logic
always_ff @(posedge clk) begin
   if (Load_regs) begin
      R <= 0;     Q <= dividend;
      P <= WIDTH; B <= divisor;
   end
   if (Decr_P)    P <= P - 1;
   if (Comp_regs) {R, Q} <= {R_nxt, Q_nxt};   // = Enable_RQ
   if (Done_regs) {R, Q} <= {R_tmp, Q_nxt};   // = Finish_RQ
end // always_ff
```
> ⚠️ The slide's port list still has the multiplier's ports (`product`, `multiplicand`, `Shift_regs` …) and mixes the names `Enable_RQ/Enable_R` with `Comp_regs/Done_regs`. In your own code, use one set of names consistently.

---

## 4. Arithmetic mean

**Q:** Compute the mean M of k n-bit numbers stored in a register file, using only **one n-bit adder** and a **single read port**.

**Pseudocode**
```
S = 0
for A = k-1 downto 0:
    S = S + Reg[A]
M = S / k          // reuse the divider from Section 3
```

**Specification**

| Part | Details |
|---|---|
| Datapath | k × n register file (only r_addr / r_data used); address down-counter A (log₂k bits); sum register S; n-bit adder; n-bit divider (Section 3) |
| Inputs / outputs | Start, Reset → Ready, Done |
| Status signals | **A_Zero**, divider **done** |
| Control signals | load_A, dec_A, clr_S, ld_S, div_start |

### 4.1 ASMD chart (with the divider as a sub-circuit)

![EEP535_W10_mean_asmd|450](HW/Picture/EEP535_W10_mean_asmd.png)

The divider needs several clocks, so the controller **starts** it and then **waits** in S_wait until the divider's `done` goes high. This is a controller talking to another controller.

### 4.2 Aside: count up or count down?
- **Count up to k − 1:** needs a comparator against the constant k − 1.
- **Count down to 0:** the check is just a NOR of all counter bits (`A == 0`), which is cheaper and does not depend on k.
→ Prefer **down-counters ending at 0** when either works.

### 4.3 Aside: load loops
Initialization RTL can sit either on the **outgoing** edge (when Start = 1) or on the **looping** edge of S_idle (repeated every clock while waiting). Both give the same result when the operation only prepares values, such as clearing S.

### 4.4 Aside: start loops (forgetting to de-assert Start)
If Start is still held high when the machine returns to S_idle, it immediately starts again and repeats the operation.
**Fix:** add a state (or a decision) that waits for **Start = 0** before going back to S_idle. Alternatively, feed Start through an edge detector (the `userInput` one-pulse FSM from Lab 2) so one press is one start.

---

## 5. Sorting (selection-style exchange sort)

**Q:** Sort k n-bit numbers in a register file into ascending order.

```
for i = 0 to k-2 do
   A = Reg[i]
   for j = i+1 to k-1 do
      B = Reg[j]
      if B < A then
         Reg[i] = B
         Reg[j] = A
         A = Reg[i]
      endif
   endfor
endfor
```

**Example (k = 4)**

| i | j | A | B | R[0] | R[1] | R[2] | R[3] |
|---|---|---|---|---|---|---|---|
| 0 | 1 | 3 | 7 | 3 | 7 | 1 | 0 |
| 0 | 2 | 3 | 1 | 3 | 7 | 1 | 0 |
| 0 | 3 | 1 | 0 | 1 | 7 | 3 | 0 |
| 1 | 2 | 7 | 3 | 0 | 7 | 3 | 1 |
| 1 | 3 | 3 | 1 | 0 | 3 | 7 | 1 |
| 2 | 3 | 7 | 3 | 0 | 1 | 7 | 3 |
| | | | | **0** | **1** | **3** | **7** |

**Specification**

| Part | Details |
|---|---|
| Datapath | k × n register file (**one port**: address mux selects i or j); up-counters i, j; registers A, B; comparator B < A |
| Inputs / outputs | Start, Reset → Ready, Done |
| Status signals | **B<A**, **j = k−1**, **i = k−2** |
| Control signals | clr_i, inc_i, ld_j (j ← i+1), inc_j, ld_A, ld_B, sel_addr (i/j), w_en, sel_wdata (A/B) |

**Timing notes (why it needs this many states)**
- `i ← x` and `A ← Reg[i]` **cannot** be in the same state, because A would read the **old** i.
- `Reg[i] ← B` and `Reg[j] ← A` **cannot** be in the same state, because there is only one write port. A swap therefore takes **two states**.

### 5.1 ASMD chart

![EEP535_W10_sort_asmd|500](HW/Picture/EEP535_W10_sort_asmd.png)

- **S_loadA** reads Reg[i] and sets j ← i+1, which is safe because both use the current i.
- **S_swap2** also does A ← B. B holds the value just written into Reg[i], so this replaces the slide's "A = Reg[i]" without an extra read.
- The slides also show an alternate datapath (two pages) that uses **four separate registers** instead of a register file, with multiplexers and a 2-to-4 write decoder. That version can read Reg[i] and Reg[j] at the same time, at the cost of more hardware.

---

## 6. Takeaways
- Same pattern every time: **one reused functional unit + registers + a counter + an FSM**, which trades time for hardware.
- **Counters:** down-count to 0 for a cheap stop check.
- **Watch the timing:** RTL happens on the next edge, so reads that depend on a just-updated register need their own state.
- **Single-port memories force sequential swaps.**
- **Handshakes:** Start/Ready/Done let one controller (mean) use another (divider), and Start must be de-asserted or edge-detected.
