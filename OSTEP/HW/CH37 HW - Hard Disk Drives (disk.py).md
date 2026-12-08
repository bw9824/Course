# CH37 HW – Hard Disk Drives (`disk.py`)

> **Context.** Homework for CH37 (Hard Disk Drives). `disk.py` simulates a tiny disk: **3 tracks** (12 sectors each by default, so 30° per sector), a head that starts at track 0 near sector 6, **seek speed** `-S` (default 1 distance unit per time unit; adjacent tracks are 40 apart), **rotation speed** `-R` (default 1 degree per time unit, so 1 rotation = 360 and 1 sector = 30). Other flags: `-a` request list, `-A n,max,min` random requests, `-p` FIFO/SSTF/SATF/BSATF, `-w` scheduling window, `-o` track skew, `-z` zones (degrees per sector per track), `-c` answers.
>
> The graphics mode needs Tk, so it was run headless (a stub `tkinter` module on `PYTHONPATH`; `-c` text output is unchanged). Every number below is simulator output.

**Time per request = seek + rotate + transfer.** Transfer of one sector = 30. Seek to an adjacent track = 40 / S.

## Problem 1
**Q:** Compute seek, rotation and transfer times for `-a 0`, `-a 6`, `-a 30`, `-a 7,30,8`, `-a 10,11,12,13`.

**Ans:**
| Request | Seek | Rotate | Transfer | Total | Why |
|---|---|---|---|---|---|
| `-a 0` | 0 | 165 | 30 | **195** | Head is at sector 6's angle; sector 0 is about half a turn away |
| `-a 6` | 0 | 345 | 30 | **375** | The head starts just past sector 6, so it needs almost a full turn |
| `-a 30` | 80 | 265 | 30 | **375** | Seek 2 tracks (80); the rotation continues during the seek |
| `-a 7,30,8` | 160 | 545 | 90 | **795** | 7 → 30 (out to track 2) → 8 (back to track 0): two long seeks |
| `-a 10,11,12,13` | 40 | 425 | 120 | **585** | 11 follows 10 directly, but 12 is on track 1. The seek makes the head **just miss** 12 → wait almost a full rotation (320) |

## Problem 2
**Q:** Repeat with seek rates `-S 2, 4, 8, 10, 40, 0.1`.

**Ans:** (total time)

| `-S` | `-a 30` | `-a 7,30,8` | `-a 10,11,12,13` |
|---|---|---|---|
| 0.1 | 1095 (seek 801) | 2235 | 945 |
| 1 (default) | 375 | 795 | 585 |
| 2 | 375 (seek 40, rotate 305) | 795 | 585 |
| 4 | 375 (seek 20) | **435** | 585 |
| 8 / 10 / 40 | 375 | 435 | 585 |
- Faster seeks shrink the seek part, but the rotation wait grows to fill the gap. The total only changes when a faster seek **arrives before the target sector passes** (7,30,8: with S ≥ 4 the head catches sector 30 on the same rotation).
- `-a 0` and `-a 6` need no seek, so they don't change (195 and 375).
- **Rotation dominates** small random I/O. Making seeks faster alone helps only at the "just missed it" boundaries.

## Problem 3
**Q:** Repeat with rotation rates `-R 0.1, 0.5, 0.01`.

**Ans:** Slower rotation scales the **rotate and transfer** terms by 1/R:

| `-R` | `-a 0` | `-a 6` | `-a 30` | `-a 7,30,8` | `-a 10,11,12,13` |
|---|---|---|---|---|---|
| 1 | 195 | 375 | 375 | 795 | 585 |
| 0.5 | 390 | 750 | 750 | 1590 | **1170** |
| 0.1 | 1950 | 3750 | 3750 | 4349 | 5850 |
| 0.01 | 19500 | 37501 | 37501 | 43500 | 58501 |
With very slow rotation, seeks become relatively cheap. For example, 7,30,8 at R = 0.1 no longer misses a whole rotation (4349 instead of 10 × 795).

## Problem 4
**Q:** For `-a 7,30,8`, what order is best? Run SSTF.

**Ans:** **7, 8, 30**: serve both track-0 requests, then seek once.
```
-p SSTF -a 7,30,8
Block:   7  Seek:  0  Rotate: 15  Transfer: 30  Total:  45
Block:   8  Seek:  0  Rotate:  0  Transfer: 30  Total:  30
Block:  30  Seek: 80  Rotate:190  Transfer: 30  Total: 300
TOTALS      Seek: 80  Rotate:205  Transfer: 90  Total: 375     (FIFO: 795)
```

## Problem 5
**Q:** Run SATF on `-a 7,30,8`. Does it differ? Find a workload where SATF beats SSTF. When is SATF better?

**Ans:** For 7,30,8, SATF = SSTF (375). Both pick 7 and 8 first.
A workload where they differ: **`-a 5,13`**.

| Policy | Order | Total |
|---|---|---|
| SSTF | 5 (same track, but 315 of rotation) → 13 | 585 |
| **SATF** | 13 (seek 40, rotate 155) → 5 (seek 40, rotate 50) | **345** |
SSTF only looks at seek distance and so picks the same-track request, even though it is almost a full rotation away. SATF compares the total **seek + rotation** time. SATF wins when **seek and rotation times are comparable** (modern disks), because then a nearby track can be faster than the current one.

## Problem 6
**Q:** `-a 10,11,12,13` performs poorly. Add track skew `-o`. What skew is best for `-S 1`, `-S 2`, `-S 4`? Give a formula.

**Ans:**
| `-o` | 0 | 1 | 2 | 3 | 4 |
|---|---|---|---|---|---|
| S = 1 | 585 | 615 | **285** | 315 | 345 |
| S = 2 | 585 | **255** | 285 | 315 | 345 |
| S = 4 | 585 | **255** | 285 | 315 | 345 |
Skew shifts the next track's sectors so that sector 12 arrives just after the seek finishes:
```
skew (sectors) = ceil( seek_time_to_next_track / time_per_sector )
              = ceil( (40 / S) / (360 / sectors_per_track / R) )
S=1: ceil(40/30) = 2     S=2: ceil(20/30) = 1     S=4: ceil(10/30) = 1
```

## Problem 7
**Q:** Multi-zone disk `-z 10,20,30` (outer track 10° per sector = 36 sectors, middle 18, inner 12). Random requests: compute bandwidth per zone.

**Ans:** Measured with 30 × 5 random single-sector requests in each zone:

| Zone | Sectors/track | Transfer per sector | Peak (sequential) bandwidth | Random-request bandwidth |
|---|---|---|---|---|
| Outer (0–35) | 36 | 10 | 0.1 sectors/unit | 5.19 sectors / 1000 units |
| Middle (36–53) | 18 | 20 | 0.05 | 5.27 / 1000 |
| Inner (54–65) | 12 | 30 | 0.033 | 4.57 / 1000 |
- **Sequential** bandwidth is 3× higher on the outer track (more sectors pass the head per rotation).
- For **random** single-sector requests, rotation and seek dominate, so the zones are nearly equal (~5 sectors per 1000 units). Zoning only pays off for large sequential transfers.

## Problem 8
**Q:** SATF with 1000 random requests (`-A 1000,-1,0`), vary the window `-w` from 1 to 1000. What window is best? Does the policy matter at `-w 1`?

**Ans:**
![OSTEP_HW_CH37_window|650](../Picture/OSTEP_HW_CH37_window.png)

| `-w` | 1 | 2 | 4 | 8 | 16 | 32 | 64 | 128 | 1000 |
|---|---|---|---|---|---|---|---|---|---|
| Total (seed 1) | 219,195 | 148,995 | 102,315 | 69,255 | 53,655 | 44,655 | 38,985 | **35,835** | 35,835 |
| Total (seed 2) | 229,815 | 149,655 | 101,775 | 72,975 | 52,605 | 42,165 | 36,645 | 35,565 | 35,475 |
- The bigger the window, the better, with diminishing returns after ~64–128.
- At **`-w 1` the policy doesn't matter**: FIFO, SSTF and SATF all give 219,195, because there is only one request to choose from.

## Problem 9
**Q:** Create a request stream that starves one request under SATF. Does BSATF (`-w 4`) fix it? How should a disk balance performance and starvation?

**Ans:** Request 30 (track 2) followed by 36 requests that walk around track 0 (`-a 30,7,8,9,…`):

| Policy | When block 30 is served | Total |
|---|---|---|
| SATF | **37th of 37** (always something cheaper on track 0) | 1455 |
| SATF `-w 4` (sliding window) | 37th of 37 | 1455 |
| **BSATF `-w 4`** | **4th of 37** | 1455 |
- **BSATF** takes the requests in fixed **batches** of 4, so a waiting request is served within its batch. Here the total time is even unchanged.
- The general trade-off: bounded windows or deadlines (like Linux's deadline and CFQ schedulers) give up a bit of throughput to guarantee a maximum wait.

## Problem 10
**Q:** Find a request set where greedy scheduling (SATF) is not optimal.

**Ans:** **`-a 3,14`**:

| Order | Total |
|---|---|
| SATF (greedy): 14 first (access 225), then 3 | 645 |
| 3 first, then 14 (SSTF/FIFO) | **615** |
SATF picks 14 because it is the cheapest **next** request. That leaves the head at a bad angle for sector 3 (seek 40 + rotate 320). Going to 3 first costs more now but less overall. Greedy = locally optimal, not globally optimal. The optimal schedule needs a search over orderings (like the travelling-salesman problem).
