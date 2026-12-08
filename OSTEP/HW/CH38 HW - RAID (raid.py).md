# CH38 HW – Redundant Arrays of Inexpensive Disks (`raid.py`)

> **Context.** Homework for CH38 (RAID). `raid.py` maps **logical** block requests to **physical** disk operations for RAID-0/1/4/5. Default: 4 disks, 4 KB chunks, 4 KB requests. Flags:
> - `-L` level, `-5 LS|LA` RAID-5 left-symmetric / left-asymmetric, `-D` disks, `-C` chunk size
> - `-S` request size, `-W rand|seq`, `-w` write %, `-n` requests, `-R` address range, `-s` seed
> - `-r` reverse (shows the physical ops, you guess the logical request), `-t` timing mode, `-c` answers
>
> Every mapping and timing below comes from the simulator.

## Problem 1
**Q:** Work out the mappings for RAID-0, 1, 4 and 5 with a few seeds. Tell left-symmetric and left-asymmetric RAID-5 apart.

**Ans:** Mapping rules for 4 disks and 1-block chunks (seed 1 addresses: 1343, 7637, 4954, 6515):

| Level | Rule | 1343 → | 7637 → |
|---|---|---|---|
| RAID-0 | disk = A mod 4, offset = A / 4 | disk 3, off 335 | disk 1, off 1909 |
| RAID-1 | 2 mirror pairs: pair = A mod 2, offset = A / 2. Reads can go to either copy | disk 3, off 671 | disk 2, off 3818 |
| RAID-4 | disk = A mod 3, offset = A / 3. Disk 3 = parity | disk 2, off 447 | disk 2, off 2545 |
| RAID-5 | row = A / 3. Parity rotates; data placement depends on LS/LA | disk 3, off 447 | LS: disk 1 / LA: disk 3 |

Telling them apart (logical blocks 0–11 as disk/offset):
```
LS: 0→d0 1→d1 2→d2 | 3→d3 4→d0 5→d1 | 6→d2 7→d3 8→d0 | 9→d1 10→d2 11→d3
LA: 0→d0 1→d1 2→d2 | 3→d0 4→d1 5→d3 | 6→d0 7→d2 8→d3 | 9→d1 10→d2 11→d3
     (parity: row0 d3, row1 d2, row2 d1, row3 d0)
```
- **Left-symmetric**: each row's data **starts on the disk right after the parity** and wraps around. Sequential blocks hit every disk in turn.
- **Left-asymmetric**: data always fills the disks from **disk 0 up, skipping the parity disk**.

## Problem 2
**Q:** Vary the chunk size (`-C`). How does it change the mappings?

**Ans:** The chunk is the unit of striping: **C/4KB consecutive blocks stay on one disk** before moving to the next.
```
RAID-0 seq 0..7 (disk,offset):
-C 4k : 0,0 1,0 2,0 3,0 0,1 1,1 2,1 3,1
-C 8k : 0,0 0,1 1,0 1,1 2,0 2,1 3,0 3,1
-C 16k: 0,0 0,1 0,2 0,3 1,0 1,1 1,2 1,3
```
General rule: `chunk = A / blocksPerChunk`, `disk = chunk mod N`, `offset = (chunk / N) × blocksPerChunk + A mod blocksPerChunk`. RAID-4/5 work the same, with parity per chunk-row.

## Problem 3
**Q:** Repeat with `-r` (given the physical I/Os, find the logical request).

**Ans:** Invert the rules:
- RAID-0: `A = offset × N + disk`.
- RAID-4/5: identify the parity disk for that row, then the data disk's position within the row.
- RAID-1: `A = offset × 2 + pair`.

Writes are easy to recognise: RAID-1 = 2 writes. A RAID-4/5 small write = **read data + read parity, write data + write parity**.

## Problem 4
**Q:** Larger requests (`-S 8k, 12k, 16k`) with `-r`: how do the I/O patterns change? Also with `-W seq`. Which sizes make RAID-4/5 much more efficient?

**Ans:** Physical ops for **100 write requests**:

| Size | RAID-0 | RAID-1 | RAID-4/5 random | RAID-4/5 sequential |
|---|---|---|---|---|
| 4k | 100 W | 200 W | 200 R + 200 W | 200 R + 200 W |
| 8k | 200 W | 400 W | 223 R + 341 W | 199 R + 333 W |
| **12k** | 300 W | 600 W | 216 R + 472 W | **0 R + 400 W** |
| 16k | 400 W | 800 W | 200 R + 600 W | 200 R + 600 W |
- **Small writes** (4k): read-modify-write → 4 I/Os per logical write.
- **12k = one full stripe** (3 data disks × 4k). With aligned sequential writes, parity is computed from the new data alone: **full-stripe write**, 4 writes and **no reads**:
```
LOGICAL WRITE to addr:1343 size:12288 (unaligned, random):
  read d2,447  read d3,447 | write d2,447  write d3,447       ← small write for the 1st block
  read d2,448 | write d0,448  write d1,448  write d3,448       ← partial-stripe (reconstruct) write
```
- RAID-4/5 is most efficient when requests are **multiples of the full stripe and aligned** to it.

## Problem 5
**Q:** Timing mode (`-t`): estimate 100 random reads on 4 disks for each level.

**Ans:** One random 4 KB I/O costs ≈ 10 time units (seek + rotation). With 4 disks working in parallel, 100 reads take about 100 × 10 / (disks that serve data):

| Level | 4 disks | Why |
|---|---|---|
| RAID-0 | 276 | all 4 disks serve reads |
| RAID-1 | 279 | reads are spread over both copies → also 4 disks |
| RAID-4 | **386** | only 3 disks hold data (the parity disk is idle for reads) |
| RAID-5 | 277 | parity rotates, so all 4 disks hold data |

## Problem 6
**Q:** Same with more disks. How does each level scale?

**Ans:** Random reads (100 × 4 KB):

| Disks | RAID-0 | RAID-1 | RAID-4 | RAID-5 |
|---|---|---|---|---|
| 4 | 276 | 279 | 386 | 277 |
| 8 | 156 | 168 | 165 | 159 |
| 16 | 87 | 93 | 115 | 87 |
All of them scale roughly **linearly** with N: RAID-0/1/5 with N, RAID-4 with N − 1. (Not perfectly linear, because random requests aren't evenly balanced across the disks.)

## Problem 7
**Q:** Same with all writes (`-w 100`). How does each level scale? Estimate the time for 100 random writes.

**Ans:**
![OSTEP_HW_CH38_raid_time|750](../Picture/OSTEP_HW_CH38_raid_time.png)

| Disks | RAID-0 | RAID-1 | RAID-4 | RAID-5 |
|---|---|---|---|---|
| 4 | 276 | 510 | **983** | 497 |
| 8 | 156 | 276 | 938 | 291 |
| 16 | 87 | 156 | 855 | 166 |
- **RAID-0**: N disks → 100 × 10 / N.
- **RAID-1**: 2 writes per request → half of RAID-0's throughput.
- **RAID-4**: every small write needs the **single parity disk** twice (read + write) → it **doesn't scale** (~1000 = 100 × 2 × ~5 no matter how many disks).
- **RAID-5**: 4 I/Os per write spread over all disks → ~N/4 random-write throughput, about RAID-1 speed. It scales linearly.

## Problem 8
**Q:** Timing mode with `-W seq`. Compare levels, reads vs writes, and request sizes. What request size should you use with RAID-4/5?

**Ans:** (100 sequential requests, 4 disks)

| Size | RAID-0 | RAID-1 | RAID-4 | RAID-5 |
|---|---|---|---|---|
| 4k (read / write) | 12.5 / 12.5 | 14.9 / 15.0 | 13.4 / 13.4 | 13.3 / 13.4 |
| 12k | 17.5 / 17.5 | 24.9 / 25.0 | 20.0 / 20.0 | 20.0 / 20.0 |
| 16k | 20.0 / 20.0 | 29.9 / 30.0 | 23.4 / 23.4 | 23.3 / 23.4 |
| 48k | 40.0 / 40.0 | 69.9 / 70.0 | 50.0 / 50.0 | 50.0 / 50.0 |
- Sequential I/O is ~20× faster than random (no seeks).
- RAID-0 gets the full N× bandwidth. RAID-1 gets ~N/2 (each block written twice; mirrored reads don't help sequential bandwidth). RAID-4/5 get (N−1)/N, because parity disks don't carry data.
- In this model, reads and writes take about the same time sequentially: the RMW reads are sequential too, so they're cheap. On real arrays, **full-stripe writes** avoid them entirely.
- **Rule of thumb for RAID-4/5**: use requests that are a **multiple of the stripe width** ((N − 1) × chunk = 12k here), aligned to stripe boundaries.
