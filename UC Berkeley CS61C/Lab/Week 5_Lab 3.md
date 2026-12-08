# Lab 3 — RISC-V, Venus
Due Tue 9/22/2026, on your own laptop. Notes: [Week 4](../Week%204.md), [Week 5](../Week%205.md).
- `bash tools/download_tools.sh`; local file server: `java -jar tools/venus.jar . -dm`, then in venus.cs61c.org terminal: `mount local labs` + paste the key.
- After editing a file locally, **re-open** it in Venus. Re-assembling resets the debugger session.

## Exercise 1 — Venus Basics
**Q:** Make `ex1_hello.s` print `2026`.
**Ans:** `ecall` prints the integer in **a1** when **a0 = 1** → `li a1 2026`.

| `ecall` (Venus) | a0 | Argument |
|---|---|---|
| print int | 1 | a1 |
| print string | 4 | a1 = address |
| print char | 11 | a1 |
| exit | 10 | — |

## Worked Example — `fib.s`
```asm
.data
n: .word 12
.text
main:
    add  t0 x0 x0        # f(0) = 0
    addi t1 x0 1         # f(1) = 1
    la   t3 n            # address of n   (a label is an ADDRESS)
    lw   t3 0(t3)        # value of n     (must load it)
fib:
    beq  t3 x0 finish
    add  t2 t1 t0
    mv   t0 t1
    mv   t1 t2
    addi t3 t3 -1
    j    fib
finish:
    addi a0 x0 1
    addi a1 t0 0
    ecall                # print f(12) = 144
    addi a0 x0 10
    ecall                # exit
```
- `.data` / `.text` sections, `.word` = 4-byte value, `la` + `lw` to read a global. A label can't be an operand of `add`.

## Exercise 2 — Venus Debugger (`ex2_answers.txt`)
- Step / **prev** (undo a step), breakpoints (e.g. at `0x28`), Registers tab (`sp`, `t0`–`t3`), Memory tab, decimal display.
- Answers = machine code (hex) of given instructions, `sp`, register values at breakpoints, the byte `t3` points to, final output (**144**). Get them by running — the lab doesn't publish them.

## Exercise 3 — Memcheck (`ex3_answers.txt`)
- Venus memcheck: **normal** = invalid reads/writes + unfreed memory at exit; **verbose** = also every access + the leaked block addresses.
- Steps: run (crash) → enable memcheck → read address / size / source line of the bad access → fix the **loop bound** (the loop counter `t1` goes one past the end) → find the leak → `mv a0 <array ptr>` + `jal free`.
- ⚠️ Memcheck changes the addresses `malloc` returns. Turn memcheck **off** for Ex 4–5.

## Exercise 4 — Discrete Function, No Branches
**Q:** `f(x)` for x ∈ {−3 … 3}: f(−3)=6, f(−2)=61, f(−1)=17, f(0)=−38, f(1)=19, f(2)=42, f(3)=5. a0 = x, a1 = address of an array holding these 7 outputs in order. Return f(x) in a0. **No branches/jumps**, write only `t` / `a` registers.
**Ans:** It's a table lookup — index = x + 3, byte offset = 4(x + 3):
```asm
f:
    addi t0 a0 3      # index = x + 3
    slli t0 t0 2      # byte offset = index * 4
    add  t0 a1 t0     # &output[x + 3]
    lw   a0 0(t0)     # return f(x)
    jr   ra
```
- Test: `java -jar tools/venus.jar lab03/ex4_discrete_fn_tester.s`.

## Exercise 5 — Factorial (optional)
**Q:** `factorial(n)`: n in a0, result in a0 (0! = 1, 3! = 6, 7! = 5040, 8! = 40320). Only `t`/`a` registers; initialize every register you read (real hardware doesn't zero them).
**Ans:** iterative:
```asm
factorial:
    li   t0 1            # result
loop:
    beq  a0 x0 done      # n == 0 -> stop
    mul  t0 t0 a0
    addi a0 a0 -1
    j    loop
done:
    mv   a0 t0
    jr   ra
```
