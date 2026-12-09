# Machine-Level Programming I: Basics; II: Control

> Context: Weeks 2–3 read C the way the CPU sees it: x86-64 assembly. Week 2 covers data movement, arithmetic (Machine Prog I) and control flow — condition codes, jumps, loops, `switch` (Machine Prog II). These are exactly the skills **Bomb Lab (L2, out Sep 3)** tests: you get only a binary and must reverse-engineer each phase from its assembly. Recitation: Bomb Lab parts 1–2.

## 1. Definitions
| Term | Meaning |
|---|---|
| **ISA** (architecture) | the part of the processor a programmer/compiler must know: instructions, registers, memory model |
| **Microarchitecture** | how the ISA is implemented (cache size, pipeline depth) — invisible to code |
| **Machine code** | the byte-level program the CPU runs |
| **Assembly** | text form of machine code |
- x86 is a **CISC** ISA (many instructions, variable length 1–15 bytes) that has grown since the 8086 (1978). x86-64 (AMD, 2003) added 64-bit registers and 8 more of them. ARM is the major **RISC** competitor (fixed-length, load/store).

![CSAPP_W2_programmer_view|750](HW/Picture/CSAPP_W2_programmer_view.png)

## 2. Turning C into Object Code
```c
// sum.c
long plus(long x, long y);
void sumstore(long x, long y, long *dest) {
    long t = plus(x, y);
    *dest = t;
}
```
```
$ gcc -Og -S sum.c        # → sum.s
sumstore:
    pushq   %rbx             # save callee-saved reg
    movq    %rdx, %rbx       # dest → %rbx (survives the call)
    call    plus
    movq    %rax, (%rbx)     # *dest = t
    popq    %rbx
    ret
```
- `objdump -d sum.o` disassembles object code; `gdb` → `disas sumstore` does the same on a running program.
- The assembler/linker know nothing about types: every value is just a 1/2/4/8-byte integer or address (floats live in `%xmm` registers).

## 3. Registers
![CSAPP_W2_registers|800](HW/Picture/CSAPP_W2_registers.png)
- Suffix by size: **b** (1 byte), **w** (2), **l** (4, "long word"), **q** (8, "quad word"). `movb / movw / movl / movq`.
- ⚠️ Writing a **32-bit** register (`movl $-1, %eax`) zeroes bits 63..32 of `%rax`. Writing 8- or 16-bit names leaves the upper bits alone.

## 4. Operands and `mov`
| Operand form | Example | Value |
|---|---|---|
| Immediate | `$0x400`, `$-533` | the constant |
| Register | `%rax` | R[rax] |
| Memory | `(%rax)`, `8(%rbp)` | M[address] |

`movq Source, Dest` (AT&T syntax: **source first**):

| Src \ Dest | Register | Memory |
|---|---|---|
| Imm | `movq $0x4, %rax` → `rax = 4` | `movq $-147, (%rax)` → `*p = -147` |
| Reg | `movq %rax, %rdx` → `rdx = rax` | `movq %rax, (%rdx)` → `*p = rax` |
| Mem | `movq (%rax), %rdx` → `rdx = *p` | ⚠️ **not allowed** (no memory-to-memory in one instruction) |

- Extending moves: `movzbl` (zero-extend byte → long), `movsbq` (sign-extend byte → quad), `cltq` (sign-extend `%eax` → `%rax`).

### 4.1 Addressing modes
![CSAPP_W2_addressing|750](HW/Picture/CSAPP_W2_addressing.png)

With `%rdx = 0xf000`, `%rcx = 0x0100`:

| Expression | Address computation | Address |
|---|---|---|
| `0x8(%rdx)` | 0xf000 + 0x8 | 0xf008 |
| `(%rdx,%rcx)` | 0xf000 + 0x100 | 0xf100 |
| `(%rdx,%rcx,4)` | 0xf000 + 4·0x100 | 0xf400 |
| `0x80(,%rdx,2)` | 2·0xf000 + 0x80 | 0x1e080 |

### 4.2 Example: `swap`
```c
void swap(long *xp, long *yp) { long t0 = *xp; long t1 = *yp; *xp = t1; *yp = t0; }
```
```
swap:
    movq (%rdi), %rax    # t0 = *xp
    movq (%rsi), %rdx    # t1 = *yp
    movq %rdx, (%rdi)    # *xp = t1
    movq %rax, (%rsi)    # *yp = t0
    ret
```

## 5. Arithmetic and Logical Operations
| Instruction | Effect | Note |
|---|---|---|
| `leaq S, D` | D ← **&S** (address, no memory access) | used for `p = &x[i]` **and** for `x + k*y` arithmetic |
| `addq / subq / imulq S, D` | D ← D op S | `subq S,D` is **D − S** |
| `salq / sarq / shrq k, D` | shift left / arith right / logical right | k is `$imm` or `%cl` |
| `xorq / andq / orq S, D` | bitwise | `xorl %eax,%eax` = fast `eax = 0` |
| `incq / decq / negq / notq D` | ±1, −D, ~D | |
```c
long m12(long x) { return x * 12; }
```
```
leaq (%rdi,%rdi,2), %rax   # t = x + 2x = 3x
salq $2, %rax              # return t << 2  (= 12x)
```
```c
long arith(long x, long y, long z) {
    long t1 = x + y, t2 = z + t1, t3 = x + 4;
    long t4 = y * 48, t5 = t3 + t4, rval = t2 * t5;
    return rval;
}
```
```
arith:
    leaq  (%rdi,%rsi), %rax     # t1 = x + y
    addq  %rdx, %rax            # t2 = z + t1
    leaq  (%rsi,%rsi,2), %rdx   # 3*y
    salq  $4, %rdx              # t4 = 48*y
    leaq  4(%rdi,%rdx), %rcx    # t5 = x + 4 + t4
    imulq %rcx, %rax            # rval = t2 * t5
    ret
```
> 💡 The compiler reuses registers and reorders math freely; C variables do not map 1-to-1 to registers.

## 6. Condition Codes
Single-bit flags set **implicitly** by arithmetic (not by `lea`), or **explicitly** by `cmp` / `test`:

| Flag | Set when | Used for |
|---|---|---|
| **CF** carry | unsigned overflow (carry/borrow out of MSB) | unsigned compare |
| **ZF** zero | result = 0 | `==` |
| **SF** sign | result < 0 (MSB = 1) | signed compare |
| **OF** overflow | two's-complement overflow | signed compare |

- `cmpq b, a` computes **a − b** (note the order!) and only sets flags.
- `testq b, a` computes **a & b**; `testq %rax, %rax` checks zero / sign of `%rax`.

### 6.1 Reading flags: `setX` and `jX`
| Suffix | Condition | Meaning (after `cmp b,a`) |
|---|---|---|
| `e` / `ne` | ZF / ~ZF | a == b / a != b |
| `s` / `ns` | SF / ~SF | negative / non-negative |
| `g` | ~(SF^OF) & ~ZF | a > b **signed** |
| `ge` | ~(SF^OF) | a ≥ b signed |
| `l` | SF^OF | a < b signed |
| `le` | (SF^OF) \| ZF | a ≤ b signed |
| `a` | ~CF & ~ZF | a > b **unsigned** ("above") |
| `b` | CF | a < b unsigned ("below") |
```c
int gt(long x, long y) { return x > y; }
```
```
cmpq   %rsi, %rdi    # compare x : y   (x - y)
setg   %al           # al = (x > y)
movzbl %al, %eax     # zero rest of %rax
ret
```

## 7. Conditional Branches and Conditional Moves
```c
long absdiff(long x, long y) { return x > y ? x - y : y - x; }
```
**Branch version** (`-Og`):
```
absdiff:
    cmpq %rsi, %rdi      # x : y
    jle  .L4
    movq %rdi, %rax
    subq %rsi, %rax      # x - y
    ret
.L4:
    movq %rsi, %rax
    subq %rdi, %rax      # y - x
    ret
```
**Conditional-move version** (`-O1`): compute **both** results, then pick one without a jump.
```
    movq   %rdi, %rax
    subq   %rsi, %rax    # result = x - y
    movq   %rsi, %rdx
    subq   %rdi, %rdx    # eval = y - x
    cmpq   %rsi, %rdi
    cmovle %rdx, %rax    # if x <= y, result = eval
    ret
```
- Why: a mispredicted branch flushes the pipeline (~15–20 cycles); `cmov` never mispredicts.
- ⚠️ The compiler will **not** use `cmov` when: both branches are expensive (`hard1(x)` vs `hard2(x)`), one branch may fault (`p ? *p : 0` — null dereference), or one has side effects (`x > 0 ? x *= 7 : x += 3`).

## 8. Loops
| C | Goto form |
|---|---|
| `do Body while (Test);` | `loop: Body; if (Test) goto loop;` |
| `while (Test) Body` | jump-to-middle or guarded-do (below) |
| `for (Init; Test; Update) Body` | `Init; while (Test) { Body; Update; }` |

![CSAPP_W2_loops|800](HW/Picture/CSAPP_W2_loops.png)
```c
long pcount_do(unsigned long x) {      // popcount
    long result = 0;
    do { result += x & 0x1; x >>= 1; } while (x);
    return result;
}
```
```
    movl  $0, %eax       # result = 0
.L2:
    movq  %rdi, %rdx
    andl  $1, %edx       # t = x & 1
    addq  %rdx, %rax     # result += t
    shrq  %rdi           # x >>= 1  (logical: unsigned)
    jne   .L2            # if (x) goto loop  (ZF from shrq)
    rep; ret
```

## 9. `switch` Statements
```c
long my_switch(long x, long y, long z) {
    long w = 1;
    switch (x) {
    case 1:  w = y * z; break;
    case 2:  w = y / z;          /* fall through */
    case 3:  w += z;   break;
    case 5:
    case 6:  w -= z;   break;
    default: w = 2;
    }
    return w;
}
```
![CSAPP_W2_jump_table|850](HW/Picture/CSAPP_W2_jump_table.png)
```
my_switch:
    movq  %rdx, %rcx
    cmpq  $6, %rdi        # x : 6
    ja    .L8             # unsigned: x > 6 OR x < 0 → default
    jmp   *.L4(,%rdi,8)   # goto *JTab[x]
```
- **One unsigned compare** catches both x > 6 and negative x (negative looks huge as unsigned).
- Missing cases (0, 4) point to default; shared cases (5, 6) share one label; fall-through = no `jmp` at the end of the block.
- Sparse cases (e.g. 0, 1000, 99999) → the compiler emits a decision tree (binary search of `cmp/jX`) instead of a table.

> 💡 Bomb Lab tip: `jmp *0x402470(,%rax,8)` → dump the table with `x/8xg 0x402470` in GDB to see every case target.
