# CH41 HW – Locality and the Fast File System (`ffs.py`)

> **Context.** Homework for CH41 (FFS). `ffs.py` lays files out across **cylinder groups** (default: 10 groups, 10 inodes and 30 data blocks each). Input files: `file /a 40` creates a file with 40 blocks; `dir /j`; `delete /a`. Flags:
> - `-f` input file
> - `-L` large-file exception: switch to the next group after L blocks
> - `-i` inodes per group
> - `-A` spread directories: put each new directory in the group with the most free inodes, over the next A groups
> - `-C` contiguous allocation: require C free blocks in a row
> - `-T` spans, `-S` per-file stats, `-v` ops, `-c` answers
>
> **filespan** = max distance between a file's inode and any of its data blocks. **dirspan** = the same over a directory, its files' inodes and their data. Smaller = better locality.

## Problem 1
**Q:** `ffs.py -f in.largefile -L 4` (`/a` has 40 blocks). What does the allocation look like?

**Ans:** The first 4 blocks go in the inode's group (group 0, after the root directory's block). Then each following **chunk of 4 blocks moves to the next group** (1, 2, …, 9). The file is spread over all 10 groups.
```
group inodes    data
    0 /a-------- /aaaa----- ---------- ----------
    1 ---------- aaaa------ ---------- ----------
    ...
    9 ---------- aaaa------ ---------- ----------
```
This is the **large-file exception**: one big file must not fill its group, so other files in that directory can still be placed near their parent.

## Problem 2
**Q:** With `-L 30`? Check with `-S`.

**Ans:** Chunks of 30 blocks: group 0 holds the root dir block plus **29** blocks of `/a` (that fills the group), and the remaining **11** blocks go to group 1.
```
    0 /a-------- /aaaaaaaaa aaaaaaaaaa aaaaaaaaaa
    1 ---------- aaaaaaaaaa a--------- ----------
```
`-S` lists `/a`'s 40 data block addresses: 1–29 in group 0, then the first 11 blocks of group 1.

## Problem 3
**Q:** Compute `/a`'s filespan with `-T` for `-L 4` and `-L 100`.

**Ans:**
| `-L` | filespan | dirspan (/) |
|---|---|---|
| 4 | **372** | 373 |
| 30 | 59 | 60 |
| 100 | 59 | 60 |
- `-L 4` spreads the file across all 10 groups → the span covers nearly the whole disk.
- With `-L 100` the large-file exception never kicks in. The file fills group 0 and spills into group 1, the same layout as `-L 30`.
- The trade-off: small chunks give a bad filespan (seeks between chunks), but keep groups free for other files. FFS picks the chunk size so that the seek cost is amortized by the transfer of each chunk.

## Problem 4
**Q:** `in.manyfiles`: how will FFS place files across groups? (`-v` shows the creations.)

**Ans:** Rules: **files go in their parent directory's group**, and **each new directory goes in a different group** (one with free inodes).
```
group inodes    data
    0 /abcdefghi /aabbccdde effgghhii- ----------    ← root + its 9 files
    1 jlmnopqrC- jlmnopqrCC C--------- ----------    ← dir /j and its files
    2 tuvwxyzAB- tuuuvvvwww xxxyyyzzzA AABBB-----    ← dir /t and its files
```

## Problem 5
**Q:** Calculate the dirspan of the three directories with `-T`. How good is FFS at minimizing it?

**Ans:**
| Dir | dirspan |
|---|---|
| / | 28 |
| /j | 20 |
| /t | 34 |
| **average** | **27.33** |
Very good: each directory and all its files live **inside one group** (span ≤ one group's size of 40). Accessing everything in a directory needs no long seeks.

## Problem 6
**Q:** Shrink the inode table to 5 per group (`-i 5`). How does the layout change, and the dirspan?

**Ans:** Groups now run out of **inodes** before data. When the parent's group is full, the next file goes to the next group with a free inode:
```
    0 /abcd /aabbccdd- ...       ← only 4 of root's 9 files fit
    1 efghi eeffgghhii ...       ← the other 5 spill into group 1
    2 jlmno jlmno----- ...
    3 tuvwx tuuuvvvwww xxx---
    4 ypzqA yyypzzzqAA A-----    ← /t and /j files mixed together
    5 rBC-- rBBBCCC---
```
| Dir | `-i 128` (default) | `-i 5` |
|---|---|---|
| / | 28 | 49 |
| /j | 20 | **116** |
| /t | 34 | 78 |
| avg | 27.33 | **81.00** |

## Problem 7
**Q:** `ffs.py -f in.manyfiles -i 5 -A 2`: new directories go to the group (among the next 2) with the most free inodes. How does that affect dirspan? Why might it help?

**Ans:**
```
    2 jlmno ...     3 pqrC- ...      ← /j's files stay in groups 2–3
    4 tuvwx ...     5 yzAB- ...      ← /t's files stay in groups 4–5
```
| Dir | `-i 5` | `-i 5 -A 2` |
|---|---|---|
| / | 49 | 49 |
| /j | 116 | **45** |
| /t | 78 | **51** |
| avg | 81.00 | **48.33** |
Choosing a group with **more free inodes** for a new directory leaves room for that directory's future files right next to it, so they don't get mixed into another directory's groups. That's FFS's real policy: place a new directory in a group with few directories and many free inodes.

## Problem 8
**Q:** `in.fragmented` (create /a–/h with 1 block each, delete /a /c /e /g, then create /i with 8 blocks). Predict the layout. What's interesting about /i?

**Ans:**
```
-C 1:   0 /ib-d-f-h- /ibidifihi iii-------
```
`/i` takes the **holes** left by the deleted files (blocks 1, 3, 5, 7) and then 9, 10, 11, 12. Its blocks are **interleaved** with b, d, f, h → a sequential read of `/i` keeps skipping over other files' blocks. That's **fragmentation**: it hurts sequential performance even though there is plenty of contiguous free space just after.

## Problem 9
**Q:** `-C 2` (and larger): require contiguous runs. How does the layout change? How do filespan and dirspan change?

**Ans:**
```
-C 2:   0 /ib-d-f-h- /-b-d-f-hi iiiiiii---
```
| `-C` | /i layout | /i filespan | avg filespan | avg dirspan |
|---|---|---|---|---|
| 1 | in the 1-block holes + 9–12 | 21 | 12.20 | 22.00 |
| 2, 4, 8 | 1 block at 9, then 10–16 contiguous | 25 | 13.00 | 26.00 |
- With `-C ≥ 2` the single-block holes are skipped, so /i is nearly contiguous → **much better sequential read performance**.
- The **span metrics get slightly worse** (21 → 25) because the blocks sit further from the inode. Filespan measures distance, not contiguity.
- Larger `-C` changes nothing more here, because there is plenty of free space. In a fuller file system, large `-C` would fail to find runs and push data to other groups.
