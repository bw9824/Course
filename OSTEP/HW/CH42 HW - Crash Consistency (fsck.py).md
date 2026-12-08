# CH42 HW – Crash Consistency: FSCK and Journaling (`fsck.py`)

> **Context.** Homework for CH42 (FSCK and Journaling). `fsck.py` builds a random vsfs-style file system (same notation as CH40: `[type a:addr r:refcount]`, directories hold `(name, inum)`). With `-S N` it **corrupts** one thing, and you act as fsck: find the inconsistency and decide how to repair it. Flags: `-s` seed, `-D` don't corrupt, `-p` print files/directories, `-S` corruption seed, `-c` answers.

Every corruption question uses the same base file system (seed 0):
```
inode bitmap 1000100010000101
inodes  [0: d a:0 r:4] [4: d a:12 r:2] [8: d a:6 r:2] [13: f a:-1 r:2] [15: f a:-1 r:1]
data    blk0: (.,0) (..,0) (g,8) (w,4) (m,13) (z,13)     ← root
        blk6: (.,8) (..,0) (s,15)                         ← /g
        blk12:(.,4) (..,0)                                ← /w
files: /m and /z (same inode 13, hard link), /g/s     dirs: /, /g, /w
```

## Problem 1
**Q:** `fsck.py -D` with seeds 1, 2, 3: which files and directories exist? Check with `-p`.

**Ans:** Rebuild the tree from the root directory's `(name, inum)` entries, recursively:

| Seed | Files | Directories |
|---|---|---|
| 1 | /a/r, /a/w, /g, /m/m, /m/e | /, /m, /a |
| 2 | /c/o/q, /c/o/u/q, /c/o/u/e | /, /c, /c/o, /c/o/u |
| 3 | /f, /x | /, /r, /r/s |
- Seed 1: `/a/w`, `/g` and `/m/e` all point to inode 11 (`r:3`), so they are one file with **3 hard links**.

## Problem 2
**Q:** `-S 1`: what is corrupted? How would a repair tool fix it?

**Ans:** **Inode bitmap bit 13 cleared** (`…0101` → `…0001`), but inode 13 is in use (`f r:2`, referenced by /m and /z).
**Fix**: trust the inodes and directories. An inode reachable from the tree is allocated → set bit 13 again. Otherwise inode 13 could be handed out again and two files would share it.

## Problem 3
**Q:** `-S 3` and `-S 19`: what are they? How do they differ?

**Ans:**
| Seed | Corruption | Real count | Fix |
|---|---|---|---|
| 3 | inode 15 (/g/s) refcount **1 → 2** | 1 link | Set r = 1 |
| 19 | inode 8 (/g) refcount **2 → 1** | 2 (`g` entry + its `.`) | Set r = 2 |
- In both cases fsck recomputes refcounts by **counting directory entries** and fixes them.
- **The difference**: a count that's too **high** only leaks the inode (it would never be freed). A count that's too **low** is dangerous: one unlink would free an inode that's still referenced → dangling directory entry / use-after-free.

## Problem 4
**Q:** `-S 5`, then `-S 38`, then `-S 642`. Which are easy to detect and fix?

**Ans:**
| Seed | Corruption | Detectable? | Repair |
|---|---|---|---|
| 5 | In /g's data, entry `(s,15)` renamed to **`(y,15)`** | **No.** The file system is still consistent; only the name changed | Can't know the original name. Leave it |
| 38 | In /w's data, `(..,0)` renamed to **`(b,0)`** | **Yes.** Every directory must have `..` as its 2nd entry | Restore the name `..` |
| 642 | In root, `(g,8)` renamed to **`(w,8)`** → two entries named `w` | **Yes**: duplicate names in one directory | Rename one entry (e.g., to a `lost+found`-style name). The original name `g` is lost |
fsck checks **structure**, not meaning. A changed file name is undetectable unless it breaks a rule.

## Problem 5
**Q:** `-S 6` and `-S 13`: what happened? How do they differ, and what should fsck do?

**Ans:** Both create an **orphan**: an inode marked in use that no directory points to.
| Seed | Orphan | Fix |
|---|---|---|
| 6 | inode 12 = **directory** (`d a:-1 r:1`) with no data block | Invalid directory (no `.` / `..` block) → **free it** |
| 13 | inode 10 = **regular file** (`f a:-1 r:1`) | Put it in **`lost+found`** (it could be a real file), or free it if empty |
A directory without its data block can't be valid. A file inode might hold user data, so fsck keeps it.

## Problem 6
**Q:** `-S 9`: what is it? Which information should a repair tool trust?

**Ans:** **Inode 13 changed from file to directory** (`f a:-1 r:2` → `d a:-1 r:2`). Trust the **redundant evidence**:
- A directory must have a data block with `.` and `..`; inode 13 has none (`a:-1`).
- The two entries pointing to it (`m`, `z`) are hard links, and directories can't have hard links.

So the inode's type field is the one that's wrong → change it back to a **file**.

## Problem 7
**Q:** `-S 15`: what can a repair tool do? If it can't repair it, how much data is lost?

**Ans:** **The root inode 0 changed from directory to file** (`d a:0 r:4` → `f a:0 r:4`). This is the worst case: the whole tree starts at inode 0.
- **Repair**: the root inode number is fixed by convention (0, or 2 in ext2), and block 0 holds a perfect directory (`.` = 0, `..` = 0). So fsck can safely set the type back to **dir**.
- If it couldn't (or simply cleared inode 0), **everything is unreachable**. Every file and directory would end up in `lost+found` with its name lost.

## Problem 8
**Q:** `-S 10`: what is it? Is there redundancy that helps?

**Ans:** In /w's data block, `(..,0)` became **`(..,3)`**: the parent pointer points to inode 3, which is free. **Yes, there is redundancy**: the root directory contains `(w,4)`, so /w's real parent is **0**. fsck rebuilds `..` from the top-down tree walk.

## Problem 9
**Q:** `-S 16` and `-S 20`: what are they? How should fsck fix them?

**Ans:**
| Seed | Corruption | Fix |
|---|---|---|
| 16 | **file** inode 13 now points to block **7**, which is free in the data bitmap (it was `a:-1`) | Block 7 holds no valid data for this file → **clear the pointer** (`a:-1`, back to an empty file). Don't mark garbage as allocated |
| 20 | **directory** inode 8 (/g) points to block **11** instead of 6 | Block 11 is free/garbage, not a valid directory block. Block 6 is still marked used and contains `(.,8) (..,0) (s,15)`, a perfect match for inode 8 → **point inode 8 back at block 6** |
Directories carry **self-identifying** content (`.` = own inumber), so pointers to them can be validated and recovered. Plain file data can't be. This motivates checksums and back-pointers (CH45).
