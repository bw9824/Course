# RISC-V Decision Making, Procedures, Instruction Formats I
Lec 11 (Decision Making) · Lec 12 (Procedures) · Lec 13 (Instruction Formats I) · Lab 4 (Calling Convention) · Project 2 (CS61Classify)
Practice: [Disc 4](HW/Week%205_Disc%204.md) · [Disc 5](HW/Week%206_Disc%205.md) · [Disc 6](HW/Week%207_Disc%206.md) · [Lab 3](Lab/Week%205_Lab%203.md) · [Lab 4](Lab/Week%207_Lab%204.md) · [Proj 2](HW/Week%207_Proj%202%20CS61Classify.md)

## 1. The Program Counter
- **PC** = byte address of the current instruction. Not one of x0–x31.
- Every instruction is 32 bits → by default **PC = PC + 4**.
- Branches and jumps load a **new** value into the PC.

## 2. Conditional Branches
```asm
beq  rs1 rs2 Label   # if (rs1 == rs2) goto Label
bne  rs1 rs2 Label   # !=
blt  rs1 rs2 Label   # <   signed
bge  rs1 rs2 Label   # >=  signed
bltu rs1 rs2 Label   # <   unsigned
bgeu rs1 rs2 Label   # >=  unsigned
```
- Pseudo: `bgt`/`ble` (swap operands), `beqz`/`bnez rs Label` (compare with x0), `j Label` = `jal x0 Label`.
- `slt rd rs1 rs2` → rd = (rs1 < rs2) ? 1 : 0 (signed); `sltu`, `slti`, `sltiu`.
- Signed vs unsigned matters: `0xFFFFFFFF` is −1 for `blt` but 4,294,967,295 for `bltu`.

### if / else
```c
if (a == b) c = 1; else c = 2;      // a s0, b s1, c s2
```
```asm
    bne  s0 s1 Else     # branch on the OPPOSITE condition
    li   s2 1
    j    Exit
Else:
    li   s2 2
Exit:
```

### Loops
```c
int sum = 0;
for (int i = 0; i < n; i++) sum += A[i];   // A a0, n a1
```
```asm
    li   t0 0            # sum
    li   t1 0            # i
Loop:
    bge  t1 a1 Done      # exit when i >= n
    slli t2 t1 2         # byte offset = i * 4
    add  t2 a0 t2        # &A[i]
    lw   t3 0(t2)
    add  t0 t0 t3
    addi t1 t1 1
    j    Loop
Done:
    mv   a0 t0
```
- Pattern for every loop: **init → test (branch out) → body → update → jump back**.

## 3. Jumps
| Instruction | Does |
|---|---|
| `jal rd Label` | rd = PC + 4; PC = Label (PC-relative) |
| `jalr rd imm(rs1)` | rd = PC + 4; PC = rs1 + imm |
| `j Label` | `jal x0 Label` (no link) |
| `jr rs` | `jalr x0 0(rs)` |
| `ret` | `jr ra` |
| `jal Label` | `jal ra Label` (call) |

## 4. Six Steps of a Procedure Call
| # | Who | Step |
|---|---|---|
| 1 | Caller | Put arguments in `a0`–`a7` |
| 2 | Caller | Transfer control: `jal ra fn` |
| 3 | Callee | **Prologue**: make a stack frame, save registers |
| 4 | Callee | Do the work |
| 5 | Callee | **Epilogue**: result in `a0` (`a1`), restore registers, pop the frame |
| 6 | Callee | Return: `jr ra` |

## 5. Calling Convention
| Saved by | Registers | Meaning |
|---|---|---|
| **Caller** (volatile / temporary) | `ra`, `t0`–`t6`, `a0`–`a7` | callee may overwrite → caller saves them if it needs them after the call |
| **Callee** (saved) | `sp`, `s0`–`s11` | caller expects them unchanged → callee saves/restores any it uses |
| Neither (off-limits) | `zero`, `gp`, `tp` | don't touch |
- Mental model: **s = "safe" across calls**, t = temporary, a = argument (clobbered).
- A function is usually **both**: callee to its caller, caller to the functions it calls.
- Analogy from lecture: caller = parents, callee = house-sitter, registers = the table (sitter may use it), memory = the closet.

## 6. The Stack
![CS61C_W5_stack_frame|750](HW/Picture/CS61C_W5_stack_frame.png)
- Grows **down**; `sp` points to the last used word.
- Prologue: `sp -= frame size`; save `ra` (if this function calls another), the `s` registers it uses, and space for local arrays.
- Epilogue: restore in reverse, `sp += frame size`, `jr ra`. Move `sp` **once** each way.
```asm
func:
    addi sp sp -12     # prologue
    sw   ra 8(sp)
    sw   s0 4(sp)
    sw   s1 0(sp)
    # ... body: may call other functions, uses s0/s1 ...
    lw   s1 0(sp)      # epilogue
    lw   s0 4(sp)
    lw   ra 8(sp)
    addi sp sp 12
    jr   ra
```
- **Leaf function** (calls nothing) doesn't need to save `ra`.
- Real RISC-V ABI also keeps `sp` 16-byte aligned; CS61C examples just use multiples of 4.

## 7. Example: Recursive Factorial
```c
int fact(int n) { return n <= 1 ? 1 : n * fact(n - 1); }
```
```asm
fact:
    addi sp sp -8
    sw   ra 4(sp)
    sw   a0 0(sp)        # n is in a0 (caller-saved) and is needed after the call
    li   t0 1
    bgt  a0 t0 Recurse
    li   a0 1            # base case
    addi sp sp 8
    jr   ra
Recurse:
    addi a0 a0 -1
    jal  ra fact         # a0 = fact(n - 1)
    lw   t1 0(sp)        # restore n
    lw   ra 4(sp)
    addi sp sp 8
    mul  a0 t1 a0        # mul needs the M extension (Venus supports it)
    jr   ra
```

### Common Calling-Convention Bugs (Project 2)
| Bug | Symptom |
|---|---|
| Forgot to save `ra` before a nested `jal` | infinite loop / returns to the wrong place |
| Used a `t` / `a` register after a call | value changes "randomly" |
| Changed an `s` register without saving | **caller** breaks (bug shows up far away) |
| `sp` not restored | crash much later |
- Venus has a **calling convention checker** (`-cc`) — use it.

## 8. Machine Language: Stored-Program Concept
- Instructions are just **32-bit numbers in memory**, same as data → programs can be loaded, copied, even written by other programs.
- Binaries are tied to an ISA: a RISC-V binary won't run on an x86 laptop.
- RV32I has **6 formats**: R, I, S (this week), B, U, J ([Week 6](Week%206.md)).

## 9. R, I, S Formats
![CS61C_W5_formats_RIS|900](HW/Picture/CS61C_W5_formats_RIS.png)

| Format | Used by | Opcode |
|---|---|---|
| **R** | register-register: `add sub sll slt sltu xor srl sra or and` | `0110011` |
| **I** | arithmetic with immediate (`addi slti xori ori andi slli srli srai`) | `0010011` |
| **I** | loads (`lb lh lw lbu lhu`) | `0000011` |
| **I** | `jalr` | `1100111` |
| **S** | stores (`sb sh sw`) | `0100011` |
- **funct3 / funct7** pick the operation inside one opcode. `add`/`sub` and `srl`/`sra` differ only in **bit 30** (funct7 = `0100000`).
- Shift-immediates use only 5 bits of the immediate (shamt); bit 30 again picks `srli` vs `srai`.
- **S-type splits the immediate** (imm[11:5] | imm[4:0]) so that `rs1` and `rs2` stay in the same bit positions as R-type → register file can be read before decoding finishes.

### Encode `add x1 x2 x3` (R)
| funct7 | rs2 | rs1 | funct3 | rd | opcode |
|---|---|---|---|---|---|
| 0000000 | 00011 | 00010 | 000 | 00001 | 0110011 |
→ `0000 0000 0011 0001 0000 0000 1011 0011` = **`0x003100B3`**

### Encode `addi x5 x6 -1` (I)
| imm[11:0] | rs1 | funct3 | rd | opcode |
|---|---|---|---|---|
| 111111111111 | 00110 | 000 | 00101 | 0010011 |
→ **`0xFFF30293`**

### Encode `sw x5 12(x10)` (S)
| imm[11:5] | rs2 | rs1 | funct3 | imm[4:0] | opcode |
|---|---|---|---|---|---|
| 0000000 | 00101 | 01010 | 010 | 01100 | 0100011 |
→ `0000 0000 0101 0101 0010 0110 0010 0011` = **`0x00552623`**
