# LEC16 HW — File System Performance and Fast Crash Recovery
- Reading: Tweedie, "Journaling the Linux ext2fs Filesystem" (ext3)
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** How does ext3 differ from xv6's log in performance?

**Ans:**
- **Asynchronous** syscalls (return before commit), **batching** many syscalls into one compound transaction, **concurrency** (new transaction runs while the old commits). xv6 writes synchronously, one small transaction at a time.

## Problem 2
**Q:** What are the steps to commit an ext3 transaction?

**Ans:**
- Block new syscalls from joining; wait for outstanding ones to finish; open a new transaction; write descriptor + data blocks to the journal; wait; write the **commit block**; after that, write blocks to home locations; then the journal space can be freed.

## Problem 3
**Q:** Why does ext3 need a copy of a block if a newer transaction modifies it while the old one commits?

**Ans:**
- The committing transaction must log exactly its own version; the new transaction's changes must not leak into it → copy-on-write of the cached buffer.

## Problem 4
**Q:** What is ordered-data mode?

**Ans:**
- Only metadata is journaled, but data blocks are written **before** the metadata commit → after a crash a file never points at blocks holding stale data of another file.

## Problem 5
**Q:** What is `fsync` for?

**Ans:**
- Forces the current transaction to commit before returning, for apps (databases, editors) that need durability.
