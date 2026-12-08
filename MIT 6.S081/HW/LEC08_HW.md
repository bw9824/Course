# LEC08 HW — Page Faults
- Reading: xv6 book ch. 4.6 "Page-fault exceptions"; `kernel/trap.c`, `vm.c`
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** What information does the kernel get on a page fault?

**Ans:**
- `stval` = faulting virtual address; `scause` = type (12 instruction, 13 load, 15 store page fault); `sepc` = faulting instruction (to re-execute after fixing).

## Problem 2
**Q:** Explain lazy allocation for `sbrk`.

**Ans:**
- `sbrk(n)` only increases `p->sz`; no memory allocated. On a later page fault at a VA below `sz` (and above the stack): `kalloc`, zero, map, return → instruction re-runs.
- Saves memory and time for programs that allocate a lot but use little.

## Problem 3
**Q:** How does copy-on-write fork work?

**Ans:**
![MIT6S081_LEC08_cow|600](Picture/MIT6S081_LEC08_cow.png)
- `fork` shares the parent's physical pages with the child, mapping them **read-only** in both (with a COW mark). A store faults → allocate a copy, map it writable for the faulting process, decrement the original's refcount.
- Needs **reference counts** per physical page so a page is freed only when the last mapping goes.

## Problem 4
**Q:** Other uses of page faults?

**Ans:**
- Zero-fill on demand (bss), demand paging of executables, paging to disk (evict + fault back), memory-mapped files (Lab 10), stack growth, guard pages.
