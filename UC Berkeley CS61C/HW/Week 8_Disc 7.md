Discussion 7 — Boolean Logic, FSMs, Intro to SDS · notes: [Week 6](../Week%206.md), [Week 7](../Week%207.md)
> The public PDF's text lost the NOT bars and the figures, so for 1.1(b), 1.1(c), 2.3 and 5.1 only the results are listed.

## 1. Boolean Simplification
**Q 1.1:** Simplify.

| Expression | Steps | Result |
|---|---|---|
| a) (A + B)(A + B')C | (A + BB')C = (A + 0)C | **AC** |
| b) six-term SOP in A, B, C | pair terms with B + B' = 1 and A + A' = 1 | **A + C** |
| c) (worksheet expression) | De Morgan + distribute | **A + BC' + B'C** |
| d) A(A + B) + (B + AA)(A + B) | A(A + B) = A (absorption); B + AA = A + B → (A + B)(A + B) = A + B; A + (A + B) | **A + B** |

## 2. Circuits → Simpler Circuits
**Q 2.1:** Two NOTs (on A, B) → AND → NOT.
**Ans:** (A'B')' = A + B (De Morgan) → **a single OR gate**.

**Q 2.2:** Two NAND gates with tied inputs → AND.
**Ans:** NAND(A, A) = A', NAND(B, B) = B' → A'B' = (A + B)' → **a NOR gate**.

**Q 2.3:** A larger circuit whose output simplifies to F = (terms with A, B, C) + B.
**Ans:** Factor the terms so that a (… + 1) appears → **F = B**: the whole circuit is just a wire from B.

**Q 2.4:** Why simplify?
**Ans:** Fewer gates → less **area / cost / power** and less **delay**. Real tools (logic synthesis) do it automatically.

## 3. Truth Table → Logic
**Q 3.1 / 3.2:** 3-bit input, 4-bit output. In = 000 → 0001, 001 → 0011, 010 → 1111; inputs 011 – 111 are **don't cares**.

| Output | Equation (use the don't cares) |
|---|---|
| Out[0] | **1** |
| Out[1] | **In[0] + In[1]** |
| Out[2] | **In[1]** |
| Out[3] | **In[1]** |
- Circuit: Out[0] tied to constant 1, one OR gate for Out[1], wires for Out[2] and Out[3].

## 4. FSMs
**Q 4.1:** What does the given FSM do? Input `011001001110` → output `001000000110`.
**Ans:** Outputs 1 when the **current and previous inputs are both 1** (detects "11").

**Q 4.2:** Design an FSM that outputs 1 when the current bit equals the previous bit.
**Ans:** Remember only the last bit: Start, last = 0, last = 1. Same bit again → output 1; different bit → output 0 and switch state.
![CS61C_Disc7_fsm_same_bit|650](Picture/CS61C_Disc7_fsm_same_bit.png)

**Q 4.3:** Design an FSM that outputs 1 when it sees **1, then one or more 0s, then 1**.
**Ans:** States: Start → seen 1 → seen 1 0+ → match (output 1 on the arrow into it). From match, a 1 can start a new pattern (→ seen 1), a 0 continues one (→ seen 1 0+).
![CS61C_Disc7_fsm_10plus1|800](Picture/CS61C_Disc7_fsm_10plus1.png)

## 5. Synchronous Digital Systems
**Q 5.1:** Fill in a timing diagram (clock period 8 ps, clk-to-q 2 ps, setup 4 ps, hold 2 ps, NOT delay 2 ps already in `!clk`).
**Ans:** (diagram not in the public text) Rules to apply: a register output changes **clk-to-q after the rising edge** of its own clock; a signal driven from `!clk` changes on the **falling** edge + delay; CL outputs change one gate delay after their inputs.

**Q 5.2:** RegA, RegB: clk-to-q 4 ns (setup/hold 4 ns). Every gate 5 ns. RegC: setup 6 ns. Shortest path to RegC = 2 gates, longest = 3 gates.
![CS61C_Disc7_reg_timing|750](Picture/CS61C_Disc7_reg_timing.png)

| Question | Work | Answer |
|---|---|---|
| Max hold time RegC can have | clk-to-q + **shortest** path = 4 + (5 + 5) | **14 ns** |
| Min clock period | clk-to-q + **longest** path + setup = 4 + 15 + 6 | **25 ns** |
| Max frequency | 1 / 25 ns | **40 MHz** |
