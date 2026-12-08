# LEC14 HW — File Systems
- Reading: xv6 book ch. 8 "File system" (up to log); `kernel/bio.c`, `fs.c`, `sysfile.c`, `file.c`
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** List the layers of the xv6 FS.

**Ans:**
- disk → **buffer cache** → **logging** → **inode** (alloc, read/write) → **directory** → **pathname** → **file descriptor**.

## Problem 2
**Q:** What is the on-disk layout?

**Ans:**
![MIT6S081_LEC14_disk_layout|600](Picture/MIT6S081_LEC14_disk_layout.png)
- block 0 boot, 1 **superblock**, then **log**, **inodes**, **bitmap** of free blocks, **data** blocks.

## Problem 3
**Q:** What does the buffer cache guarantee?

**Ans:**
- At most one cached copy of each block, and only one kernel thread uses a buffer at a time (`bread` returns it locked with a sleeplock). LRU recycling.

## Problem 4
**Q:** How does `namei("/a/b")` work?

**Ans:**
- Start at root inode, for each component: `ilock` dir, `dirlookup` name → inode number, `iunlockput` dir, move on. Locks only one directory at a time.

## Problem 5
**Q:** Why separate `iget` (reference) from `ilock` (lock + read)?

**Ans:**
- Long-term references (open files, cwd) must not hold a lock; `ilock` loads the inode contents from disk only when actually needed.
