# LEC10 HW — Multiprocessors and Locking
- Reading: xv6 book ch. 6 "Locking"; `kernel/spinlock.c`, `kalloc.c`
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** What race does the lock in `kalloc`/`kfree` prevent?

**Ans:**
- Two CPUs pushing to the free list at once: both read the same head, both set `r->next = head`, both write `freelist` → one page is **lost** (or the same page handed out twice on pop).

## Problem 2
**Q:** Why does `acquire` use `amoswap` (`__sync_lock_test_and_set`)?

**Ans:**
- Test and set must be **atomic**; a plain load-then-store lets two CPUs both see 0 and both take the lock.

## Problem 3
**Q:** Why does `acquire` disable interrupts?

**Ans:**
- If an interrupt handler on the same CPU tries to acquire a lock that the interrupted code holds, it spins forever (deadlock). `push_off` disables interrupts while any spinlock is held.

## Problem 4
**Q:** What does `__sync_synchronize()` do in acquire/release?

**Ans:**
- A memory **fence**: the compiler and CPU may not move loads/stores across it, so critical-section accesses stay strictly between acquire and release.

## Problem 5
**Q:** How can locks deadlock, and how does xv6 avoid it?

**Ans:**
- Two threads acquire two locks in opposite order. xv6 uses a global **lock order** (e.g. in the FS: directory before file, `bcache` locks before buffer sleeplocks).
