# U05 - RISC-V Intro and Instructions

## Big Picture
- **ISA (Instruction Set Architecture)** = contract between software and hardware.
- **RISC-V**: open, simple, load-store RISC ISA from Berkeley. CS61C uses **RV32I** (32-bit, base integer).
- Design principle: **simplicity favors regularity**, smaller is faster, make the common case fast.

---

## 1. Registers
- 32 registers `x0`–`x31`, each 32 bits (RV32). `x0` is **hard-wired to 0**.
- `pc` is separate (not one of the 32).

| Register | ABI name | Use | Saved by |
|---|---|---|---|
| x0 | `zero` | constant 0 | — |
| x1 | `ra` | return address | caller |
| x2 | `sp` | stack pointer | callee |
| x3 | `gp` | global pointer | — |
| x4 | `tp` | thread pointer | — |
| x5–x7, x28–x31 | `t0`–`t6` | temporaries | caller |
| x8 | `s0` / `fp` | saved / frame pointer | callee |
| x9, x18–x27 | `s1`–`s11` | saved | callee |
| x10–x11 | `a0`–`a1` | args / return values | caller |
| x12–x17 | `a2`–`a7` | args | caller |

## 2. Arithmetic / Logic
```asm
add  x5, x6, x7     # x5 = x6 + x7
sub  x5, x6, x7
addi x5, x6, -10    # 12-bit signed immediate (−2048..2047); no subi
and / or / xor      # andi / ori / xori
sll / srl / sra     # shift left logical, right logical, right arithmetic (keeps sign)
slli x5, x6, 3      # x5 = x6 * 8
slt  x5, x6, x7     # x5 = (x6 < x7) ? 1 : 0   (signed); sltu = unsigned
```
- Pseudo-instructions: `mv rd, rs` = `addi rd, rs, 0`; `li rd, imm` = `lui`+`addi`; `nop` = `addi x0, x0, 0`; `not` = `xori rd, rs, -1`.

## 3. Memory: Load / Store
- **Byte-addressed**, little endian. Only loads/stores touch memory (load-store architecture).
```asm
lw  x5, 8(x6)      # x5 = Mem[x6 + 8]          (word, 4 B)
sw  x5, 8(x6)      # Mem[x6 + 8] = x5
lb / lbu           # load byte, sign- / zero-extend
lh / lhu           # halfword
sb / sh
```
- C → asm: `A[3] = h + A[2];` with `int *A` in `x10`, h in `x5`:
```asm
lw  t0, 8(x10)     # A[2] → offset 2*4
add t0, x5, t0
sw  t0, 12(x10)    # A[3] → offset 3*4
```

## 4. Branches and Jumps
```asm
beq  rs1, rs2, L   # if equal
bne  rs1, rs2, L
blt / bge          # signed
bltu / bgeu        # unsigned
jal  rd, L         # rd = pc+4; pc = L
jalr rd, imm(rs1)  # rd = pc+4; pc = rs1 + imm
```
- Pseudo: `j L` = `jal x0, L`; `ret` = `jalr x0, 0(ra)`; `bgt`, `ble` = swapped operands.

### Example: loop
```c
int sum = 0;
for (int i = 0; i < n; i++) sum += A[i];
```
```asm
    # a0 = A, a1 = n
    li   t0, 0        # sum
    li   t1, 0        # i
loop:
    bge  t1, a1, done
    slli t2, t1, 2    # i * 4
    add  t2, a0, t2
    lw   t3, 0(t2)
    add  t0, t0, t3
    addi t1, t1, 1
    j    loop
done:
    mv   a0, t0
```

## 5. Upper Immediates
- `lui rd, imm20` → rd = imm20 << 12.
- `auipc rd, imm20` → rd = pc + (imm20 << 12) → PC-relative addressing.
- `li x5, 0xDEADBEEF` → `lui x5, 0xDEADC` + `addi x5, x5, -0x111` (because `addi` sign-extends; upper part must be +1 when bit 11 is set).

> 💡 Tool: **Venus** (RISC-V simulator used by CS61C) — step through code and watch registers/memory.
