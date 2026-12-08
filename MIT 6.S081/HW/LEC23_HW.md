# LEC23 HW — RCU
- Reading: McKenney et al., "RCU Usage In the Linux Kernel: One Decade Later"
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** What problem does RCU solve?

**Ans:**
- Read-mostly shared data: even read-write locks make readers write the lock's cache line → poor scaling. RCU lets readers run **without locks or writes**.

## Problem 2
**Q:** How does a writer update a list element?

**Ans:**
![MIT6S081_LEC23_rcu|600](Picture/MIT6S081_LEC23_rcu.png)
- Copy the element, modify the copy, then **publish** it with a single pointer store (with a memory barrier). Readers see either the old or the new version, never a half-updated one.

## Problem 3
**Q:** When can the old version be freed?

**Ans:**
- After a **grace period**: every CPU has passed through a context switch (readers may not sleep inside `rcu_read_lock`), so no reader can still hold a pointer. `synchronize_rcu()` waits; `call_rcu()` defers the free.

## Problem 4
**Q:** Limitations?

**Ans:**
- Writers still need a lock among themselves; readers may see stale data; best for read-heavy workloads with simple pointer-based structures.
