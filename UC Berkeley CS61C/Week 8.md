# RISC-V Single-Cycle Datapath and Control
Lec 20 (Single-Cycle Datapath I) · Lec 21 (Single-Cycle Datapath II) · Lec 22 (Single-Cycle Control) · HW 6 · Project 3A/3B (CS61CPU)
Practice: [Disc 8](HW/Week%209_Disc%208.md) · [Lab 6](Lab/Week%2011_Lab%206.md) · [Proj 3](HW/Week%2013_Proj%203%20CS61CPU.md)

## 1. Processor = Datapath + Control
- **Datapath** ("the brawn"): registers, ALU, memories, muxes — moves and transforms data.
- **Control** ("the brain"): looks at the instruction and sets every mux select / write enable.
- **Single-cycle CPU**: each instruction finishes in **one long clock cycle**.

## 2. Five Phases of Execution
| # | Phase | What happens | Hardware |
|---|---|---|---|
| 1 | **IF** – instruction fetch | inst = IMEM[PC]; compute PC + 4 | PC, IMEM, +4 adder |
| 2 | **ID** – decode / register read | read R[rs1], R[rs2]; build the immediate | RegFile, Imm Gen, Control |
| 3 | **EX** – execute | ALU op / address / branch target; branch compare | ALU, Branch Comp |
| 4 | **MEM** – memory | load or store | DMEM |
| 5 | **WB** – write back | write the result to rd | WBSel mux, RegFile write port |
- Not every instruction uses every phase (`add` skips MEM, `sw` skips WB, `beq` skips MEM and WB).

## 3. State Elements
| Element | Read | Write |
|---|---|---|
| PC | combinational | rising edge (every cycle) |
| RegFile (32 × 32-bit, **2 read + 1 write port**) | combinational: rs1, rs2 in → R[rs1], R[rs2] out | rising edge, only when **RegWEn = 1**; `x0` stays 0 |
| IMEM | combinational (like a ROM) | — |
| DMEM | combinational read | rising edge, when **MemRW = 1** |
- Idealized memories (one-cycle access); real ones are caches ([Week 10](Week%2010.md)).

## 4. Building the Datapath Step by Step
| Step | New instruction | What we add |
|---|---|---|
| 1 | `add` (R) | PC → IMEM → RegFile → ALU → RegFile; `ALUSel` from funct3 + inst[30] |
| 2 | `addi` (I) | **Imm Gen** (I-format) + **BSel** mux (R[rs2] / imm) |
| 3 | `lw` (I) | **DMEM** (addr = ALU result) + **WBSel** mux (ALU / Mem); byte/half loads need extract + extend |
| 4 | `sw` (S) | Imm Gen S-format (**ImmSel**); DMEM write data = R[rs2]; MemRW = 1, RegWEn = 0 |
| 5 | `beq`… (B) | **Branch Comp** (R[rs1] vs R[rs2], **BrUn**) → **BrEq / BrLT**; **ASel** mux (R[rs1] / PC) so the ALU computes PC + imm; **PCSel** mux (PC+4 / ALU) |
| 6 | `jalr` (I), `jal` (J) | WBSel gains **PC + 4** (link); `jalr` target = R[rs1] + imm, `jal` target = PC + imm |
| 7 | `lui`, `auipc` (U) | Imm Gen U-format; ALU "pass B" for `lui`; A = PC for `auipc` |

## 5. The Complete Single-Cycle Datapath
![CS61C_W8_datapath|1000](HW/Picture/CS61C_W8_datapath.png)

| Signal | Width | Meaning |
|---|---|---|
| **PCSel** | 1 | next PC = PC + 4 / ALU result (taken branch or jump) |
| **ImmSel** | 3 | immediate format: 0 = I, 1 = B, 2 = S, 3 = J, 4 = U |
| **RegWEn** | 1 | write rd? |
| **BrUn** | 1 | unsigned branch compare (don't care for non-branches) |
| **ASel** | 1 | ALU A = R[rs1] / PC |
| **BSel** | 1 | ALU B = R[rs2] / imm |
| **ALUSel** | 4 | ALU operation (table below) |
| **MemRW** | 1 | 1 = write DMEM, 0 = read |
| **WBSel** | 2 | write-back: 0 = Mem, 1 = ALU, 2 = PC + 4 |
| BrEq, BrLT | — | **inputs** to control (outputs of the Branch Comparator) |

### ALUSel encoding (CS61C project ALU)
| ALUSel | Op | ALUSel | Op |
|---|---|---|---|
| 0 | add | 8 | mul |
| 1 | sll | 9 | mulh |
| 2 | slt | 10 | — |
| 3 | — | 11 | mulhu |
| 4 | xor | 12 | **sub** |
| 5 | srl | 13 | **sra** |
| 6 | or | 14 | — |
| 7 | and | 15 | **bsel** (pass B, for `lui`) |
- 0–7 equal funct3, but sub / sra / mul* don't follow {inst[30], funct3} → control must translate.

## 6. Control Table
`*` = don't care

| Inst | BrEq | BrLT | PCSel | ImmSel | BrUn | ASel | BSel | ALUSel | MemRW | RegWEn | WBSel |
|---|---|---|---|---|---|---|---|---|---|---|---|
| add | * | * | +4 | * | * | Reg | Reg | Add | Read | 1 | ALU |
| sub | * | * | +4 | * | * | Reg | Reg | Sub | Read | 1 | ALU |
| (other R) | * | * | +4 | * | * | Reg | Reg | (op) | Read | 1 | ALU |
| addi | * | * | +4 | I | * | Reg | Imm | Add | Read | 1 | ALU |
| lw | * | * | +4 | I | * | Reg | Imm | Add | Read | 1 | **Mem** |
| sw | * | * | +4 | S | * | Reg | Imm | Add | **Write** | **0** | * |
| beq | 0 | * | +4 | B | * | PC | Imm | Add | Read | 0 | * |
| beq | 1 | * | **ALU** | B | * | PC | Imm | Add | Read | 0 | * |
| bne | 0 | * | **ALU** | B | * | PC | Imm | Add | Read | 0 | * |
| bne | 1 | * | +4 | B | * | PC | Imm | Add | Read | 0 | * |
| blt | * | 1 | **ALU** | B | 0 | PC | Imm | Add | Read | 0 | * |
| bltu | * | 1 | **ALU** | B | **1** | PC | Imm | Add | Read | 0 | * |
| jalr | * | * | ALU | I | * | Reg | Imm | Add | Read | 1 | **PC+4** |
| jal | * | * | ALU | J | * | PC | Imm | Add | Read | 1 | **PC+4** |
| auipc | * | * | +4 | U | * | PC | Imm | Add | Read | 1 | ALU |
| lui | * | * | +4 | U | * | * | Imm | **B** (pass) | Read | 1 | ALU |

**Patterns to remember**
- Branches **never write a register**; jumps always write **PC + 4** into rd.
- `ASel = PC` for anything that computes a PC-relative target (branches, `jal`, `auipc`).
- Only stores write memory; only loads use `WBSel = Mem`.
- The comparator runs **in parallel** with the ALU; the branch outcome only changes **PCSel**.
- `BrUn = inst[13]` for branches (`bltu`/`bgeu` have funct3 = `110`/`111`).

## 7. Implementing Control
### 7.1 ROM (the CS61C design)
- Only **9 instruction bits** matter for RV32I: **inst[30]**, **inst[14:12]** (funct3), **inst[6:2]** (opcode without the always-`11` bits).
- 9-bit address → ROM → **14-bit control word** (ImmSel 3 + RegWEn 1 + BrUn 1 + ASel 1 + BSel 1 + ALUSel 4 + MemRW 1 + WBSel 2) → split into signals.
- **PCSel** comes from a separate small "**take branch?**" block that combines the branch type with BrEq / BrLT.
```
inst[30], inst[14:12], inst[6:2] ──► [ ROM 2^9 × 14 ] ──► ImmSel, RegWEn, BrUn, ASel, BSel, ALUSel, MemRW, WBSel
inst (branch type) + BrEq + BrLT ──► [ take branch? ] ──► PCSel
```

### 7.2 Combinational Logic
- Sum-of-products per signal, simplified (real chips: logic synthesis).
```
isR    = (opcode == 0110011)
RegWEn = isR + isIarith + isLoad + isJal + isJalr + isLui + isAuipc
PCSel  = isJal + isJalr + isBeq·BrEq + isBne·BrEq' + isBlt·BrLT + isBge·BrLT' + isBltu·BrLT + isBgeu·BrLT'
```

| | ROM | Combinational logic |
|---|---|---|
| Change / add instructions | easy (reprogram) | redesign |
| Size / speed | bigger, slower | smaller, faster |

### 7.3 SystemVerilog Sketch (for my own CPU later)
```systemverilog
always_comb begin
  {ImmSel, RegWEn, BrUn, ASel, BSel, ALUSel, MemRW, WBSel} = '0;   // defaults
  unique case (opcode)
    7'b0110011: begin RegWEn = 1; ALUSel = alu_r(funct7, funct3); WBSel = WB_ALU; end      // R (table above)
    7'b0010011: begin RegWEn = 1; BSel = 1; ImmSel = IMM_I; ALUSel = alu_imm(funct3, inst30); end
    7'b0000011: begin RegWEn = 1; BSel = 1; ImmSel = IMM_I; WBSel = WB_MEM; end            // load
    7'b0100011: begin MemRW = 1;  BSel = 1; ImmSel = IMM_S; end                            // store
    7'b1100011: begin ASel = 1;   BSel = 1; ImmSel = IMM_B; BrUn = funct3[1]; end          // branch
    7'b1101111: begin RegWEn = 1; ASel = 1; BSel = 1; ImmSel = IMM_J; WBSel = WB_PC4; end  // jal
    7'b1100111: begin RegWEn = 1; BSel = 1; ImmSel = IMM_I; WBSel = WB_PC4; end            // jalr
    7'b0110111: begin RegWEn = 1; BSel = 1; ImmSel = IMM_U; ALUSel = ALU_PASS_B; end       // lui
    7'b0010111: begin RegWEn = 1; ASel = 1; BSel = 1; ImmSel = IMM_U; end                  // auipc
    default: ;
  endcase
end
assign PCSel = is_jal | is_jalr | (is_branch & take_branch(funct3, BrEq, BrLT));
```

## 8. Instruction Timing
![CS61C_W8_instruction_timing|850](HW/Picture/CS61C_W8_instruction_timing.png)
- Stage delays: **IF 200, ID 100, EX 200, MEM 200, WB 100 ps** (muxes, control, PC, Imm Gen ≈ 0).

| Instr | Phases used | Total |
|---|---|---|
| add | IF ID EX WB | 600 ps |
| beq | IF ID EX | 500 ps |
| jal | IF ID EX WB | 600 ps |
| **lw** | IF ID EX MEM WB | **800 ps** ← critical path |
| sw | IF ID EX MEM | 700 ps |
- `lw` is the only instruction that uses **both DMEM and RegFile write-back** → critical path PC → IMEM → RegFile → ALU → DMEM → WB mux → RegFile.
- Clock must be ≥ 800 ps → **f_max = 1.25 GHz**, and **every** instruction pays 800 ps → wasteful → pipelining ([Week 9](Week%209.md)).
- Branch timing detail: PCSel is wrong early in the cycle and only becomes stable after register read → ALU (PC + imm) → BrUn setup → branch compare.

> 💡 Project 3: build ALU, RegFile, Imm Gen, Branch Comp as Logisim subcircuits, test each, then wire the datapath, then control. Re-building the same CPU in SystemVerilog with a self-checking testbench (compare register state against Venus/Spike every cycle) is a strong digital-design + DV resume project.
