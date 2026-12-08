# CH17 HW – Free-Space Management (`malloc.py`)

> **Context.** Homework for CH17 (Free-Space Management). `malloc.py` simulates a free-list allocator over a 100-byte heap starting at address 1000. Flags: `-n` number of ops, `-H` header size, `-p` policy (BEST / WORST / FIRST), `-l` list order (ADDRSORT / SIZESORT+ / SIZESORT-), `-C` coalesce on free, `-P` percent of ops that are allocs, `-A` explicit ops (`+10` = alloc 10, `-0` = free ptr[0]), `-c` answers. All traces below were produced with `-c`.

## Problem 1
**Q:** Run `-n 10 -H 0 -p BEST -s 0`. Predict each alloc/free return value and the free list after each request. How does the free list change over time?

**Ans:**
| Op | Returns | Free list after |
|---|---|---|
| Alloc(3) | 1000 | [1003 sz 97] |
| Free(ptr0) | 0 | [1000 sz 3] [1003 sz 97] |
| Alloc(5) | 1003 | [1000 sz 3] [1008 sz 92] |
| Free(ptr1) | 0 | [1000 sz 3] [1003 sz 5] [1008 sz 92] |
| Alloc(8) | 1008 | [1000 sz 3] [1003 sz 5] [1016 sz 84] |
| Free(ptr2) | 0 | [1000 sz 3] [1003 sz 5] [1008 sz 8] [1016 sz 84] |
| Alloc(8) | 1008 (exact fit) | [1000 sz 3] [1003 sz 5] [1016 sz 84] |
| Free(ptr3) | 0 | [1000 sz 3] [1003 sz 5] [1008 sz 8] [1016 sz 84] |
| Alloc(2) | 1000 (best = sz 3) | [1002 sz 1] [1003 sz 5] [1008 sz 8] [1016 sz 84] |
| Alloc(7) | 1008 (best = sz 8) | [1002 sz **1**] [1003 sz 5] [1015 sz **1**] [1016 sz 84] |
- Without coalescing, the free list only **grows and fragments**. Neighbouring free chunks (1000 + 1003 + 1008 …) are never merged, and best fit leaves tiny 1-byte slivers.

## Problem 2
**Q:** What changes with `-p WORST`?

**Ans:** Worst fit always carves from the **largest** chunk (the big tail). The small freed chunks are never reused, so the list ends **longer** (5 entries vs 4) and each alloc must scan the whole list:
```
Alloc(8) → 1016,  Alloc(2) → 1024,  Alloc(7) → 1026
Final: [1000 sz 3][1003 sz 5][1008 sz 8][1016 sz 8][1033 sz 67]
Total elements searched: WORST 20  vs  BEST 18
```

## Problem 3
**Q:** What about `-p FIRST`? What gets faster?

**Ans:** **The search.** First fit stops at the first chunk that is big enough instead of scanning the whole list. Here it returns the same addresses as BEST, but searches **13** elements in total vs **18** (BEST) and **20** (WORST). For example, Alloc(2) searches 1 element instead of 4.

## Problem 4
**Q:** Try `-l ADDRSORT`, `-l SIZESORT+`, `-l SIZESORT-`. How does list order interact with each policy?

**Ans:** (`-n 10 -H 0 -s 0`, total elements searched / final list length)

| Policy | ADDRSORT | SIZESORT+ | SIZESORT− |
|---|---|---|---|
| BEST | 18 / 4 | 18 / 4 | 18 / 4 |
| WORST | 20 / 5 | 20 / 5 | 20 / 5 |
| FIRST | 13 / 4 | 13 / 4 | **6** / 5 |
- **BEST and WORST don't care about the order**: they always scan the whole list.
- **FIRST does**:
  - FIRST + **SIZESORT+** (smallest first) picks the first chunk that fits, which is the smallest one that fits → it **is best fit**.
  - FIRST + **SIZESORT−** (largest first) picks the head → it **is worst fit**, but with an O(1) search (6 elements total). The trade-off is that the list fragments like worst fit.
- **ADDRSORT** is the order that makes **coalescing** possible (Problem 5).

## Problem 5
**Q:** `-n 1000`: what happens to large requests over time? Compare with and without `-C`. Does order matter?

**Ans:** (`-n 1000 -H 0 -s 0`, failed allocs / final free-list length)

| Policy | No `-C` | `-C` ADDRSORT | `-C` SIZESORT+ | `-C` SIZESORT− |
|---|---|---|---|---|
| BEST | 177 / 31 | **29 / 1** | 163 / 28 | 170 / 33 |
| WORST | 658 / 100 | **34 / 1** | 626 / 100 | 600 / 100 |
| FIRST | 210 / 51 | **33 / 1** | 163 / 28 | 582 / 98 |
- **Without coalescing**, the heap gets chopped into many tiny chunks. Large requests start to **fail** even though plenty of total space is free. WORST is the worst case: 100 chunks of 1 byte and 658 failures.
- **With `-C`, the order matters a lot**: the simulator only merges chunks that are **adjacent in the list**. That only works when the list is **address-sorted**. With ADDRSORT the free list collapses back to **1 chunk** and failures drop by ~5–20×. With SIZESORT, neighbouring chunks are rarely next to each other in the list, so coalescing barely helps.

## Problem 6
**Q:** Set `-P` (percent allocs) above 50. What happens as it approaches 100? As it approaches 0?

**Ans:** (`-n 1000 -H 0 -p BEST -C -s 0`)

| `-P` | Allocs | Failed | Final free list |
|---|---|---|---|
| 10 | 500 | 0 | [1000 sz 100] (everything freed) |
| 50 | 515 | 29 | [1002 sz 98] |
| 80 | 793 | 549 | 7 tiny chunks |
| 99 | 987 | 947 | empty |
| 100 | 1000 | 983 | empty |
- **Near 100**: almost no frees, so the 100-byte heap fills up within a few requests and nearly every later alloc **fails** (returns −1).
- **Near 0**: an op can only be a free if something is allocated, so the sim ends up alternating alloc/free. Memory is always returned and the heap coalesces back into one chunk → no failures.

## Problem 7
**Q:** Use `-A` to create highly fragmented free space. How do policies and options change the free list?

**Ans:** Allocate ten 10-byte blocks, free **every other** one, then ask for 20 bytes:
```
malloc.py -H 0 -p BEST -A +10,+10,+10,+10,+10,+10,+10,+10,+10,+10,-0,-2,-4,-6,-8,+20 -c
ptr[10] = Alloc(20) returned -1 (searched 5 elements)
Free List [ Size 5 ]: [1000 sz 10][1020 sz 10][1040 sz 10][1060 sz 10][1080 sz 10]
```
**50 bytes are free**, but no single chunk is ≥ 20 → **external fragmentation**. The failure is the same under BEST, WORST and FIRST: **no fit policy can fix it**, only coalescing can. Add `-C`, free `ptr[1]`, and 1000–1030 merges into one 30-byte chunk → `Alloc(20)` returns **1000**.

![OSTEP_HW_CH17_frag|750](../Picture/OSTEP_HW_CH17_frag.png)
- Another `-A` example (`+20×5, -0,-2,-4, +10,+10,+10`): BEST and FIRST reuse the freed 20-byte holes and leave 2 chunks. WORST keeps splitting the biggest hole and leaves **3** chunks of 10.
