# Log-structured File Systems (LFS)

> Context: FFS (CH41) still does many small writes per operation, and journaling (CH42) writes things twice. Rosenblum & Ousterhout (Berkeley, early 1990s) noticed: **memory is growing** (so reads hit the cache and disk traffic is mostly **writes**), the **random vs sequential** gap is huge, existing FSs do many small writes for a simple create, and they aren't **RAID-aware** (small-write problem). Crux: how to make **all writes sequential**? → buffer every update (data + metadata) in memory into a **segment**, write it sequentially to free space, and **never overwrite in place**.

![OSTEP_CH43_lfs_log|800](Picture/OSTEP_CH43_lfs_log.png)

## 1. Writing to Disk Sequentially
- Write data block **D** at address **A0**, then its updated inode **I** (pointing to A0) right after it → data and metadata go into the log together.
- Not enough on its own: two writes to consecutive addresses separated in time → the disk has rotated in between → wait almost a full rotation.

## 2. Writing Sequentially and Effectively
- **Write buffering**: collect updates in memory and write them in one large chunk — a **segment** (a few MB).
```
| D[j,0] | D[j,1] | D[j,2] | D[j,3] | I[j] | D[k,0] | I[k] |   ← one segment, one write
```

## 3. How Much to Buffer?
```
T_write     = T_position + D / R_peak              (43.1)
R_effective = D / T_write                          (43.2)
want R_effective = F × R_peak  →  D = F / (1 − F) × R_peak × T_position     (43.6)
```
- T_position = 10 ms, R_peak = 100 MB/s, F = 90% → **D = 9 MB** (F = 99% → 99 MB).

## 4. Problem: Finding Inodes
- In vsfs/FFS, inode locations are computable (fixed inode table). In LFS, inodes are **scattered** through the log and **move** every time they're rewritten.

## 5. Solution Through Indirection: The Inode Map (imap)
- **imap**: inode number → disk address of the **latest** version of that inode.
- The imap must be persistent → its pieces are written **into the log**, next to the data and inodes they describe:
```
| D (at A0) | I[k] (blk[0]: A0, at A1) | imap (m[k]: A1) |
```

> 💡 **Use a level of indirection**: the imap solves the moving-inode problem, just as page tables let memory pages move.

## 6. Completing the Solution: The Checkpoint Region (CR)
- A **fixed** location on disk (e.g., address 0) with pointers to the latest pieces of the imap.
- Updated only **periodically** (~every **30 s**) → doesn't hurt performance.

## 7. Reading a File from Disk: A Recap
1. Read the **CR** (at mount), then read the entire **imap** and **cache it in memory**.
2. A read: look up the inode number in the imap → read the most recent **inode** → follow its pointers (direct, indirect, ...) to the **data**.
- With the imap cached, a read costs about the same I/Os as a typical FS.

## 8. What About Directories?
- Directory data = (name, inode number) pairs, written to the log like any file. Creating `foo`: write new directory data, the directory's inode, foo's inode, and updated imap pieces.
- **Recursive update problem**: in any FS that never updates in place, moving an inode would force updating its directory, then that directory's parent, ... up to the root. LFS avoids it: directories hold **inode numbers**, and only the **imap** changes when an inode moves.

## 9. A New Problem: Garbage Collection
- Every overwrite leaves the old version of the block/inode behind → **garbage**.
- Option: keep old versions → a **versioning file system** (users can restore old files).
- LFS keeps only the latest version and runs a **cleaner** periodically, **segment by segment**: read M old segments, write their **live** blocks compactly into N new segments (N < M), free the M old ones for future writes.

![OSTEP_CH43_cleaning|750](Picture/OSTEP_CH43_cleaning.png)

## 10. Determining Block Liveness
- **Segment summary block** at the head of each segment: for every data block, its **inode number N** and **offset T** within the file.
```c
(N, T) = SegmentSummary[A];
inode  = Read(imap[N]);
if (inode[T] == A)
    // block D is alive
else
    // block D is garbage
```
- Shortcut: store a **version number** per file in the imap and in the summary; a mismatch means the block is dead without reading the inode.

## 11. A Policy Question: Which Blocks to Clean, and When?
| Question | Options |
|---|---|
| **When** | Periodically, during idle time, or when the disk is full |
| **Which** | Segregate **hot** segments (frequently overwritten — wait, more blocks will die soon) from **cold** segments (clean sooner) — Rosenblum & Ousterhout's heuristic |

## 12. Crash Recovery and the Log
- **CR updates**: two CRs at opposite ends of the disk, written alternately. Each update: write a header **timestamp**, the body, then a final block with the same timestamp → on reboot, choose the most recent CR with **consistent** timestamps.
- Segments written after the last checkpoint: **roll forward** — start from the last CR, find the end of the log, read the following segments and apply any valid updates.

## 13. Summary
- LFS turns all writes into **large sequential writes** (great on HDDs, RAID-5 friendly, and flash-friendly). Costs: **garbage collection** and extra indirection (imap).
- Never overwriting in place = **copy-on-write / shadow paging**; ideas live on in **WAFL** (NetApp), **ZFS**, **btrfs**, and flash **FTLs** (CH44).

> 💡 **Turn flaws into virtues**: WAFL turned LFS's leftover old versions into a feature — **snapshots**.

> 💡 **Details matter**: the cleaning policy and cost decided much of LFS's real-world performance debate.
