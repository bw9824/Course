# Floating Point, RISC-V Basics, Data Transfer
Lec 8 (Floating Point) · Lec 9 (RISC-V Basics) · Lec 10 (RISC-V Data Transfer) · Lab 3 (RISC-V, Venus) · HW 3, HW 4
Practice: [Disc 3](HW/Week%204_Disc%203.md) · [Disc 4](HW/Week%205_Disc%204.md) · [Lab 3](Lab/Week%205_Lab%203.md)

## 1. Fixed Point (motivation)
- Put the binary point at a fixed position. 6-bit format with 2 integer + 4 fraction bits:
  - `10.1010` = 2 + 0.5 + 0.125 = **2.625**
  - Range 0 … `11.1111` = 3.9375, **step size** 2⁻⁴ = 1/16.
- Add = integer add (points already aligned). Multiply = integer multiply, then shift the binary point.
- Problem: to hold 3.16×10¹⁰ **and** 5.29×10⁻¹¹ you'd need ~92 bits → let the point **float** (scientific notation in base 2).

## 2. IEEE 754 Single Precision
![CS61C_W4_ieee754|900](HW/Picture/CS61C_W4_ieee754.png)
- **Normalized**: value = **(−1)ˢ × 1.Significand × 2^(Exponent − 127)**
- Exponent stored in **bias notation**, bias = 2⁸⁻¹ − 1 = **127** ([Week 1](Week%201.md)) → floats compare like sign-magnitude integers.
- The leading `1.` is **implicit** (not stored) → 24 bits of precision from 23 stored bits.

| | Single (`float`) | Double (`double`) |
|---|---|---|
| Sign | 1 | 1 |
| Exponent | 8 (bias 127) | 11 (bias 1023) |
| Significand | 23 | 52 |
| ≈ decimal digits | 7 | 16 |

### 2.1 Decimal → Float: −0.75
1. 0.75 = 0.11₂ = **1.1₂ × 2⁻¹**
2. S = 1; Exponent = −1 + 127 = 126 = `0111 1110`; Significand = `100 0000 …`
3. `1 01111110 10000000000000000000000` = **`0xBF40_0000`**

### 2.2 Float → Decimal: `0x4120_0000`
1. `0 10000010 0100…` → S = 0, Exponent = 130 → 130 − 127 = 3
2. 1.01₂ × 2³ = 1010₂ = **10.0**

### 2.3 Another: 2.625
- 10.101₂ = 1.0101₂ × 2¹ → Exponent 128 = `1000 0000`, Significand `0101 0…` → **`0x4028_0000`**

## 3. Special Numbers
| Exponent | Significand | Meaning |
|---|---|---|
| 0 | 0 | **±0** (two zeros!) |
| 0 | ≠ 0 | **Denormalized**: (−1)ˢ × **0**.Significand × 2⁻¹²⁶ |
| 1 … 254 | anything | Normalized |
| 255 | 0 | **±∞** (e.g., 1/0) |
| 255 | ≠ 0 | **NaN** (e.g., 0/0, √−1); NaN ≠ NaN |
- Denorm exponent is **−126, not −127** → no gap between the smallest normal (2⁻¹²⁶) and the largest denorm.
- Smallest positive denorm = 2⁻²³ × 2⁻¹²⁶ = **2⁻¹⁴⁹**. Largest float = (2 − 2⁻²³) × 2¹²⁷ ≈ 3.4×10³⁸.
- **Overflow** = magnitude too big (→ ∞). **Underflow** = nonzero magnitude too small to represent (→ denorm or 0).

![CS61C_W4_fp_number_line|900](HW/Picture/CS61C_W4_fp_number_line.png)

## 4. Step Size and Precision
- Step between neighbors = 2^(Exponent − 127 − 23) → **doubles** every time the exponent goes up by 1.
- Between 2²³ and 2²⁴ the step is 1; above **2²⁴** the step is 2 → `float` can't hold every `int` (16,777,217 rounds).
- Denorms all have the **same** step (2⁻¹⁴⁹).

## 5. Floating Point Gotchas
| Gotcha | Example |
|---|---|
| **Not associative** | `(1e20 + −1e20) + 1 = 1` but `1e20 + (−1e20 + 1) = 0` |
| Many decimals are inexact | `0.1` is a repeating binary fraction → never test floats with `==` |
| Casting | `int → float` may round (> 2²⁴); `float → int` truncates toward 0; `int → double → int` is exact |
| Rounding modes | round-to-nearest-even (default), toward 0, +∞, −∞ |
- Converter for checking homework: h-schmidt.net FloatConverter.

> 💡 ML formats: FP16 (5-bit exp, 10-bit significand), **BF16** (8-bit exp = same range as FP32, 7-bit significand). Relevant for the EEP 524 ResNet-18 engine.

## 6. ISA and RISC-V
- **ISA (Instruction Set Architecture)** = the contract between software and hardware: instructions, registers, memory model.
- **RISC** (small, simple instruction set; complexity in the compiler) vs **CISC** (x86: many complex instructions).
- **RISC-V**: open, from Berkeley; 32/64/128-bit variants. CS61C uses **RV32I** (32-bit base integer) + a few extensions.
- Architecture elements: **processor** (datapath + control + registers + PC) and **memory** (holds instructions **and** data).

## 7. Registers
- **32 registers `x0`–`x31`**, 32 bits each. `x0` is **hard-wired to 0** (writes ignored).
- The **PC** is separate (not one of the 32).
- Registers are fast but few → data that doesn't fit "spills" to memory.

| Register | ABI name | Use |
|---|---|---|
| x0 | `zero` | constant 0 |
| x1 | `ra` | return address |
| x2 | `sp` | stack pointer |
| x3, x4 | `gp`, `tp` | global / thread pointer (**don't use** in CS61C) |
| x5–x7, x28–x31 | `t0`–`t6` | temporaries |
| x8 | `s0` / `fp` | saved / frame pointer |
| x9, x18–x27 | `s1`–`s11` | saved |
| x10–x11 | `a0`–`a1` | arguments **and return values** |
| x12–x17 | `a2`–`a7` | arguments |
- Who saves what → calling convention, [Week 5](Week%205.md).

## 8. Arithmetic, Immediates, Pseudo-instructions
- Syntax: `op rd rs1 rs2` (CS61C/Venus writes **no commas**; commas also accepted).
```asm
add  x5 x6 x7      # x5 = x6 + x7
sub  x5 x6 x7      # x5 = x6 - x7
addi x5 x6 -10     # 12-bit signed immediate: -2048 … 2047 (there is no subi)
and  x5 x6 x7      # also or, xor; andi, ori, xori
sll  x5 x6 x7      # shift left logical; srl, sra (arithmetic keeps sign)
slli x5 x6 3       # x5 = x6 * 8
```
- C → asm: `a = (b + c) - (d + e);` with a–e in s0–s4:
```asm
add t0 s1 s2
add t1 s3 s4
sub s0 t0 t1
```

| Pseudo-instruction | Real instruction(s) |
|---|---|
| `mv rd rs` | `addi rd rs 0` |
| `li rd imm` (small) | `addi rd x0 imm` |
| `li rd imm` (32-bit) | `lui` + `addi` |
| `neg rd rs` | `sub rd x0 rs` |
| `not rd rs` | `xori rd rs -1` |
| `nop` | `addi x0 x0 0` |
- `li x5 0xDEADBEEF` → `lui x5 0xDEADC` + `addi x5 x5 -0x111`. Low 12 bits `0xEEF` have bit 11 = 1 → `addi` **sign-extends** to −0x111, so the upper part is rounded up by 1.

## 9. Memory: Load and Store
- **Load-store architecture**: arithmetic only on registers; only loads/stores touch memory.
- Memory is **byte-addressed** and **little endian**; a word is 4 bytes, so `A[i]` (int) is at `A + 4i`.
```asm
lw  rd offset(rs1)    # rd = Mem[rs1 + offset]           (4 bytes)
sw  rs2 offset(rs1)   # Mem[rs1 + offset] = rs2
lb  / lbu             # 1 byte, sign- / zero-extended to 32 bits
lh  / lhu             # 2 bytes
sb  / sh              # store low 1 / 2 bytes of rs2
```
- No `lwu` / `sbu` in RV32I (a word already fills the register; a store just writes the low bytes).

![CS61C_W4_lb_lbu|850](HW/Picture/CS61C_W4_lb_lbu.png)

### Example: `A[3] = h + A[2];`  (`int *A` in a0, h in s1)
```asm
lw  t0 8(a0)     # A[2]  -> offset 2*4
add t0 s1 t0
sw  t0 12(a0)    # A[3]  -> offset 3*4
```

### Example: Stack Array
```c
int arr[3] = {1, 2, 3};   // local array lives in the stack frame
```
```asm
addi sp sp -12       # make room for 3 ints
li   t0 1
sw   t0 0(sp)        # arr[0]
li   t0 2
sw   t0 4(sp)        # arr[1]
li   t0 3
sw   t0 8(sp)        # arr[2]
# ... use arr via sp ...
addi sp sp 12        # free it before returning
```

> 💡 Tool: **Venus** (CS61C RISC-V simulator) — step through code and watch registers / memory. Lab 3.
