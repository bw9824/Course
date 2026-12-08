# LEC04 HW — Page Tables
- Reading: xv6 book ch. 3 "Page tables"; `kernel/memlayout.h`, `vm.c`, `kalloc.c`, `riscv.h`, `exec.c`
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** How does Sv39 translate a 39-bit virtual address?

**Ans:**
![MIT6S081_LEC04_sv39_walk|600](Picture/MIT6S081_LEC04_sv39_walk.png)
- VA = 3 × 9-bit indices (L2, L1, L0) + 12-bit offset. `satp` holds the root page-table PA.
- Each level: 512 PTEs × 8 bytes = one 4 KB page. The PTE holds a 44-bit PPN + flags (V, R, W, X, U, ...).
- Final PA = PPN of the leaf PTE << 12 | offset.

## Problem 2
**Q:** Why three levels instead of one big table?

**Ans:**
- One flat table for 2^27 pages would need 2^27 × 8 B = 1 GB per process, mostly empty. A tree only allocates the directories actually used → sparse address spaces are cheap.
- Cost: up to 3 memory reads per translation → the **TLB** caches translations.

## Problem 3
**Q:** Why is most of the kernel's address space direct-mapped (VA = PA)?

**Ans:**
- Kernel code can use physical addresses as pointers (e.g. `kalloc` returns a PA usable directly), which keeps page-table code and memory allocation simple.
- Exceptions: **trampoline** (mapped at the top in both kernel and user tables) and **kernel stacks** (high addresses, with unmapped **guard pages** below to catch overflow).

## Problem 4
**Q:** What does `walk()` do, and what is `alloc` for?

**Ans:**
- Returns the address of the leaf PTE for a VA, descending the three levels.
- If an intermediate page-table page is missing: with `alloc = 1` it `kalloc`s and zeroes one; with `alloc = 0` it returns 0.

## Problem 5
**Q:** Q from the reading: how does `exec` set up a new user address space safely?

**Ans:**
- Builds a **new** page table, loads ELF segments (`uvmalloc` + `loadseg`), allocates a stack page plus a guard page below it, copies argv strings onto the stack.
- Only after everything succeeded does it switch `p->pagetable` and free the old one — so a failing `exec` can still return −1 to the old program.
