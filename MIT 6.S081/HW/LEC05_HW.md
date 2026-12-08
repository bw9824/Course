# LEC05 HW — Calling Conventions and Stack Frames RISC-V
- Reading: RISC-V calling convention; xv6 book ch. 4 intro
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** Which registers are caller-saved vs callee-saved in RISC-V?

**Ans:**
- **Caller-saved**: `ra`, `t0–t6`, `a0–a7` — a called function may clobber them, so the caller saves them if needed.
- **Callee-saved**: `sp`, `s0–s11` — a function must restore them before returning.

## Problem 2
**Q:** How are arguments and return values passed?

**Ans:**
- Arguments in `a0–a7` (more go on the stack); return value in `a0` (and `a1` for 128-bit).

## Problem 3
**Q:** What does a stack frame look like?

**Ans:**
- The stack grows **down**. Each frame: return address at `fp − 8`, previous frame pointer at `fp − 16`, then saved registers and locals.
- `s0` = `fp` = frame pointer → walking the `fp` chain gives a backtrace (Lab 4).

## Problem 4
**Q:** Why can't a leaf function that doesn't call others skip saving `ra`?

**Ans:**
- It **can** skip it: `ra` only changes when it calls another function. Compilers omit the save in leaf functions — another reason frames vary in size.
