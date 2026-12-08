# RISC-V Instruction Formats II, CALL, Intro to Synchronous Digital Systems
Lec 14 (Instruction Formats II) · Lec 15 (Compiler, Assembler, Linker, Loader) · Lec 16 (Intro to SDS) · HW 5
Practice: [Disc 6](HW/Week%207_Disc%206.md) · [Disc 7](HW/Week%208_Disc%207.md) · [Proj 2](HW/Week%207_Proj%202%20CS61Classify.md)

## 1. All Six Formats
![CS61C_W6_formats_all|950](HW/Picture/CS61C_W6_formats_all.png)

| Format | Used by | Opcode | Immediate | Range |
|---|---|---|---|---|
| R | reg-reg ALU | `0110011` | — | — |
| I | ALU-imm / loads / `jalr` | `0010011` / `0000011` / `1100111` | 12-bit signed | −2048 … 2047 |
| S | stores | `0100011` | 12-bit signed | −2048 … 2047 |
| **B** | branches | `1100011` | 13-bit signed, **imm[0] = 0** | **±4 KiB** |
| **U** | `lui`, `auipc` | `0110111`, `0010111` | upper 20 bits | — |
| **J** | `jal` | `1101111` | 21-bit signed, **imm[0] = 0** | **±1 MiB** |

## 2. Why the Strange Immediate Bit Orders?
- **inst[31] is always the sign bit** → the immediate generator can start sign-extending before it knows the format.
- `rs1`, `rs2`, `rd` never move → register file read starts right away.
- B is S with the bits **rotated**, J is U with the bits rotated, so most immediate bits sit in the **same instruction positions** across formats → fewer muxes in the Imm Gen ([Week 8](Week%208.md)).
- B / J offsets are multiples of **2** (not 4) so the ISA can support 16-bit compressed instructions (RV32C). Bit 0 is never stored.

## 3. B-Type: Branches Are PC-Relative
- Branch target = **PC + imm** (imm is a byte offset, stored without bit 0).
- PC-relative → code is **position-independent**: moving the whole program doesn't change any branch.

### Encode `beq x19 x10 +16`
imm = 16 = `0 0 000000 1000 0` (imm[12] imm[11] imm[10:5] imm[4:1] imm[0])

| imm[12] | imm[10:5] | rs2 | rs1 | funct3 | imm[4:1] | imm[11] | opcode |
|---|---|---|---|---|---|---|---|
| 0 | 000000 | 01010 | 10011 | 000 | 1000 | 0 | 1100011 |
→ **`0x00A98863`**

### Encode `bne x5 x0 -8` (loop back 2 instructions)
- −8 = `1 1 111111 1100 0` → **`0xFE029CE3`**

## 4. U-Type: `lui` and `auipc`
| Instruction | Does |
|---|---|
| `lui rd imm20` | rd = imm20 << 12 (low 12 bits = 0) |
| `auipc rd imm20` | rd = PC + (imm20 << 12) |
- `lui x10 0x87654` → **`0x87654537`**.
- Build any 32-bit constant: `lui` (upper 20) + `addi` (lower 12). If the lower 12 bits have bit 11 set, `addi` sign-extends a **negative** number → add 1 to the `lui` part (the `li 0xDEADBEEF` example, [Week 4](Week%204.md)).

## 5. J-Type and Long Jumps
- `jal rd offset`: rd = PC + 4, PC = PC + offset, ±1 MiB.
- `jal ra +8` → **`0x008000EF`**. `j -16` (= `jal x0 -16`) → **`0xFF1FF06F`**.
- `jalr` is **I-type**: PC = rs1 + imm (byte offset, no ×2 scaling).
- Jump anywhere in 32-bit space:
```asm
auipc t0 hi20        # t0 = PC + (hi20 << 12)
jalr  ra lo12(t0)    # PC = t0 + lo12
```

## 6. Decoding Procedure (exam skill)
1. Hex → binary (write all 32 bits).
2. **opcode [6:0]** → format.
3. Split fields by format; funct3 (+ funct7 bit 30) → instruction name.
4. Reassemble the immediate in the right bit order, sign-extend from inst[31].
- Example: `0xFE029CE3` → opcode `1100011` (B), funct3 `001` (bne), rs1 = x5, rs2 = x0, imm = −8 → `bne x5 x0 -8`.
- Reference: RV32I Green Card (notes.cs61c.org → misc).

## 7. CALL: From `foo.c` to a Running Program
![CS61C_W6_call_flow|950](HW/Picture/CS61C_W6_call_flow.png)
- **Interpret** (Python: read and run one line at a time; portable, easy to debug) vs **translate** (C: convert to machine code once; much faster to run).

### 7.1 Compiler
- C → assembly (`.s`). Output may contain **pseudo-instructions**.
- Does parsing, optimization (`-O0` … `-O3`), register allocation.

### 7.2 Assembler
- `.s` → **object file** `.o`.
- Reads **directives** (no machine code of their own): `.text`, `.data`, `.globl sym`, `.word`, `.asciiz`/`.string`.
- Replaces pseudo-instructions with real ones (`li`, `la`, `mv`, `j`, `call`).
- **Two passes**: pass 1 records every label's address (needed for **forward references** — branching to a label defined later), pass 2 emits code.
- Resolves PC-relative labels **within the same file**; anything else goes into tables for the linker.

| Object file part | Contents |
|---|---|
| Header | sizes / positions of the other parts |
| Text segment | machine code |
| Data segment | static data in binary |
| **Symbol table** | labels this file defines (`.globl`) and uses from elsewhere |
| **Relocation table** | instructions / data words that need **absolute addresses** patched later |
| Debug info | for gdb |
- Standard format on Linux: **ELF**.

| Reference | Fixed by the assembler? |
|---|---|
| Branch / `jal` to a label in the same file (PC-relative) | ✅ yes |
| `jal` to a function in another file | ❌ relocation entry |
| Absolute address of static data (`la`, `lui`+`addi`) | ❌ relocation entry |

### 7.3 Linker
- Combines several `.o` + libraries → one **executable** (`a.out`). Enables **separate compilation**.
1. Put all text segments together, then all data segments.
2. Resolve every symbol using the symbol tables.
3. Patch every relocation-table entry with the real absolute address.

| | Static linking | Dynamic linking (`.so`, `.dll`) |
|---|---|---|
| Library code | copied into the executable | loaded/linked at run time |
| Binary size | big, self-contained | small, libraries shared in memory |
| Updating a library | relink | just replace the library (but version issues) |

### 7.4 Loader
- Part of the OS (`exec`):
1. Read the header; create an address space big enough for text + data + stack.
2. Copy instructions and data into memory.
3. Copy `argc` / `argv` onto the stack.
4. Initialize registers (`sp` to the stack top, most others 0).
5. Jump to a start-up routine that calls `main`, and calls `exit` when `main` returns.

> 💡 Firmware has no loader: a **linker script** (`.ld`) places `.text` in flash and `.data` / `.bss` in SRAM; boot code copies `.data` from flash to RAM and zeroes `.bss` before calling `main`.

## 8. Intro to Synchronous Digital Systems (Lec 16)
- Hardware is built from **switches** (transistors): **nMOS** conducts when its gate = 1 (pulls output to GND), **pMOS** conducts when gate = 0 (pulls to VDD). **CMOS** pairs them → almost no static power.
- Inverter = 1 pMOS + 1 nMOS; NAND / NOR are the natural CMOS gates (AND = NAND + NOT).
- Signals are read as **low (0) / high (1)**; gates restore levels to the extremes.
- **Propagation delay** = time from an input change to a stable output.
- **Synchronous system**: blocks of **combinational logic** separated by **registers**; only register clock pins connect to the **clock** (~1 GHz, period measured rising edge to rising edge).
- Two kinds of circuits (details in [Week 7](Week%207.md)):

| | Combinational logic (CL) | Sequential / state elements |
|---|---|---|
| Output depends on | current inputs only | inputs **and** stored state |
| Examples | adder, mux, ALU | registers, register file, memory |
