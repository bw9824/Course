# Lab 4 — RISC-V Calling Convention
Due Tue 10/6/2026, local (Venus). Notes: [Week 5](../Week%205.md) §5–7 · Worksheet: [Disc 5](../HW/Week%206_Disc%205.md).

## Background
| Who saves | Registers | Rule |
|---|---|---|
| Callee | `s0`–`s11`, `sp` | save in prologue, restore in epilogue **if you change them** |
| Caller | `t0`–`t6`, `a0`–`a7`, `ra` | save before a call **if you need the value after it** |
- Any function that **calls** another must save `ra` (otherwise `jr ra` returns to the wrong place).
- Example from the lab: with `sp = 0x7FFFFFF0`, after `addi sp sp -16` a value stored at `12(sp)` lives at 0x7FFFFFEC.
- Leaf function (calls nothing, no `s` regs) needs no prologue at all.

## Exercise 1 — Calling Convention Checker
```bash
java -jar tools/venus.jar -cc lab04/ex1.s      # or Venus Settings -> Calling Convention
```
- The checker only examines **`.globl`** functions (it missed the bug in `helper_fn`), and it is **not complete** — 0 warnings ≠ correct.
- `next_test`, `pow_loop`, `pow_end` are **labels**, not functions → jumping to them isn't a call.

**Q 1.2:** Fix `pow` and `helper_fn` at the `FIXME`s.
**Ans:** Add a prologue/epilogue saving the `s` registers they modify.

**Q 1.3:** Fix `inc_arr` (calls `helper_fn` in a loop).
**Ans:** Prologue/epilogue save **`ra`, `s0`, `s1`**; around each `jal helper_fn` save/restore **`t0`** (needed after the call). Expected: `Tests passed.` and `Found 0 warnings!`
```asm
inc_arr:
    addi sp sp -12
    sw   ra 0(sp)
    sw   s0 4(sp)
    sw   s1 8(sp)
    ...
loop:
    addi sp sp -4
    sw   t0 0(sp)          # caller-saved, still needed
    jal  ra helper_fn
    lw   t0 0(sp)
    addi sp sp 4
    ...
    lw   s1 8(sp)
    lw   s0 4(sp)
    lw   ra 0(sp)
    addi sp sp 12
    jr   ra
```

## Exercise 2 — Fix CC Errors, `s` edition (`ex2.s`, recursive `pow`)
**Q:** Infinite loop. You may only **add** lines.
**Ans:** The recursive function changes an `s` register (and makes calls) without saving it / `ra` → after the inner call returns, the value the caller relied on is gone (or `ra` points back into itself) → never terminates. Add the missing prologue/epilogue saves.

## Exercise 3 — Fix CC Errors, `t` edition (`ex3.s`)
**Q:** Different recursive `pow`, also loops forever. Only add lines.
**Ans:** Here a **`t` register** (caller-saved) is used after the recursive call without being saved → the callee overwrote it. Save it on the stack before the `jal`, restore after.

## Checklist (from Lab 4 + Project 2)
- `sp` must be back to its original value at `jr ra`.
- Save only what you modify / need — over-saving is safe, under-saving is a bug.
- Every `jal` inside a function ⇒ `ra` must be saved.
