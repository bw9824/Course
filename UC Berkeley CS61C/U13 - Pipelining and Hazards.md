# U13 - Pipelining and Hazards

## Big Picture
- **Pipelining**: overlap execution of multiple instructions, like a laundry line.
- Improves **throughput**, not latency (each instruction actually takes slightly longer).
- Cost: **hazards** — situations that prevent the next instruction from executing in the next cycle.

---

## 1. Laundry Analogy
- Wash (30) → Dry (30) → Fold (30) → Put away (30).
- Sequential: 4 loads × 2 h = 8 h. Pipelined: 3.5 h.
- Speedup ≤ number of stages; limited by the **slowest stage** and by fill/drain time.

## 2. 5-Stage RISC-V Pipeline
```
       ┌────┐   ┌────┐   ┌────┐   ┌─────┐   ┌────┐
inst ─►│ IF │─║─│ ID │─║─│ EX │─║─│ MEM │─║─│ WB │
       └────┘   └────┘   └────┘   └─────┘   └────┘
               IF/ID    ID/EX    EX/MEM    MEM/WB   ← pipeline registers
```
- Pipeline registers carry **data and control signals** forward with the instruction.
- `rd` must travel with the instruction to WB (otherwise you'd write the wrong register).

| Cycle | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| inst 1 | IF | ID | EX | MEM | WB | | |
| inst 2 | | IF | ID | EX | MEM | WB | |
| inst 3 | | | IF | ID | EX | MEM | WB |

### Timing (from [[U11 - Single-Cycle Datapath]] example)
| | Single-cycle | Pipelined |
|---|---|---|
| Clock period | 800 ps | 200 ps (slowest stage) |
| Latency per instruction | 800 ps | 5 × 200 = **1000 ps** |
| Throughput | 1 / 800 ps | 1 / 200 ps → **4× faster** |
- Not 5× because stages are **unbalanced** (ID/WB = 100 ps waste half a cycle).

## 3. Hazards
| Type | Cause | Fixes |
|---|---|---|
| **Structural** | Two instructions need the same hardware | Duplicate resources |
| **Data** | Instruction needs a result not yet written | Forwarding, stall, reorder code |
| **Control** | Next PC depends on a branch not yet resolved | Stall, predict, flush |

### 3.1 Structural Hazards
- Memory: IF and MEM both access memory → **separate IMEM and DMEM** (L1 I-cache / D-cache).
- RegFile: ID reads while WB writes → **2 read ports + 1 write port**; write in the **first half** of the cycle, read in the second half (so a value written in WB is readable in ID the same cycle).

### 3.2 Data Hazards
```asm
add  t0, t1, t2     # t0 written in WB (cycle 5)
sub  t4, t0, t3     # wants t0 in ID (cycle 3) ❌
and  t5, t0, t6     # ID cycle 4 ❌
or   t7, t0, s0     # ID cycle 5 ✔ (write-first-half / read-second-half)
```
**Forwarding (bypassing)**: route ALU result from EX/MEM or MEM/WB register straight to ALU inputs.
```
         ┌──────── EX/MEM.ALUout ─────┐
         │  ┌───── MEM/WB.result ──┐  │
         ▼  ▼                      │  │
  ID/EX ─[MUX]─► ALU ─► EX/MEM ────┘──┘
```
- Forwarding condition (EX hazard): `EX/MEM.RegWEn && EX/MEM.rd != 0 && EX/MEM.rd == ID/EX.rs1`.

**Load-use hazard**: can't forward a load result back in time.
```asm
lw   t0, 0(a0)      # data available at end of MEM
add  t1, t0, t2     # needs it at start of EX ❌
```
- Hardware: **stall 1 cycle** (insert a bubble / `nop`), then forward MEM/WB → EX.
- Compiler: **reorder** an independent instruction into the **load delay slot**.
```asm
lw   t0, 0(a0)
lw   t3, 4(a0)      # independent, fills the slot
add  t1, t0, t2     # no stall now
```

### 3.3 Control Hazards
- Branch outcome known in **EX** → 2 instructions after it were already fetched.
- **Predict not taken**: keep fetching PC+4; if branch is taken, **flush** (convert to nops) the 2 wrong instructions → 2-cycle penalty only when taken.
- Reduce penalty: resolve branch earlier (in ID), **branch prediction** (BHT, 2-bit counters), BTB for targets.

| Approach | Penalty |
|---|---|
| Always stall | 2 cycles per branch |
| Predict not taken + flush | 2 cycles per **taken** branch |
| Dynamic prediction | penalty only on **mispredict** |

## 4. Beyond the 5-Stage Pipeline
| Technique | Idea |
|---|---|
| Deeper pipeline | More, shorter stages → higher f, bigger hazard penalties, more power |
| **Superscalar** (multiple issue) | Fetch/issue several instructions per cycle → CPI < 1 (use **IPC**) |
| **Out-of-order** (OoO) | Execute when operands ready; reorder buffer commits in order |
| Register renaming | Removes false (WAR, WAW) dependencies |
- Real data hazard types: **RAW** (true dependency), **WAR** / **WAW** (only in OoO).

## 5. CPI with Stalls
**CPI = 1 + (load-use frequency × 1) + (taken-branch frequency × 2) + …**
- Example: 20% loads, half followed by a use; 15% branches, 60% taken
  - CPI = 1 + 0.2 × 0.5 × 1 + 0.15 × 0.6 × 2 = 1 + 0.1 + 0.18 = **1.28**

> 💡 Proj 3 builds a **2-stage pipeline** (IF | ID-EX-MEM-WB) → only control hazards matter (flush 1 instruction on taken branch/jump). Extending it to 5 stages with a forwarding unit + hazard detection in SystemVerilog = strong digital-design resume project.
