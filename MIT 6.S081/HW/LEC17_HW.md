# LEC17 HW — Virtual Memory for Applications
- Reading: Appel & Li, "Virtual Memory Primitives for User Programs"
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** Which VM primitives do user programs need?

**Ans:**
- **TRAP** (handle page faults in user mode), **PROT1/PROTN** (reduce access to one/many pages), **UNPROT**, **DIRTY**, **MAP2** (map the same physical page at two VAs with different protections).

## Problem 2
**Q:** How does a concurrent garbage collector use them (Baker-style)?

**Ans:**
- Protect the unscanned to-space pages; the mutator runs; a fault on such a page → the collector scans that page (forwarding pointers) then unprotects it. MAP2 lets the collector access the page through a second, unprotected mapping.

## Problem 3
**Q:** Other examples?

**Ans:**
- Shared virtual memory across machines, concurrent checkpointing, generational GC write barriers, persistent stores, extending addressability, data compression paging.

## Problem 4
**Q:** Unix today: which calls implement them?

**Ans:**
- `mmap`, `mprotect`, `munmap`, and `sigaction(SIGSEGV)` with the faulting address in `siginfo`. The paper argues fault handling must be fast for these uses.
