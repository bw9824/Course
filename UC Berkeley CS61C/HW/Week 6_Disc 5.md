Discussion 5 — Calling Convention · notes: [Week 5](../Week%205.md) · Lab: [Lab 4](../Lab/Week%207_Lab%204.md)

## 1. Calling Convention
**Q 1.1:** `main` sets `s0 = 5`, calls `foo`, then computes `a0 × s0`. `foo` sets `s0 = 4` and returns; both have prologue/epilogue slots.
- a) If `foo` follows the calling convention, does `main` always work?
- b) Value of `s0` at breakpoints 1 (before the call), 2 (inside `foo` after `s0 = 4`), 3 (back in `main`)?
- c) Same, if `foo` had **no** prologue / epilogue?

**Ans:**
- a) **Yes.** `foo` must save/restore any `s` register it changes; `main` saves `ra` because it makes a call.
- b) **5, 4, 5** — `foo`'s epilogue restores `s0`.
- c) **5, 4, 4** — `main` then multiplies by 4 instead of 5 → wrong answer.

**Q 1.2:** `myfunc(a0, a1)`: `t0 = 1`; `t1 = a0 + (t0 << 2)`; `s0 = a1`; calls `generate_random` (no args, result in `a0`); `t1 += a0`; returns `t1 + s0`.
- a) What must the prologue save?
- b) What must be saved right before calling `generate_random`?
- c) What does the epilogue restore?

**Ans:**
- a) **`s0`** (we change it) and **`ra`** (the `jal` overwrites it).
- b) **`t1`** — needed after the call, and the callee may clobber any `t`/`a` register. `t0` is not used afterwards → no need.
- c) **`s0`** and **`ra`** (mirror the prologue).

## 2. Recursive Calling Convention: `sum_squares`
**Q:** `sum_squares(n, m)` returns m + n² + (n−1)² + … + 1² (just m if n ≤ 0). A helper `square(n)` returns n². Hint: recurse with m' = m + n².

**2.1 Base case**
```asm
sum_squares:
    bge  x0 a0 zero_case     # n <= 0
    ...
zero_case:
    mv   a0 a1               # return m
    jr   ra
```

**2.2 Recursive step (before fixing the convention)**
1. `mv t0 a0` (keep n)
2. `jal ra square` → a0 = n²
3. `add a1 a1 a0` → m' = m + n²
4. `addi a0 t0 -1` → n − 1
5. `jal ra sum_squares`, then return.

**2.3** After `jal square`: `a0` = n² ✔, but **`a1` and `t0` are garbage** (caller-saved) → both are needed afterwards → calling convention violation.

**2.4** After the recursive call: `a0` = the full answer. `a1` may happen to hold the same value, but nothing guarantees it.

**2.5 Fixed code**
```asm
sum_squares:
    bge  x0 a0 zero_case
    mv   t0 a0
    addi sp sp -12          # save what we still need after square
    sw   a1 0(sp)
    sw   t0 4(sp)
    sw   ra 8(sp)
    jal  ra square          # a0 = n^2
    lw   a1 0(sp)
    lw   t0 4(sp)
    lw   ra 8(sp)
    addi sp sp 12
    add  a1 a0 a1           # m' = m + n^2
    addi a0 t0 -1           # n - 1
    addi sp sp -4           # only ra is still needed after the recursive call
    sw   ra 0(sp)
    jal  ra sum_squares
    lw   ra 0(sp)
    addi sp sp 4
    jr   ra
zero_case:
    mv   a0 a1
    jr   ra
```
- ⚠️ The worksheet's solution has a typo `lw 0(sp)` → should be `lw ra 0(sp)`.

**2.6:** Does the callee need a prologue/epilogue?
**Ans:** No `s` registers are used → none needed for them. Because it calls other functions it must keep `ra` (done above around each call; could also be done once in a prologue/epilogue).
