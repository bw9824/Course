# CH43 HW – Log-structured File Systems (`lfs.py`)

> **Context.** Homework for CH43 (LFS). `lfs.py` shows the on-disk **log**: block 0 is the **checkpoint region (CR)**, which points to the live **imap chunk(s)**. Each update appends data blocks, a new inode and a new imap chunk to the log. `live` marks blocks that are still reachable. Flags:
> - `-n` commands, `-s` seed
> - `-o` show the operations, `-i` show the log after each one
> - `-L` explicit commands: `c,/f` create, `d,/d` mkdir, `w,/f,off,n` write n blocks at offset, `l,/old,/new` link, `r` remove
> - `-p c100` command mix, `-a s|r` sequential or random inode allocation
> - `-N` don't force a CR update, `-D` use the on-disk CR
> - `-c` answers
>
> Initial log: `[0] CR→3  [1] root dir data  [2] root inode  [3] imap: root=2`.

## Problem 1
**Q:** `./lfs.py -n 3` (several seeds): which commands ran, and which blocks are live? How much harder is `-n 5`?

**Ans:** Read the log from left to right. **Each command leaves a "signature"**:

| Command | New blocks appended |
|---|---|
| create file | dir data (new entry), dir inode, **file inode** (size 0), imap |
| write | **data block(s)**, file inode (new pointers and size), imap |
| mkdir | parent dir data, **new dir data (`.` `..`)**, parent inode, new dir inode, imap |
Example, `-s 1`: `create /tg4` (4–7) → `write /tg4 offset=6 size=0` (8 new inode with size 6, 9 imap) → `create /lt0` (10–13). **Live** = whatever the final imap (block 13) points to, plus what those inodes point to: 8, 10, 11, 12, 13 and the CR.
With `-n 5` it's the same method, but more superseded inodes and imaps to rule out.

## Problem 2
**Q:** `-i` shows the log after each command. Interpret each command's updates (seeds 1, 2, 3).

**Ans:** The key observation: **nothing is overwritten in place**. Changing one byte of metadata writes a new inode, which changes its imap entry, so a new imap chunk is written too. The CR is (in this simulator) updated after every command to point to the latest imap. Older copies become garbage that the cleaner can reclaim later.

## Problem 3
**Q:** `./lfs.py -o -F -s 100`: from the operations alone, what does the final state look like?

**Ans:** Replay the operations on the log without seeing the final contents. Append each command's signature (table above) and keep only the **newest** inode for each inumber. The final imap lists the newest inode address for every live file and directory. The CR points to that imap.

## Problem 4
**Q:** `./lfs.py -n 20 -s 1`: which pathnames are valid? Check with `-c -v`.

**Ans:** Start from the final imap → root inode → root data block, and recursively follow directory entries. Only names reachable from the root through the **current** imap are valid. Files that were deleted, or entries in superseded directory blocks, don't count. `-v` prints the "Live directories / Live files" lists to check against.

## Problem 5
**Q:** `-L c,/foo:w,/foo,0,1:w,/foo,1,1:w,/foo,2,1:w,/foo,3,1 -o`: write 4 blocks **one at a time**. What is live at the end?

**Ans:** Every single-block write appends **data + inode + imap**:
```
[ 8] live v0…   [ 9] inode size:1 ptrs:8            [10] imap
[11] live t0…   [12] inode size:2 ptrs:8 11         [13] imap
[14] live k0…   [15] inode size:3 ptrs:8 11 14      [16] imap
[17] live g0…   [18] live inode size:4 ptrs:8 11 14 17   [19] live imap
```
Live: the 4 data blocks (8, 11, 14, 17), the latest inode (18), the latest imap (19), and the directory (4, 5). **3 inodes and 3 imaps are dead**.

## Problem 6
**Q:** `-o -L c,/foo:w,/foo,0,4`: one write of 4 blocks. How does it compare? What does this say about buffering?

**Ans:**
```
[ 8] live v0…  [ 9] live t1…  [10] live k2…  [11] live g3…
[12] live inode size:4 ptrs: 8 9 10 11      [13] live imap
```
**6 blocks instead of 12**, and **no garbage** (all 4 data blocks are contiguous).

![OSTEP_HW_CH43_lfs_buffer|800](../Picture/OSTEP_HW_CH43_lfs_buffer.png)
The lesson: LFS must **buffer** updates in memory and write them as large **segments**. Writing block by block multiplies the metadata writes and the cleaning work.

## Problem 7
**Q:** `-L c,/foo:w,/foo,0,1` vs `-L c,/foo:w,/foo,7,1`. What's the difference? What does it say about the inode's size field?

**Ans:**
```
w,/foo,0,1 → inode: size:1 ptrs: 8 -- -- -- -- -- -- --
w,/foo,7,1 → inode: size:8 ptrs: -- -- -- -- -- -- -- 8
```
Both write **one** data block, but writing at offset 7 sets **size = 8**. `size` is the **logical length** (the highest offset written + 1), not the number of allocated blocks. Blocks 0–6 are a **hole**: unallocated, and they read as zeros. That's a **sparse file**.

## Problem 8
**Q:** `-L c,/foo` vs `-L d,/foo`. Similar and different?

**Ans:**
| | `c,/foo` (file) | `d,/foo` (directory) |
|---|---|---|
| Parent dir data with the new entry | ✓ | ✓ |
| Parent dir inode | ✓ (refs 2) | ✓ (**refs 3**: the new `..`) |
| New inode | `type:reg size:0`, no pointers | `type:dir size:1`, points to its block |
| New data block | — | **`[.,1] [..,0]`** |
| imap | ✓ | ✓ |
| Blocks appended | 4 | **5** |
A directory needs a data block right away (for `.` and `..`). An empty file doesn't.

## Problem 9
**Q:** `-L c,/foo:l,/foo,/bar:l,/foo,/goo -o -i`: which blocks does a hard link write? How does the refcount change?

**Ans:** Each `link` writes **the parent directory's data** (new name → same inumber), **the parent dir inode**, **the target file's inode** (refs + 1) and a **new imap**. No file data is copied:
```
create /foo   → dir [foo,1]                   file inode refs:1
link /foo /bar → dir [foo,1] [bar,1]          file inode refs:2
link /foo /goo → dir [foo,1] [bar,1] [goo,1]  file inode refs:3
```
Compared with create, link writes the same 4 kinds of blocks. The difference is that it updates the existing inode's refcount instead of initialising a fresh inode.

## Problem 10
**Q:** `-p c100 -n 10 -o -a s` vs `-a r` (sequential vs random inode numbers). What's different on disk? Why do inode numbers matter?

**Ans:**
```
-a s:  final imap chunk: 41 6 10 14 18 22 26 30 34 38 42   ← inodes 0..10 in ONE chunk
-a r:  several imap chunks, e.g.  [45 ...]  [-- -- -- -- 46 ...]  [50 ...]  [-- -- 26 ... 51 41 ...]
```
The imap is split into **chunks** (16 entries each here). Sequential inumbers keep all live entries in one chunk, so each update rewrites **one** imap block. Random inumbers scatter entries over many chunks, so **more imap blocks** must be written and kept live, and the CR must point to all of them. Inode numbering affects how much metadata LFS writes.

## Problem 11
**Q:** `./lfs.py -N -i -o -s 1000`: what if the CR is never updated, or only periodically? Could roll-forward recover the latest state?

**Ans:** With `-N` the CR keeps pointing at the **initial imap (block 3)** while the log grows. After a crash, recovery reads the CR → old imap → **only the empty root**. The created `/jm5`, `/jm5/jm2` and `/lb9` all look lost, even though their blocks are safely on disk.
- **Periodic CR updates** (real LFS: every ~30 s, alternating between two CRs with timestamps) bound how much is lost: everything up to the last checkpoint is safe.
- **Roll-forward**: start at the last checkpoint's log position and **scan forward** through the segments written after it. Each segment summary identifies the inodes and imap chunks in it, so the newest imap pieces can be re-applied. That recovers almost everything (in this run: back to the final imap, with /jm5, /lb9 and /jm5/jm2). Only a partially written final segment, without a valid summary or checksum, is discarded.
