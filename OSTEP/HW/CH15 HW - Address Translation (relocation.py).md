# CH15 HW – Address Translation (`relocation.py`)

> **Context.** Homework for CH15 (Mechanism: Address Translation). `relocation.py` generates virtual addresses (VAs) and asks whether each is in bounds under **base-and-bounds** and, if it is, what physical address (PA) it maps to. Rule: **valid iff VA < limit**, then **PA = base + VA**. Flags: `-s` seed, `-n` number of VAs, `-a` address-space size (default 1k), `-p` physical memory size (default 16k), `-b` base, `-l` limit, `-c` answers. All answers below come from `-c`.

## Problem 1
**Q:** Run with seeds 1, 2 and 3. For each VA, is it in bounds? If so, translate it.

**Ans:**
| Seed | Base | Limit | VA (dec) → result |
|---|---|---|---|
| 1 | 13884 | 290 | 782 ✗, **261 → 14145**, 507 ✗, 460 ✗, 667 ✗ |
| 2 | 15529 | 500 | **57 → 15586**, **86 → 15615**, 855 ✗, 753 ✗, 685 ✗ |
| 3 | 8916 | 316 | 378 ✗, 618 ✗, 640 ✗, **67 → 8983**, **13 → 8929** |
- ✗ = SEGMENTATION VIOLATION (VA ≥ limit). Example: seed 1, VA 261 < 290 → PA = 13884 + 261 = 14145.

## Problem 2
**Q:** `-s 0 -n 10`: what must `-l` be so that **all** generated VAs are in bounds?

**Ans:** The largest VA in that run is **929** (0x3a1). Bounds checks `VA < limit`, so **limit = 930**.
```
-l 929 → 1 violation (VA 929)
-l 930 → 0 violations
```

## Problem 3
**Q:** `-s 1 -n 10 -l 100`: what is the maximum base so that the whole address space still fits in physical memory?

**Ans:** Physical memory is 16 KB = 16384 bytes. The address space occupies `[base, base + limit)`, so **base ≤ 16384 − 100 = 16284**.
```
-b 16284 → OK
-b 16285 → Error: address space does not fit into physical memory with those base/bounds values.
           Base + Limit: 16385   Psize: 16384
```

## Problem 4
**Q:** Repeat with larger address spaces (`-a`) and physical memories (`-p`).

**Ans:** The rules don't change: valid iff `VA < limit`, `PA = base + VA`, and `base + limit ≤ psize`. Only the numbers scale. For example, with `-a 1m -p 512m`, the maximum base for a full-size limit is 512m − 1m.

## Problem 5
**Q:** What fraction of random VAs are valid, as a function of the bounds register? Plot it for limits from 0 to the address-space size.

**Ans:** It is **linear**: valid fraction ≈ `limit / asize`, because the simulator draws VAs uniformly from `[0, asize)`. Measured over 20 seeds × 50 VAs (`-a 1k`):

| limit | 0 | 128 | 256 | 512 | 768 | 1024 |
|---|---|---|---|---|---|---|
| % valid | 0 | 12.6 | 25.0 | 49.9 | 74.5 | 100 |

![OSTEP_HW_CH15_valid_frac|650](../Picture/OSTEP_HW_CH15_valid_frac.png)
```python
# sweep script
for l in [0,128,256,512,768,1024]:
    v = t = 0
    for s in range(20):
        o = run(['./relocation.py','-s',str(s),'-n','50','-l',str(l),'-c'])
        v += o.count('VALID:'); t += o.count('VA ')
    print(l, v/t)
```
