# RISC-V 5-Stage Pipeline, Hazards
Lec 23 (5-Stage Pipeline I) · Lec 24 (Pipeline II – Hazards) · Lec 25 (Pipeline III – Hazards, Continued) · Lab 6 (CPU, Pipelining) · HW 7 · Project 3B
Practice: [Disc 9](HW/Week%2010_Disc%209.md) · [Lab 6](Lab/Week%2011_Lab%206.md) · [Proj 3](HW/Week%2013_Proj%203%20CS61CPU.md)

## 1. Performance Measures
| Measure | Meaning |
|---|---|
| **Latency** | time for **one** task to finish |
| **Throughput** | tasks finished per unit time |
| Energy efficiency | energy per task (e.g., per instruction) |
- Analogy: sports car (2 people, 200 mph) vs bus (50 people, 50 mph) moving 100 people 50 miles → car has better **latency** per trip, bus has better **throughput** and energy per passenger.
- Pipelining improves **throughput**, not latency.

## 2. Pipelining Laundry
- Wash → dry → fold → put away, 30 min each. 4 loads: sequential = 8 h; pipelined = 3.5 h.
- Speedup ≤ number of stages, limited by the **slowest stage** and by the time to **fill / drain** the pipeline.

## 3. The 5-Stage RISC-V Pipeline
![CS61C_W9_pipeline_regs|950](HW/Picture/CS61C_W9_pipeline_regs.png)
- Same datapath as [Week 8](Week%208.md), cut into IF | ID | EX | MEM | WB by **pipeline registers**.

| Register | Carries forward |
|---|---|
| IF/ID | PC, instruction |
| ID/EX | PC, R[rs1], R[rs2], imm, instruction |
| EX/MEM | PC, ALU result, R[rs2] (store data), instruction |
| MEM/WB | ALU result, DMEM read data, PC + 4, instruction |
- The **instruction bits travel with the instruction** → control signals and **rd** are decoded at each stage from that stage's copy (otherwise WB would write the wrong register).

![CS61C_W9_waterfall|800](HW/Picture/CS61C_W9_waterfall.png)

| | Single-cycle | 5-stage pipelined |
|---|---|---|
| Clock period | 800 ps | **200 ps** (slowest stage) |
| Latency of one instruction | 800 ps | 5 × 200 = **1000 ps** (worse) |
| Throughput | 1 / 800 ps | 1 / 200 ps → **4× better** |
- Not 5× because stages are **unbalanced** (ID and WB only need 100 ps but get a 200 ps slot).

## 4. Iron Law of Processor Performance
**Time / Program = (Instructions / Program) × (Cycles / Instruction) × (Time / Cycle)**

| Factor | Affected by |
|---|---|
| Instructions / program | algorithm, compiler, ISA |
| **CPI** | microarchitecture (pipeline, stalls, superscalar) |
| Time / cycle | critical path, technology, pipeline depth |
- Single-cycle: CPI = 1, long cycle. Pipelined: CPI ≈ 1 (+ stalls), short cycle.

## 5. Superscalar and Energy (briefly)
- **Superscalar** / multiple issue: fetch and execute several instructions per cycle → CPI < 1 (talk about **IPC** = 1 / CPI). Needs more hardware + out-of-order execution and a reorder buffer.
- Energy per operation ∝ C·V². Deeper pipelines and higher f cost power → part of why clock rates stopped rising (power wall → multicore, [Week 11](Week%2011.md)).

## 6. Hazards
- **Hazard** = situation that prevents the next instruction from executing in the next cycle.

| Type | Cause | Fixes |
|---|---|---|
| **Structural** | two instructions need the same hardware in the same cycle | more hardware |
| **Data** | an instruction needs a result that isn't written yet | forwarding, stall, code scheduling |
| **Control** | the next PC depends on a branch/jump not resolved yet | stall, predict + flush |
- **Stalling** (inserting `nop` bubbles) always works but is the **last resort**.

## 7. Structural Hazards
| Conflict | CS61C solution |
|---|---|
| IF reads memory while MEM reads/writes it | **separate IMEM and DMEM** (L1 I-cache / D-cache) |
| ID reads registers while WB writes one | RegFile with **2 read + 1 write port** |

## 8. Data Hazards
### 8.1 Register File: Write-then-Read
- Assumption in CS61C: WB **writes in the first half** of the cycle, ID **reads in the second half** → an instruction in ID sees the value written by the instruction in WB **in the same cycle** (no hazard).
- Without this (write only at the next edge) that case is also a data hazard. May not hold in very high-frequency designs.

### 8.2 Forwarding (Bypassing)
![CS61C_W9_forwarding|900](HW/Picture/CS61C_W9_forwarding.png)
- Result is ready at the end of EX, but written to the RegFile only in WB → send it **directly** to the ALU inputs of later instructions.
- Two forwarding paths per ALU input:
  1. **EX/MEM → EX** (instruction right after)
  2. **MEM/WB → EX** (two instructions after)
- ASel/BSel muxes get extra inputs; selects come from comparing register numbers.
- **Forwarding condition** (EX/MEM path): `EX/MEM.RegWEn && EX/MEM.rd != 0 && EX/MEM.rd == ID/EX.rs1` (same for rs2).

### 8.3 Stalls and Hazard Detection
- **Hazard detection unit** in ID compares the `rd` of older instructions with the `rs1`/`rs2` of the instruction in ID.
- To stall: zero the control signals (bubble), **stop the PC**, and **hold IF/ID**.

### 8.4 Load-Use Hazard
- A load's data exists only **after MEM** → the very next instruction can't get it in time for its EX, even with forwarding.
- Hardware: **stall 1 cycle**, then forward **MEM/WB → EX**.
- Software: **code scheduling** — put an independent instruction in the **load delay slot**.
```asm
# before: 2 stalls                      # after: 0 stalls
lw  t0 0(a0)                            lw  t0 0(a0)
lw  t1 4(a0)                            lw  t1 4(a0)
add t2 t0 t1   # stall (t1)             lw  t3 8(a0)     # moved up
sw  t2 12(a0)                           add t2 t0 t1
lw  t3 8(a0)                            sw  t2 12(a0)
add t4 t0 t3   # stall (t3)             add t4 t0 t3
sw  t4 16(a0)                           sw  t4 16(a0)
```

## 9. Control Hazards
![CS61C_W9_control_hazard|900](HW/Picture/CS61C_W9_control_hazard.png)
- Branch comparator result is ready in **EX**, but in the CS61C 5-stage pipeline **PCSel is applied in MEM** → by then **3 later instructions** (in IF, ID, EX) have been fetched.

| Approach | Cost |
|---|---|
| Stall every branch until MEM | **3 cycles per branch**, taken or not |
| **Predict not taken** (CS61C) + **flush** | **0** if not taken; **3** if taken (IF/ID/EX instructions → nops) |
| Static prediction | fixed guess (e.g., backward taken / forward not taken) |
| **Dynamic branch prediction** | hardware remembers each branch's history (e.g., 2-bit counters); penalty only on **mispredict**; used by all modern CPUs |
- Predict-not-taken is good when branches are rarely taken, bad for loops (taken every iteration).

## 10. CPI with Stalls
**CPI = 1 + (load-use frequency × 1) + (taken-branch frequency × 3) + …**
- Example: 20% loads, half followed immediately by a use; 15% branches, 60% taken.
  - CPI = 1 + 0.20 × 0.5 × 1 + 0.15 × 0.6 × 3 = 1 + 0.10 + 0.27 = **1.37**
  - Time per instruction = 1.37 × 200 ps ≈ 274 ps vs 800 ps single-cycle → still ~**2.9×** faster.

> 💡 Fa26 Project 3B uses a **2-stage pipeline** (IF | rest), so only control hazards matter there: flush the fetched instruction with `0x00000013` (nop) on a taken branch / jump ([Proj 3](HW/Week%2013_Proj%203%20CS61CPU.md)). Extending it to 5 stages with a forwarding unit + hazard detection in SystemVerilog is a strong digital-design resume project.
