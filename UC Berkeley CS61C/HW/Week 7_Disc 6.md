Discussion 6 — Instruction Formats, Addressing, Two-Pass Assembly · notes: [Week 5](../Week%205.md), [Week 6](../Week%206.md)

## 1. Instruction Translation
**Q 1.1:** Assembly → binary / hex.

**a) `addi s1 x0 -24`** (I-type)

| imm[11:0] | rs1 | funct3 | rd | opcode |
|---|---|---|---|---|
| 1111 1110 1000 | 00000 (x0) | 000 | 01001 (s1 = x9) | 0010011 |
→ **`0xFE800493`**

**b) `sh s1 4(t1)`** (S-type)

| imm[11:5] | rs2 | rs1 | funct3 | imm[4:0] | opcode |
|---|---|---|---|---|---|
| 0000000 | 01001 (s1) | 00110 (t1 = x6) | 001 (sh) | 00100 | 0100011 |
→ **`0x00931223`**

**Q 1.2:** Hex → assembly.

**a) `0xFE050CE3`** = `1111111 00000 01010 000 11001 1100011`
- opcode `1100011` → **B-type**, funct3 `000` → **beq**; rs1 = x10 (a0), rs2 = x0.
- imm[12] = 1, imm[10:5] = 111111, imm[4:1] = 1100, imm[11] = 1, imm[0] = 0 → `1 1 111111 1100 0` = **−8**.
- → **`beq a0 x0 -8`**

**b) `0x234554B7`**
- opcode `0110111` → **lui**; rd = bits 11:7 = `01001` = s1; imm = `0x23455`.
- → **`lui s1 0x23455`**

**Q 1.3:** Code starts at `0x002CFF00`: `loop:` at …00, `jal ra foo` at …04, `bne t1 zero loop` at …08, `foo:` at …2C. Encode the `jal` and `bne`; what is `ra` inside `foo`?
**Ans:**

| Instruction | Offset | Encoding |
|---|---|---|
| `jal ra foo` | 0x2C − 0x04 = **+0x28** (40) | **`0x028000EF`** |
| `bne t1 x0 loop` | 0x00 − 0x08 = **−8** | **`0xFE031CE3`** |
- `ra` = PC of the `jal` + 4 = **0x002CFF08**.

## 2. Addressing Range
| Mode | Used by | Target |
|---|---|---|
| Base + displacement | loads / stores | R[rs1] + imm |
| PC-relative | branches, `jal` | PC + imm |
| Register | `jalr`, `jr`, `ret` | R[rs1] (+ imm) |

**Q 2.1:** How many 32-bit instructions can one branch reach? (16-bit compressed instructions must be supported.)
**Ans:** 12 stored bits + implicit 0 = 13-bit signed **byte** offset: −2¹² … 2¹² − 2 bytes → **−2¹⁰ … 2¹⁰ − 1 instructions** (÷ 4).

**Q 2.2:** Same for a jump.
**Ans:** `jal`: 20 bits + implicit 0 = 21-bit byte offset: −2²⁰ … 2²⁰ − 2 bytes → **−2¹⁸ … 2¹⁸ − 1 instructions**. (`jalr` only has 12 bits, but adds them to a register.)

## 3. Two-Pass Assembly
Program: `.data msg: .string "Hello World"`; `.text` from 0x0C: `add`, `addi`, `loop: beq t0 t1 end` (0x14), `addi`, `la a0 msg`, `jal ra printf`, `n: addi` (0x24), `j loop`, `end: ret` (0x2C).

**Q 3.1:** Is it true that compiler output may contain pseudo-instructions?
**Ans:** **True** (`la`, `j`, `ret`, …); the assembler expands them.

**Q 3.2:** Symbol table after pass 1?

| Label | Address |
|---|---|
| msg | unknown until link time (static data, absolute address) |
| loop | 0x14 |
| n | 0x24 |
| end | 0x2C |
| printf | not listed — defined in another file |

**Q 3.3:** After pass 1, which instructions still have unresolved addresses?
**Ans:** **`beq t0 t1 end`** (forward reference), **`la a0 msg`** (absolute data address), **`jal ra printf`** (external).

**Q 3.4:** After pass 2 (before linking)?
**Ans:** `beq` is now resolved (pass 1 recorded `end`). **`la a0 msg`** and **`jal ra printf`** still need the **linker** (relocation table entries).
