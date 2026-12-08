# LEC07 HW — Q&A Labs pgtbl
- Reading: Lab 3 pgtbl handout; `kernel/vm.c`
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** Why does `USYSCALL` speed up `getpid()`?

**Ans:**
- The kernel maps a read-only page (`PTE_R | PTE_U`) holding `struct usyscall { pid }` into each process. `ugetpid()` just reads memory → no `ecall`, no trap, no page-table switch.

## Problem 2
**Q:** In `vmprint` output, what do the three levels and the PTE flags tell you about a fresh process?

**Ans:**
- Top level: entry 0 (user text/data/stack) and entry 255 (trampoline/trapframe at the top of VA space).
- Leaf pages: text (R X U), data, guard page (no U), stack (R W U), and at the top trapframe and trampoline (no U).

## Problem 3
**Q:** How does `pgaccess` detect access, and why clear `PTE_A`?

**Ans:**
- Hardware sets the **accessed** bit (`PTE_A`, bit 6) when the page is touched. `pgaccess` walks each page, records the bit into a bitmask, then **clears** it so the next call reports only new accesses.
