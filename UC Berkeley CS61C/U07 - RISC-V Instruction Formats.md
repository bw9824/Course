# U07 - RISC-V Instruction Formats

## Big Picture
- **Stored-program concept**: instructions are just 32-bit numbers in memory, same as data.
- RV32I uses **6 formats**; all 32 bits; register fields always in the **same positions** → decoder can read registers before knowing the instruction type (key for a fast datapath).

---

## 1. The Six Formats
```
          31        25 24   20 19   15 14  12 11         7 6      0
R-type  | funct7      | rs2   | rs1   |funct3| rd          | opcode |
I-type  | imm[11:0]           | rs1   |funct3| rd          | opcode |
S-type  | imm[11:5]   | rs2   | rs1   |funct3| imm[4:0]    | opcode |
B-type  |imm[12|10:5] | rs2   | rs1   |funct3| imm[4:1|11] | opcode |
U-type  | imm[31:12]                         | rd          | opcode |
J-type  | imm[20|10:1|11|19:12]              | rd          | opcode |
```

| Format | Used by | Opcode |
|---|---|---|
| R | `add sub and or xor sll srl sra slt sltu` | `0110011` |
| I | arithmetic-imm (`addi`, `slli` …) | `0010011` |
| I | loads (`lw lb lh lbu lhu`) | `0000011` |
| I | `jalr` | `1100111` |
| S | stores (`sw sh sb`) | `0100011` |
| B | branches (`beq bne blt bge bltu bgeu`) | `1100011` |
| U | `lui` / `auipc` | `0110111` / `0010111` |
| J | `jal` | `1101111` |
- `funct3` / `funct7` select the operation within an opcode (e.g., `add` vs `sub` differ only in funct7 bit 30; `srl` vs `sra` too).

## 2. Why the Weird Immediate Bit Orders?
- **Sign bit is always inst[31]** → sign-extension starts immediately, in parallel with decode.
- S-type splits imm so that `rs1`, `rs2`, `rd` positions don't move.
- B / J scramble bits so most immediate bits stay in the **same positions as in S / I** → fewer muxes in the immediate generator.
- B and J immediates have an implicit **bit 0 = 0** (offsets in units of 2 bytes, to allow 16-bit compressed instructions).

| Instruction | Immediate | Range |
|---|---|---|
| I / S | 12-bit signed | −2048 … 2047 bytes |
| B | 13-bit signed (LSB = 0) | ±4 KiB |
| J (`jal`) | 21-bit signed (LSB = 0) | ±1 MiB |
| U | upper 20 bits | — |
- Far jump: `auipc t0, hi20` + `jalr ra, lo12(t0)` → full 32-bit PC-relative range.

## 3. Encoding Examples
**`add x5, x6, x7`** (R-type)
| funct7 | rs2 | rs1 | funct3 | rd | opcode |
|---|---|---|---|---|---|
| 0000000 | 00111 | 00110 | 000 | 00101 | 0110011 |
→ `0000 0000 0111 0011 0000 0010 1011 0011` = **`0x007302B3`**

**`addi x5, x6, -1`** (I-type)
| imm[11:0] | rs1 | funct3 | rd | opcode |
|---|---|---|---|---|
| 111111111111 | 00110 | 000 | 00101 | 0010011 |
→ **`0xFFF30293`**

## 4. Decoding Procedure (exam skill)
1. Hex → binary.
2. Look at **opcode [6:0]** → format.
3. Split fields by format; use funct3/funct7 to name the instruction.
4. Reassemble the immediate (watch the bit order for B/J) and sign-extend.

## 5. PC-Relative Addressing
- Branches/jumps store **offset from current PC**, not absolute address → code is **position-independent**; moving the whole program doesn't require changing branches.
- Only absolute addresses (e.g., `la` of global data via `lui`) need relocation → see [[U08 - CALL Compiler Assembler Linker Loader]].

> 💡 For the Logisim CPU (Proj 3), the **Immediate Generator** is a pure-combinational block: input inst[31:7] + ImmSel, output 32-bit sign-extended imm. Build it by wiring bit slices per format.
