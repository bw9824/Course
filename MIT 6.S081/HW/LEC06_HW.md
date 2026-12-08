# LEC06 HW — Isolation and System Call Entry Exit
- Reading: xv6 book ch. 4 "Traps and system calls" §4.1–4.5; `kernel/riscv.h`, `trampoline.S`, `trap.c`
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** Which registers does the hardware change on a trap, and what does it not do?

**Ans:**
![MIT6S081_LEC06_trap_path|600](Picture/MIT6S081_LEC06_trap_path.png)
- Hardware: if it's a device interrupt and `SIE` is clear, do nothing; otherwise clear `SIE`, `sepc ← pc`, record previous mode in `SPP`, set `scause`, switch to **supervisor** mode, `pc ← stvec`.
- It does **not** switch page tables, switch to a kernel stack, or save any registers other than pc — software (trampoline) must do it.

## Problem 2
**Q:** Why must the trampoline page be mapped at the same VA in user and kernel page tables?

**Ans:**
- `uservec` switches `satp` from the user to the kernel page table in the middle of its instruction stream; the next instruction fetch uses the new table. Same VA mapping → execution continues seamlessly.

## Problem 3
**Q:** What is the trapframe and how does `uservec` find it?

**Ans:**
- A per-process page (mapped at `TRAPFRAME` in the user table) holding saved user registers + kernel `satp`, kernel stack pointer, `usertrap` address, hartid.
- `sscratch` holds its address (`TRAPFRAME`) while in user mode → `csrrw a0, sscratch, a0` gives one free register to start saving.

## Problem 4
**Q:** How does a system call's return value reach user space?

**Ans:**
- `syscall()` stores the result in `p->trapframe->a0`; `userret` restores all registers from the trapframe, so the user sees it in `a0` after `ecall`.

## Problem 5
**Q:** Why does `usertrap` add 4 to `sepc` for system calls?

**Ans:**
- `sepc` points at the `ecall` instruction itself; returning there would re-execute it. +4 skips to the next instruction.
