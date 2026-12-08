# CH16 HW – Segmentation (`segmentation.py`)

> **Context.** Homework for CH16 (Segmentation). `segmentation.py` has **two segments**. The **top bit** of the VA selects the segment. Segment 0 (code/heap) grows **up** from `--b0`/`-b` with size `--l0`/`-l`. Segment 1 (stack) grows **down** from `--b1`/`-B` with size `--l1`/`-L`. A seg-1 VA is valid if `asize − VA ≤ l1`, and then `PA = b1 − (asize − VA)`. Flags: `-a` address space, `-p` physical memory, `-A` explicit VAs, `-c` answers.

## Problem 1
**Q:** `segmentation.py -a 128 -p 512 -b 0 -l 20 -B 512 -L 20` with `-s 0`, `-s 1`, `-s 2`. Translate the addresses.

**Ans:** VA < 64 → seg 0 (valid if VA < 20, PA = VA). VA ≥ 64 → seg 1 (valid if VA ≥ 128 − 20 = 108, PA = 512 − (128 − VA)).

| Seed | VA → result |
|---|---|
| 0 | **108 → seg1 PA 492**, 97 ✗(seg1), 53 ✗(seg0), 33 ✗(seg0), 65 ✗(seg1) |
| 1 | **17 → seg0 PA 17**, **108 → seg1 PA 492**, 97 ✗(seg1), 32 ✗(seg0), 63 ✗(seg0) |
| 2 | **122 → seg1 PA 506**, **121 → seg1 PA 505**, **7 → PA 7**, **10 → PA 10**, 106 ✗(seg1) |
- Example: VA 122 is in seg 1 with negative offset 122 − 128 = −6 → PA = 512 − 6 = 506.

## Problem 2
**Q:** Highest legal VA in segment 0? Lowest legal VA in segment 1? Lowest and highest illegal addresses? How would you test this with `-A`?

**Ans:**
| | VA |
|---|---|
| Highest legal in seg 0 | **19** (limit 20) |
| Lowest legal in seg 1 | **108** (128 − 20) |
| Lowest illegal | **20** |
| Highest illegal | **107** |
```
segmentation.py -a 128 -p 512 -b 0 -l 20 -B 512 -L 20 -A 19,20,107,108 -c
  VA 19  --> VALID in SEG0: 19
  VA 20  --> SEGMENTATION VIOLATION (SEG0)
  VA 107 --> SEGMENTATION VIOLATION (SEG1)
  VA 108 --> VALID in SEG1: 492
```

## Problem 3
**Q:** 16-byte address space in 128-byte physical memory, VAs 0..15. Choose base/bounds so the results are: valid, valid, violation × 12, valid, valid.

**Ans:** Each segment needs exactly **2 bytes**: seg 0 = VA 0–1 and seg 1 = VA 14–15.
```
segmentation.py -a 16 -p 128 -A 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15 \
                --b0 0 --l0 2 --b1 16 --l1 2 -c
VA 0,1 → VALID (SEG0) | VA 2..7 → violation (SEG0) | VA 8..13 → violation (SEG1) | VA 14,15 → VALID (SEG1)
```

![OSTEP_HW_CH16_seg_q3|750](../Picture/OSTEP_HW_CH16_seg_q3.png)
- The bases can be anything that keeps both segments inside the 128 bytes of physical memory without overlapping. The **limits** (2 and 2) are what matter.

## Problem 4
**Q:** How would you configure the simulator so that ~90% of random VAs are valid? Which parameters matter?

**Ans:** What matters is the **limits relative to the address-space size**, not the bases. VAs are uniform over `[0, asize)`, so:
```
valid fraction ≈ (l0 + l1) / asize   →   l0 + l1 ≈ 0.9 × asize
```
Each segment can cover at most half of the space (asize/2). With `-a 128`, use `-l 58 -L 58` (116/128 = 90.6%). Measured: `-n 1000 -s 3` → **905 / 1000 valid**. The bases only need to fit in physical memory.

## Problem 5
**Q:** Can you run the simulator so that **no** VAs are valid? How?

**Ans:** **Yes.** Set both limits to 0: `-l 0 -L 0`. Then nothing is inside either segment. Measured: `-a 128 -p 512 -b 0 -l 0 -B 512 -L 0 -n 100` → **0 / 100 valid**.
