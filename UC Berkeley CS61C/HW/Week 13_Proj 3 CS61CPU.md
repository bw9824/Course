# Project 3 — CS61CPU (Logisim RISC-V CPU)
Part A due Wed 10/21/2026 (20%), Part B due Fri 11/20/2026 (80%), local. Notes: [Week 7](../Week%207.md), [Week 8](../Week%208.md), [Week 9](../Week%209.md) · Labs: [Lab 5](../Lab/Week%209_Lab%205.md), [Lab 6](../Lab/Week%2011_Lab%206.md) · Worksheets: [Disc 8](Week%209_Disc%208.md), [Disc 9](Week%2010_Disc%209.md).
- `bash test.sh download_tools`, `java -jar tools/logisim-evolution.jar`. Circuits must not rely on **floating** values (Gradescope design-rule check).

## Part A — `addi` CPU
| Task | Build | Notes |
|---|---|---|
| 1 | **ALU** (`alu.circ`) | built-in arithmetic components allowed; only defined ALUSel values tested (7 pts) |
| 2 | **RegFile** (`regfile.circ`) | 32 × 32-bit, 2 read + 1 write; **x0 always reads 0**; extra debug outputs ra, sp, t0, t1, t2, s0, s1, a0 (8 pts) |
| 3 | **Imm Gen** (`imm-gen.circ`) | Part A only needs the I-type immediate |
| 4 | **Datapath** (`cpu.circ`) for `addi` | rs1 → ReadIndex1, rd → WriteIndex, A = ReadData1, B = imm, ALUSel = 0 (add), RegWEn = 1, WriteData = ALU result; leave DMEM pins undriven (5 pts) |

### ALUSel encoding (course table)
| ALUSel | Op | ALUSel | Op |
|---|---|---|---|
| 0 | add | 8 | mul (low 32 bits) |
| 1 | sll | 9 | mulh (high 32, signed) |
| 2 | slt | 10 | — |
| 3 | — | 11 | mulhu (high 32, unsigned) |
| 4 | xor | 12 | sub |
| 5 | srl | 13 | sra |
| 6 | or | 14 | — |
| 7 | and | 15 | bsel (pass B, for `lui`) |
- add / sll / slt / xor / srl / or / and = their funct3 (0–7), but **sub = 12** and **sra = 13**, mul* = 8–11 → ALUSel is **not** simply {inst[30], funct3}; the control (ROM or logic) must map it.

### RegFile ports
| Port | Width | Port | Width |
|---|---|---|---|
| ReadIndex1 (rs1) | 5 | ReadData1 | 32 |
| ReadIndex2 (rs2) | 5 | ReadData2 | 32 |
| WriteIndex (rd) | 5 | RegWEn | 1 |
| WriteData | 32 | clk | 1 |
- Build one register with its Enable pin, copy it (Ctrl/Cmd+D); decoder on WriteIndex AND RegWEn → enables; two 32:1 muxes for the reads; register 0 = constant 0.

## Part B — Full RV32I (+ mul)
| Task | Instructions | Main additions |
|---|---|---|
| 5 | I-type: `addi andi ori xori slli srli srai slti` | **control logic** (ROM via priority encoder, or combinational) drives ALUSel, RegWEn… |
| 6 | R-type: `add sub and or xor sll srl sra slt mul mulh mulhu` | rs2 to RegFile, **BSel** mux |
| 7 | B-type: `beq bne blt bge bltu bgeu` | `branch-comp.circ`, Imm Gen B, **ASel** (PC / rs1), **PCSel** |
| 8 | loads / stores: `lb lh lw sb sh sw` | Imm Gen S, `partial_load.circ` (pick + sign-extend byte/half), `partial_store.circ` (**MemWriteMask** + shifted data) |
| 9 | `jal jalr auipc lui` | Imm Gen U (the `<< 12` is done **inside** Imm Gen) and J; WBSel gets PC + 4; `lui` uses ALUSel 15 (bsel) |
| 10 | **2-stage pipeline** | see below |
- Grading: 36 instructions × 1.5 + integration tests 12 × 2 + feedback 2 = 80 pts.

### Partial loads / stores (byte-addressed memory, word-wide port)
| Instruction | Address bits [1:0] select | Data |
|---|---|---|
| `lb` / `lbu` | which byte of the word | sign- / zero-extend 8 → 32 |
| `lh` / `lhu` | which half (offset 0 or 2) | sign- / zero-extend 16 → 32 |
| `sb` | write mask `0001 << offset` | data shifted left by 8·offset |
| `sh` | write mask `0011 << offset` | data shifted left by 8·offset |
| `sw` | mask `1111` | as is |

### Task 10 — 2-stage pipeline
![CS61C_Proj3_two_stage|850](Picture/CS61C_Proj3_two_stage.png)
- Stage 1 = **IF**; stage 2 = **ID + EX + MEM + WB**. Pipeline registers on left-to-right signals crossing the boundary (instruction, PC); none on feedback paths.
- Stage 1 and stage 2 need **different PCs** (stage 2 uses its instruction's PC for branches/`auipc`/`jal` link).
- After reset the instruction register = 0 → treat as a nop.
- **Control hazard**: taken branch or any jump in stage 2 → **flush** stage 1 by injecting `addi x0 x0 0` = **`0x00000013`**; decide whether the flush mux sits before or after the instruction register, and which PC to fetch.
- No data hazards: only one instruction is past fetch, so register reads always see written values.
- Tests: add **`-p`** to test commands for the pipelined CPU (non-pipelined tests fail on it).
