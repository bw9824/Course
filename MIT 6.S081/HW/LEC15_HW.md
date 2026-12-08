# LEC15 HW — Crash Recovery
- Reading: xv6 book ch. 8 §8.4–8.6 "Logging"; `kernel/log.c`
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** What problem does logging solve?

**Ans:**
- An FS operation writes several blocks (bitmap, inode, dir). A crash in the middle leaves inconsistent metadata (e.g. block marked used but in no file, or in two files). The log makes the operation **atomic**.

## Problem 2
**Q:** Describe xv6's log protocol.

**Ans:**
![MIT6S081_LEC15_log_commit|600](Picture/MIT6S081_LEC15_log_commit.png)
- `log_write` only pins the block and records its number. At `commit`: write blocks to the **log** area → write the **header** (count) = commit point → **install** to home locations → write header with count 0.

## Problem 3
**Q:** What does recovery do after a crash?

**Ans:**
- Read the header: if count > 0, the transaction committed → copy log blocks to home locations (redo). If 0, nothing (uncommitted ops are lost entirely).

## Problem 4
**Q:** Why `begin_op` / `end_op` and group commit?

**Ans:**
- `begin_op` reserves log space (waits if the log could overflow, or while committing). The last `end_op` of concurrent operations commits them together → fewer disk writes.

## Problem 5
**Q:** Why is write-ahead important?

**Ans:**
- No block may reach its home location before the commit record is on disk; otherwise a crash could leave half an operation applied with no way to complete it.
