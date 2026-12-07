# U12 - Control Logic

## Big Picture
- Control = **combinational** function: `(inst, BrEq, BrLT) → {PCSel, ImmSel, RegWEn, BrUn, ASel, BSel, ALUSel, MemRW, WBSel}`.
- Two implementations: **ROM (lookup table)** or **hand-built logic**.
- Datapath: [[U11 - Single-Cycle Datapath]].

---

## 1. Control Table (RV32I subset)
`*` = don't care

| Inst | BrEq | BrLT | PCSel | ImmSel | BrUn | ASel | BSel | ALUSel | MemRW | RegWEn | WBSel |
|---|---|---|---|---|---|---|---|---|---|---|---|
| add | * | * | +4 | * | * | Reg | Reg | Add | Read | 1 | ALU |
| sub | * | * | +4 | * | * | Reg | Reg | Sub | Read | 1 | ALU |
| (R-R op) | * | * | +4 | * | * | Reg | Reg | (op) | Read | 1 | ALU |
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

### Patterns to remember
- **Branches never write registers**; jumps always write `PC+4` to rd.
- `ASel = PC` for anything that computes a PC-relative target (branches, `jal`, `auipc`).
- Only stores write memory; only loads select `WBSel = Mem`.
- The comparator works in parallel with the ALU; branch outcome only changes **PCSel**.

## 2. Which Instruction Bits Matter?
- RV32I decode needs only **9 bits**: `inst[30]`, `inst[14:12]` (funct3), `inst[6:2]` (opcode without the always-`11` low bits).
- Plus `BrEq`, `BrLT` → **11 inputs** to control.
- `inst[30]` distinguishes `add`/`sub` and `srl`/`sra`.

## 3. Implementation Options
| | ROM-based | Combinational logic |
|---|---|---|
| How | 11-bit address → word of control bits | AND/OR from the decode equations |
| Pros | Easy to change / add instructions | Smaller, faster |
| Cons | 2^11 entries (mostly unused) | Harder to modify |
| Used in | Prototypes, microcode | Real high-performance CPUs |

### Logic example
```
isAdd  = inst[30]'·funct3==000·opcode==R
PCSel  = isJal + isJalr + (isBeq·BrEq) + (isBne·BrEq') + (isBlt·BrLT) + ...
RegWEn = isR + isI + isLoad + isJal + isJalr + isLui + isAuipc
```

## 4. SystemVerilog Sketch
```systemverilog
always_comb begin
  {PCSel, ImmSel, RegWEn, BrUn, ASel, BSel, ALUSel, MemRW, WBSel} = '0;  // defaults
  unique case (opcode)
    7'b0110011: begin RegWEn = 1; ALUSel = {inst30, funct3}; WBSel = WB_ALU; end      // R
    7'b0010011: begin RegWEn = 1; BSel = 1; ImmSel = IMM_I;  ALUSel = ...; end       // I-arith
    7'b0000011: begin RegWEn = 1; BSel = 1; ImmSel = IMM_I;  WBSel = WB_MEM; end     // load
    7'b0100011: begin MemRW = 1;  BSel = 1; ImmSel = IMM_S; end                      // store
    7'b1100011: begin ASel = 1;   BSel = 1; ImmSel = IMM_B; BrUn = funct3[1];
                      PCSel = branch_taken(funct3, BrEq, BrLT); end                   // branch
    7'b1101111: begin RegWEn = 1; ASel = 1; BSel = 1; ImmSel = IMM_J; PCSel = 1; WBSel = WB_PC4; end // jal
    7'b1100111: begin RegWEn = 1; BSel = 1; ImmSel = IMM_I; PCSel = 1; WBSel = WB_PC4; end           // jalr
    default: ;
  endcase
end
```
- `BrUn = funct3[1]` works because `bltu`/`bgeu` have funct3 = `110`/`111`.

> 💡 Verification idea: run the same RISC-V test program on my CPU and a reference simulator (Venus / Spike), dump register file + memory each cycle, and diff. This is the core of CPU DV work.
