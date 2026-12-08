# Lab 6 — CPU, Pipelining
Due Tue 11/3/2026, local (Logisim). Notes: [Week 7](../Week%207.md), [Week 8](../Week%208.md), [Week 9](../Week%209.md).

## Exercise 1 — S-type Immediate Generator
**Q:** Input = a 32-bit store instruction, output = its sign-extended 32-bit immediate.
**Ans:** Splitter: take inst[31:25] → imm[11:5] and inst[11:7] → imm[4:0]; sign-extend from **inst[31]** (copy it into imm[31:12]).
```
imm = { {20{inst[31]}}, inst[31:25], inst[11:7] }
```
- Reused directly in Project 3 (Imm Gen S-format).

## Exercise 2 — BrUn
**Q:** Output BrUn = 1 for unsigned branches.
**Ans:** Only funct3 matters (no opcode needed; non-branches are don't care):

| Branch | funct3 | BrUn |
|---|---|---|
| beq / bne | 000 / 001 | don't care |
| blt / bge | 100 / 101 | 0 |
| bltu / bgeu | 110 / 111 | 1 |
→ **BrUn = funct3[1]** (= inst[13]). Comparators in the Arithmetic library can be set to signed / unsigned.

## Exercise 3 — Critical Path of a Multiply-Accumulate
![CS61C_Lab6_pipelined_multadd|900](../HW/Picture/CS61C_Lab6_pipelined_multadd.png)
**Q:** `out = state + in1 × in2`. Multiplier 60 ns, adder 45 ns, clk-to-q 10 ns, setup 10 ns, hold 5 ns. Critical path?
**Ans (my calculation — the lab doesn't publish it):** clk-to-q + mult + add + setup = 10 + 60 + 45 + 10 = **125 ns**.

## Exercise 4 — Pipeline It (mult stage | add stage)
**Q:** Add a pipeline register between the multiplier and the adder. Critical path and max clock?
**Ans (my calculation):**
- Stage 1: 10 + 60 + 10 = **80 ns**; stage 2: 10 + 45 + 10 = 65 ns → period **80 ns** → **12.5 MHz** (vs 8 MHz before).
- Output = same sequence with **one leading 0** (stage 2 is empty on the first cycle).
- No bubbles needed: each multiply-add is independent; mult and add are two **stages** of one operation, not two instructions.

## Exercise 5 — Debugging `num_checker` with the Timing Diagram
- `num_checker` flags a 32-bit input as odd / even / zero / > 15 / five-or-ten. Add a `num_cycles` register in `ex5.circ`; open **Simulate → Timing Diagram**, show `num_cycles` and `num` in signed decimal.
- Answer the probe questions by ticking and reading signals (`bit_zero`, `is_odd`, `greater_than_fifteen`, `bits_five`, `five_or_ten`), then fix the circuit until `ex5-test.out` matches `ex5-test.ref`.
- ⚠️ Edit `ex5.circ`, simulate only in `ex5-test.circ` (simulating inside `num_checker` desyncs clock and inputs); re-open the test file after edits.
- My own sanity checks (not from the lab): odd = bit 0; even = NOT bit 0; zero = NOR of all bits; > 15 = OR of bits 31:4 (for non-negative inputs); five-or-ten = (num == 5) OR (num == 10).
