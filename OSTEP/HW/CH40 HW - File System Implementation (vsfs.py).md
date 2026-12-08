# CH40 HW – File System Implementation (`vsfs.py`)

> **Context.** Homework for CH40 (File System Implementation). `vsfs.py` simulates **vsfs**, a very simple file system. Its on-disk state is an inode bitmap, inodes (`[type a:addr r:refcount]`, `a:-1` = no data block), a data bitmap, and data blocks (directories hold `(name, inum)` pairs). Operations: `mkdir()`, `creat()`, `open/write/close` (append one block), `link()`, `unlink()`. Flags: `-s` seed, `-i` inodes, `-d` data blocks, `-n` requests, `-r` show ops and you guess the state, `-p` print the final file list, `-c` answers. Defaults: 8 inodes and 8 data blocks.

## Problem 1
**Q:** With seeds 17, 18, 19, 20, work out which operation happened between each pair of states.

**Ans:** Clues for each kind of operation:

| State change | Operation |
|---|---|
| New inode **d** + new data block with `(.,x) (..,p)`; parent gets an entry and refcount + 1 | `mkdir` |
| New inode **f** with `a:-1`, entry in the parent, no data block | `creat` |
| An existing file inode gets `a:N` and a data block is allocated | `open + write + close` |
| A new name for an **existing** inode; that inode's `r` + 1 | `link` |
| A name removed; `r` − 1 (inode and block freed when r reaches 0) | `unlink` |
```
s17: mkdir /u; creat /a; unlink /a; mkdir /z; mkdir /s; creat /z/x;
     link /z/x /u/b; unlink /u/b; creat /u/b
s18: mkdir /f; creat /s; mkdir /h; creat /f/o; creat /c; unlink /c; unlink /s; unlink /f/o
s19: creat /k; creat /g; link /k /b; link /b /t; unlink /k; mkdir /r; mkdir /p; mkdir /r/d; link /g /s
s20: creat /x; creat /k; creat /y; unlink /x; unlink /y; unlink /k; creat /p; link /p /s
```
Example (s17, `mkdir("/u")`):
```
inode bitmap  10000000 → 11000000
inodes       [d a:0 r:2][] → [d a:0 r:3][d a:1 r:2]        root r:2→3 (new "..")
data         [(.,0) (..,0)][] → [(.,0) (..,0) (u,1)][(.,1) (..,0)]
```
- A directory's refcount = 2 + number of subdirectories (`.`, its entry in the parent, and each child's `..`).

## Problem 2
**Q:** Seeds 21–24 with `-r`: you see the operations and guess the states. What do the inode and data allocators prefer?

**Ans:** Both allocators pick the **lowest-numbered free** inode or data block. Freed slots are reused immediately:
```
s21: mkdir /o → inode 1, block 1;  creat /b → inode 2;  creat /o/q → inode 3
     write /b → block 2;  write /o/q → block 3;  creat /o/j → inode 4
     unlink /b → frees inode 2 + block 2   (bitmaps 11011000 / 11010000)
     write /o/j → gets block 2 again;  creat /o/x → gets inode 2 again
```
This is simple but ignores locality, which is the point FFS (CH41) improves on.

## Problem 3
**Q:** Reduce the data blocks to very few (e.g., `-d 2`) and run ~100 requests. What files end up in the file system? Which operations fail?

**Ans:** With `-d 2`, the root directory already uses one block, so only **one** data block is free. Over 200 seeds (the simulator stops at the first failure):
- **Succeed**: `creat`, `link`, `unlink`. They only need an inode and space in the root directory's existing block.
- **Fail**: `mkdir` (87 runs) and file **write** (113 runs). Each needs a data block. One of them can take the last block, then the next one fails ("File system out of data blocks").
- Final state: **empty files** (and links to them) in `/`, plus at most one directory or one file with one block.

With `-d 3`, on average 6.7 operations succeed before running out.

## Problem 4
**Q:** Now with very few inodes. What succeeds? What fails? What is the final state likely to be?

**Ans:**
- `-i 2`: the root uses inode 0. In this simulator even the first `creat`/`mkdir` fails ("File system out of inodes"; 0 successful operations over 200 seeds). Only operations that need no new inode could succeed, but the first operation in a fresh file system is always a creation.
- `-i 3`: one or two files/directories get created (average 2.7 operations). After that, every `creat`/`mkdir` fails (156 + 44 failures), while `write`, `link` and `unlink` still work.
- Final state: a **handful of objects**, possibly with several names (hard links) and some data. Lots of free data blocks that can't be used because there are no inodes to describe new files.
