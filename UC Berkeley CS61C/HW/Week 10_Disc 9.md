Discussion 9 — Pipelining and Hazards · notes: [Week 9](../Week%209.md)
Delays: clk-to-q 30, setup 20, hold 10, branch comp 75, ALU 200, Imm Gen 15, mux 25, RegFile read 100, RegFile setup 20, memory read 250, DMEM write setup 200 (ps).

## 1. Datapath Review
**Q 1.1:** True/false: the single-cycle datapath uses the outputs of every unit for every instruction.
**Ans:** **False.** Every unit computes every cycle, but control signals (muxes, write enables) **ignore** the outputs that instruction doesn't need.

**Q 1.2:** True/false: single-cycle stages can run in parallel to speed up one instruction.
**Ans:** **False.** Each stage needs the previous stage's result. Overlapping **different** instructions needs pipeline registers.

**Q 1.3:** Which instruction sets the critical path?
**Ans:** **Loads** (use all 5 phases).

**Q 1.4:** Why is single-cycle inefficient?
**Ans:** Hardware sits idle; the clock is as slow as the slowest instruction.

## 2. Performance
**Q 2.1:** Fastest single-cycle clock period?
**Ans:** load path = PC clk-to-q + IMEM + RegFile read + BSel mux + ALU + DMEM read + WB mux + RegFile setup = 30 + 250 + 100 + 25 + 200 + 250 + 25 + 20 = **900 ps**.
- (RegFile 100 > Imm Gen 15, so the register path is the longer ALU input.)

**Q 2.2:** Fastest 5-stage pipelined period?

| Stage | Longest Reg → Reg path | ps |
|---|---|---|
| IF | 30 + IMEM 250 + 20 | **300** |
| ID | 30 + RegFile 100 + 20 | 150 |
| EX | 30 + mux 25 + ALU 200 + 20 | 275 |
| MEM | 30 + DMEM 250 + 20 | **300** |
| WB | 30 + mux 25 + 20 | 75 |
→ **300 ps** (slowest stage).

**Q 2.3:** Instructions per cycle at steady state?
**Ans:** Both ≈ **1** (CPI ≈ 1); real pipelines are a bit worse because of stalls.

**Q 2.4:** Frequency and throughput?
**Ans:** Single-cycle 1/900 ps ≈ **1.11 GHz**; pipelined 1/300 ps ≈ **3.33 GHz** → throughput = f / CPI → ~3× more instructions/s.

**Q 2.5:** Speedup, and why not 5×?
**Ans:** 900 / 300 = **3×**. Not 5× because (1) every stage pays register overhead (clk-to-q + setup), (2) stages are **unbalanced** (WB 75 ps vs IF/MEM 300 ps). Hazards lower it further.

## 3. Data and Control Hazards
**Q 3.1:** Instruction 1 writes t0; instructions 2 and 3 read t0. Fix with forwarding?
**Ans:** 1 → 2: forward **EX/MEM → EX** (1's ALU result while 1 is in MEM, cycle C4). 1 → 3: forward **MEM/WB → EX** (C5).

**Q 3.2:** How many later instructions can a result's hazard affect?
**Ans:** **3** (those whose ID is in C3, C4, C5). With a write-then-read RegFile, only **2** (the 3rd one reads in the same cycle the value is written).

**Q 3.3:** Which hazard can't forwarding fix?
![CS61C_Disc9_hazards|850](Picture/CS61C_Disc9_hazards.png)
**Ans:** 2 → 3 (t0) is fixed by forwarding. 3 → 4 is a **load-use** hazard: the `lw` result exists only at the end of MEM (C6), but 4 needs it at the start of its EX (C6) → **1 stall (nop)**, then forward MEM/WB → EX.

**Q 3.4:** Reorder to avoid the stall.
**Ans:** Order **2, 3, 1, 4**: independent instruction 1 fills the load delay slot; 2 → 3 still holds.

**Q 3.5:** A branch is instruction 1. Which instructions are at risk, and how many stalls if we always wait?
**Ans:** Instructions 2, 3, 4 may be wrong-path. The decision is used in **MEM (C4)** → **3 stalls** (nops).

**Q 3.6:** Better than stalling?
**Ans:** **Branch prediction** — guess, keep fetching, **flush** on a mispredict. Correct guess saves all 3 cycles.

## 4. Hazards Practice
Code (5-stage, **no forwarding**, write-then-read RegFile):
```asm
1: sub  t1 s0 s1
2: or   s0 t0 t1
3: sw   s1 100(s0)
4: bgeu s0 s2 loop
5: add  t2 x0 x0
```
**Ans:**

| Hazard | Type | Stalls |
|---|---|---|
| 1 → 2 (t1) | data | **2** |
| 2 → 3 (s0) | data | **2** |
| 2 → 4 (s0) | data | 0 more (already covered by the stalls before 3) |
| 4 → 5 | control | 0 if predicted correctly (3 if mispredicted) |
- **4 hazards**, **4 stalls** total with correct prediction.
- Why 2 stalls without forwarding: writer in IF at cycle k → its WB is in cycle k+4. The next instruction would normally be in ID at k+2; with write-then-read its ID can be in the same cycle as the WB (k+4) → it waits **2** cycles.
