# Hard Disk Drives

> Context: CH36 showed how the OS talks to a device. The **hard disk drive** has been the main persistent store for decades, and file-system design depends on its behavior. Crux: how do modern disks store data, what's the interface, and how do you schedule requests for performance? Key lesson: **sequential ≫ random**, because of mechanical **seek** and **rotation** costs.

## 1. The Interface
- A disk = an array of **sectors** (**512 bytes**), addressed **0 to n−1** (the address space of the drive).
- Multi-sector operations are common (file systems use 4KB), but the drive only guarantees a **single 512-byte write is atomic** → power loss mid-write can leave a **torn write**.
- "Unwritten contract": accessing two blocks **near** each other is faster than far apart; **sequential** (contiguous) access is the fastest mode — much faster than random.

## 2. Basic Geometry
![OSTEP_CH37_disk_geometry|750](Picture/OSTEP_CH37_disk_geometry.png)
| Part | Meaning |
|---|---|
| **Platter** | Circular hard surface storing data magnetically; **two surfaces** each |
| **Spindle** | Motor spinning the platters at a fixed rate (**RPM**, 7,200–15,000) |
| **Track** | Concentric circle of sectors on a surface (hundreds of tracks fit in a human hair's width) |
| **Disk head** | Reads/writes; one per surface |
| **Disk arm** | Moves all heads together across the surface |
- 10,000 RPM → one rotation = 60 s / 10,000 = **6 ms**.

## 3. A Simple Disk Drive
| Component | Meaning |
|---|---|
| **Rotational delay** | Wait for the desired sector to rotate under the head. Full rotation R → average **R/2** |
| **Seek** | Move the arm to the right track: **acceleration → coasting → deceleration → settling** (settling alone 0.5–2 ms) |
| **Transfer** | Read/write as the sector passes under the head |
- Fig 37.3: head on the inner track, request for sector 11 on the outer track → seek; meanwhile the platter rotates ~3 sectors.

### Some other details
| Detail | Meaning |
|---|---|
| **Track skew** | Sector numbers offset across tracks (Fig 37.4: skew of 2) so a sequential read crossing a track boundary doesn't just miss the next block during the head switch/seek |
| **Multi-zoned** | Outer tracks are longer → hold more sectors; zones of tracks share the same sectors-per-track |
| **Cache / track buffer** | 8–16 MB on-drive memory; e.g., read a whole track so later reads hit the cache |
| **Write-back** (immediate reporting) | Ack the write once it's in the drive's cache → fast, but dangerous if the FS relies on write **ordering** |
| **Write-through** | Ack only after the data is on the platter |

> 💡 **Dimensional analysis**: e.g., time per rotation = (1 minute / 10,000 rotations) × (60 s / 1 min) × (1000 ms / 1 s) = 6 ms/rotation. Let units cancel.

## 4. I/O Time: Doing the Math
```
T_I/O = T_seek + T_rotation + T_transfer          (Eq 37.1)
R_I/O = Size_transfer / T_I/O                     (Eq 37.2)
```
| (Fig 37.5) | Cheetah 15K.5 (SCSI) | Barracuda (SATA) |
|---|---|---|
| Capacity | 300 GB | 1 TB |
| RPM | 15,000 | 7,200 |
| Average seek | 4 ms | 9 ms |
| Max transfer | 125 MB/s | 105 MB/s |
| Platters | 4 | 4 |
| Cache | 16 MB | 16/32 MB |
| Connects via | SCSI | SATA |
- Cheetah = **performance** drive (fast, small); Barracuda = **capacity** drive (slow, big, cheap per byte).

![OSTEP_CH37_random_vs_seq|700](Picture/OSTEP_CH37_random_vs_seq.png)
| Workload (Fig 37.6) | Cheetah | Barracuda |
|---|---|---|
| **Random** 4KB: T_I/O | 4 + 2 + 0.03 ≈ **6 ms** | 9 + 4.2 + 0.04 ≈ **13.2 ms** |
| Random R_I/O | **0.66 MB/s** | **0.31 MB/s** |
| **Sequential** 100MB R_I/O | **125 MB/s** | **105 MB/s** |
- ~**200–300×** gap. Example: a 512KB transfer at 100 MB/s ≈ 5 ms.

> 💡 **Use disks sequentially**: transfer data to and from disks sequentially whenever possible; if not, at least transfer in **large chunks**.

> 💡 **Computing the "average" seek**: over all pairs of tracks, the average seek **distance** is **1/3** of the full distance → the average seek time ≈ 1/3 of a full seek.

## 5. Disk Scheduling
- Unlike CPU jobs, we can **estimate** how long each disk request will take → the **disk scheduler** can act greedily, SJF-style.

| Algorithm | Idea | Problem |
|---|---|---|
| **SSTF** (Shortest Seek Time First) | Pick the request on the **nearest track** (Fig 37.7: serve sector 21 on the middle track before sector 2 on the outer) | OS doesn't know geometry → use **NBF** (nearest block first); **starvation** of far tracks |
| **SCAN / elevator** | Sweep across the tracks in one direction, serving requests in order; a sweep = one pass | Ignores rotation |
| **F-SCAN** | Freeze the queue during a sweep; new requests wait for the next sweep | Avoids starving far requests |
| **C-SCAN** (circular) | Sweep only outer → inner, then reset to the outer edge | Fairer to inner and outer tracks |
| **SPTF / SATF** (Shortest Positioning/Access Time First) | Consider **seek and rotation** together | Needs geometry and head position → done **inside the drive** |
- Fig 37.8: head at sector 30 (inner track); requests for 16 (middle track) and 8 (outer track). If seek ≫ rotation → serve 16 (SSTF is fine). If seek ≈ rotation → serving 8 may be faster (shorter rotational wait).

> 💡 **It always depends (Livny's Law)**: the right answer depends on the details (here: relative seek vs rotation costs).

## 6. Other Scheduling Issues
| Issue | Meaning |
|---|---|
| Where is scheduling done? | Today: the OS picks a few good requests, the **disk** schedules them internally (SPTF), possibly many at once |
| **I/O merging** | Requests for blocks 33, 8, 34 → merge 33 + 34 into one two-block request → fewer requests, less overhead |
| **Work-conserving** | Issue a request as soon as one is available |
| **Non-work-conserving** (**anticipatory disk scheduling**) | Wait a bit for a "better" request to arrive (often improves overall efficiency) |

## 7. Summary
- A disk is a mechanical device: **seek + rotation** dominate random I/O; sequential access is orders of magnitude faster. Scheduling (SSTF, SCAN, SPTF) and merging try to reduce positioning time.
