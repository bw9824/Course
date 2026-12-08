# LEC12 HW — Q&A Labs
- Reading: Lab 5 cow handout
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** Which places in the kernel must handle COW pages?

**Ans:**
- `usertrap` for store page faults (scause 15) from user code.
- `copyout`: the kernel writes to user memory via the page table without faulting → must check the COW bit itself and copy first.

## Problem 2
**Q:** Why are reference counts needed, and how are they indexed?

**Ans:**
- A physical page may be shared by several page tables; free only when the count drops to 0. Index by `(pa − KERNBASE) / PGSIZE` in a fixed array, protected by a lock.

## Problem 3
**Q:** Optimization: what if the refcount is 1 on a COW fault?

**Ans:**
- No one else shares it → just set `PTE_W`, clear `PTE_COW`, no copy needed.
