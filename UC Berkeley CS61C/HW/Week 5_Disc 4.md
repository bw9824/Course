Discussion 4 — RISC-V Basics, Memory Access · notes: [Week 4](../Week%204.md), [Week 5](../Week%205.md)

## 1. Array Access
**Q 1.1:** `int arr[] = {1, 2, 3, 4, 5, 6, 0};`, `s0 = &arr[0]`. What does each snippet do?

| Code | Effect |
|---|---|
| a) `lw t0 12(s0)` | t0 = arr[3] = **4** (offset 12 = index 3 × 4) |
| b) `sw t0 16(s0)` | arr[4] = t0 (= **4** after a) |
| c) `slli t1 t0 2` / `add t2 s0 t1` / `lw t3 0(t2)` / `addi t3 t3 1` / `sw t3 0(t2)` | t1 = 16 → t2 = &arr[4] → arr[4] += 1 → arr[4] = **5** |
| d) `lw t0 0(s0)` / `xori t0 t0 0xFFF` / `addi t0 t0 1` | `xori` with 0xFFF (sign-extends to −1) = bitwise NOT, then +1 → t0 = **−arr[0] = −1** |

## 2. C ↔ RISC-V
**Q 2.1:** Check that each RISC-V translation matches its C code.

| C | RISC-V idea | Matches? |
|---|---|---|
| `a = 4; b = 5; c = 6; z = a + b + c + 10;` | 3 × `addi sX x0 imm`, 2 × `add`, 1 × `addi s3 s3 10` | ✔ |
| `*p = 0; a = 2; p[1] = p[a] = a;` | `sw x0 0(s0)`; `sw` a at offset 4; `slli t0 a 2` + `add` → `sw` at p + 8 | ✔ |
| `if (a + a == b) a = 0; else b = a - 1;` | `add t0 s0 s0` / `bne t0 s1 else` / `add s0 x0 x0` / `jal x0 exit` | ✔ (branch on the opposite condition) |
| loop computing 2³⁰ | `s1 = 1`; `slli s1 s1 1` each pass; `beq s0 t0 exit` with t0 = 30 | ✔ |
| `sum = 0; while (n) { sum += n; n--; }` | `beq s0 x0 exit` / `add s1 s1 s0` / `addi s0 s0 -1` / `jal x0 loop` | ✔ (= n + … + 1) |

## 3. Memory Access (little endian)
**Q 3.1:** Given memory words, run `addi t0 t0 4`, `lw t1 0(t0)…`, `lh`, `lb`… What ends up in each register?

| Register | Value | How |
|---|---|---|
| t0 | **0x00FF0004** | 0x00FF0000 + 4 |
| t1 | **36 (0x24)** | `lw` of the word at 0x00FF0000 |
| t2 | **0x0000000C** | `lh 2(t0)` → halfword at 0x00FF0006 = 0x000C, sign-extended (positive) |
| s0 | **0xDEADB33F** | `lw 0(t1)` → word at address 0x24 |
| s1 | **0xFFFFFFC5** | `lb 3(t2)` → byte at 0x0F = 0xC5, **sign-extended** (bit 7 = 1) |

**Q 3.2:** All memory starts at 0. t0 = 0xABADCAF8, t1 = 0xF0120504, t2 = 0xBEEFDAB0. Run:
```asm
sw   t0 0(t1)    # Mem[0xF0120504] = 0xABADCAF8
addi t0 t0 4     # t0 = 0xABADCAFC
sh   t1 2(t0)    # Mem16[0xABADCAFE] = 0x0504
sh   t2 0(t0)    # Mem16[0xABADCAFC] = 0xDAB0
lw   t3 0(t1)    # t3 = 0xABADCAF8
sb   t1 1(t3)    # Mem8[0xABADCAF9] = 0x04
sb   t2 3(t3)    # Mem8[0xABADCAFB] = 0xB0
```
**Ans:**

| Address | Final word |
|---|---|
| 0xF0120504 | **0xABADCAF8** |
| 0xABADCAFC | **0x0504DAB0** (high half from `sh … 2(t0)`, low half from `sh … 0(t0)`) |
| 0xABADCAF8 | **0xB0000400** (byte +1 = 0x04, byte +3 = 0xB0, little endian) |
| everything else | 0 |
- t3 = **0xABADCAF8**.
- Trick: write each store into a byte grid (addr +0 … +3), then read words back **right to left** (+3 is the most significant byte).
