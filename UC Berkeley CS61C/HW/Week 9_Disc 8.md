Discussion 8 — SDS Timing, Single-Cycle Datapath and Control · notes: [Week 7](../Week%207.md), [Week 8](../Week%208.md)

## 1. Timing
**Q 1.1:** Timing diagram (figure not in the public text).

**Q 1.2:** Same circuit as [Disc 7 5.2](Week%208_Disc%207.md): **max hold for RegC = 14 ns**, **min period = 25 ns**, **f_max = 40 MHz**.

## 2. Control Signals
**Q 2.1:** What values can each control signal take?

| Signal | Values (CS61C encoding) |
|---|---|
| PCSel | 0 = PC + 4, 1 = ALU (branch / jump target) |
| RegWEn | 0 = no write, 1 = write rd |
| ImmSel | 0 = I, 1 = B, 2 = S, 3 = J, 4 = U (5–7 unused) |
| BrEq / BrLT | comparator outputs: rs1 == rs2 / rs1 < rs2 |
| BrUn | 1 = unsigned compare |
| ASel / BSel | 0 = register, 1 = PC / imm |
| ALUSel | 0 add, 1 sll, 2 slt, 4 xor, 5 srl, 6 or, 7 and, 8 mul, 9 mulh, 11 mulhu, 12 sub, 13 sra, 15 bsel (3, 10, 14 unused) |
| MemRW | 0 = read, 1 = write |
| WBSel | 0 = DMEM, 1 = ALU, 2 = PC + 4 (3 unused) |

**Q 2.2:** Control table for `add, ori, lw, sw, beq, jal, blt` (`*` = don't care).

| Inst | BrEq | BrLT | PCSel | ImmSel | BrUn | ASel | BSel | ALUSel | MemRW | RegWEn | WBSel |
|---|---|---|---|---|---|---|---|---|---|---|---|
| add | * | * | 0 | * | * | 0 (Reg) | 0 (Reg) | add | 0 | 1 | 1 (ALU) |
| ori | * | * | 0 | I | * | 0 | 1 (Imm) | or | 0 | 1 | 1 |
| lw | * | * | 0 | I | * | 0 | 1 | add | 0 | 1 | 0 (Mem) |
| sw | * | * | 0 | S | * | 0 | 1 | add | **1** | **0** | * |
| beq | **0/1** | * | **= BrEq** | B | * | 1 (PC) | 1 | add | 0 | 0 | * |
| jal | * | * | **1** | J | * | 1 | 1 | add | 0 | 1 | **2 (PC+4)** |
| blt | * | **0/1** | **= BrLT** | B | **0** | 1 | 1 | add | 0 | 0 | * |
- Full table with every RV32I instruction: [Week 8 §6](../Week%208.md).

## 3. Datapath Timing
**Q 3.1:** Which phases does each instruction use?

| Inst | IF | ID | EX | MEM | WB |
|---|---|---|---|---|---|
| add / ori | ✔ | ✔ | ✔ | | ✔ |
| lw | ✔ | ✔ | ✔ | ✔ | ✔ |
| sw | ✔ | ✔ | ✔ | ✔ | |
| beq | ✔ | ✔ | ✔ | | |
| jal | ✔ | ✔ | ✔ | | ✔ |

**Q 3.2:** Delays: clk-to-q 5, RegFile read 35, RegFile/PC setup 20, mux 15, adder 20, ALU 100, branch comp 50, Imm Gen 45, memory read 300, DMEM setup 200 (ns). Time for `jal`, `lw`, `sw`?

| Inst | Path | Time |
|---|---|---|
| jal | clk-to-q + IMEM + ImmGen + ASel/BSel mux + ALU + WB mux + setup = 5 + 300 + 45 + 15 + 100 + 15 + 20 | **500 ns** |
| lw | 5 + 300 + **max(RegFile 35 + mux 15, ImmGen 45 + mux 15)** + 100 + 300 + 15 + 20 = 5 + 300 + 60 + 100 + 300 + 35 | **800 ns** |
| sw | 5 + 300 + 60 + 100 + DMEM setup 200 | **665 ns** |
- Trick: the two ALU inputs are computed **in parallel** → take the **max**.

**Q 3.3 – 3.4:** Critical path and max clock?
**Ans:** **lw** (800 ns) → f_max = 1 / 800 ns = **1.25 MHz**.

**Q 3.5:** Why is single-cycle wasteful?
**Ans:** Most hardware is idle at any moment, and **every** instruction waits the 800 ns that only `lw` needs.

**Q 3.6:** How to improve?
**Ans:** **Pipeline**: registers between stages cut the combinational path → shorter period, one instruction finishes per (short) cycle ([Week 9](../Week%209.md)).
