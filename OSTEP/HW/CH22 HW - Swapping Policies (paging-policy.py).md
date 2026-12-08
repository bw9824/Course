# CH22 HW – Beyond Physical Memory: Policies (`paging-policy.py`)

> **Context.** Homework for CH22 (Swapping: Policies). `paging-policy.py` replays a page reference stream through a cache of `-C` pages (default 3) with a replacement policy `-p`: FIFO, LRU, OPT, UNOPT, RAND, MRU, LFU or CLOCK (`-b` clock bits). Other flags: `-a` explicit addresses, `-f` address file, `-n` count, `-m` max page, `-s` seed, `-N` no trace, `-c` answers. Every hit rate below was produced by the simulator.

## Problem 1
**Q:** Generate traces with `-s 0 -n 10`, `-s 1 -n 10`, `-s 2 -n 10`. For FIFO, LRU and OPT, work out whether each access is a hit or a miss (cache size 3).

**Ans:** (✓ = hit, ✗ = miss)

| Seed | Policy | Trace | Hits |
|---|---|---|---|
| 0 | FIFO | 8✗ 7✗ 4✗ 2✗ 5✗ 4✓ 7✗ 3✗ 4✗ 5✗ | 1 |
| 0 | LRU | 8✗ 7✗ 4✗ 2✗ 5✗ 4✓ 7✗ 3✗ 4✓ 5✗ | 2 |
| 0 | OPT | 8✗ 7✗ 4✗ 2✗ 5✗ 4✓ 7✓ 3✗ 4✓ 5✓ | **4** |
| 1 | FIFO | 1✗ 8✗ 7✗ 2✗ 4✗ 4✓ 6✗ 7✗ 0✗ 0✓ | 2 |
| 1 | LRU | 1✗ 8✗ 7✗ 2✗ 4✗ 4✓ 6✗ 7✗ 0✗ 0✓ | 2 |
| 1 | OPT | 1✗ 8✗ 7✗ 2✗ 4✗ 4✓ 6✗ 7✓ 0✗ 0✓ | **3** |
| 2 | FIFO / LRU / OPT | 9✗ 9✓ 0✗ 0✓ 8✗ 7✗ 6✗ 3✗ 6✓ 6✓ | 4 (all equal) |
Example (seed 0, LRU), cache shown as LRU → MRU:
```
8 MISS [8]        7 MISS [8,7]      4 MISS [8,7,4]
2 MISS [7,4,2]    evict 8           5 MISS [4,2,5]    evict 7
4 HIT  [2,5,4]    7 MISS [5,4,7]    evict 2
3 MISS [4,7,3]    evict 5           4 HIT  [7,3,4]    5 MISS [3,4,5] evict 7
```
- OPT evicts the page used **furthest in the future**. At access 5 it keeps 4 and 7, so 7 later hits. Seed 2 has only immediate repeats, so every policy gets the same hits.

## Problem 2
**Q:** For a cache of size 5, build worst-case reference streams for FIFO, LRU and MRU. How much bigger must the cache be to approach OPT?

**Ans:**
| Policy | Worst-case stream | Hit rate C=5 | Hit rate C=6 | OPT C=5 |
|---|---|---|---|---|
| FIFO | loop over 6 pages: 0,1,2,3,4,5,0,1,… | **0%** | 80% | 66.7% |
| LRU | same loop over 6 pages | **0%** | 80% | 66.7% |
| MRU | 0,1,2,3,4, then 5,4,5,4,… | **0%** | 80% | 80% |
- **FIFO/LRU**: a loop of C + 1 pages always evicts exactly the page needed next. MRU and OPT handle it well (66.7%).
- **MRU**: after the cache fills, alternating between a new page and the most recently used one makes MRU evict the page that is needed next. LRU gets 80% on the same stream.
- **One extra page** (C = 6) is enough: the whole working set fits, and only the 6 compulsory misses remain (80% of 30). These cliffs are why a policy can look great or terrible depending only on cache size.

## Problem 3
**Q:** Generate a random trace with a script. How do you expect the policies to do?

**Ans:** With no locality, the hit rate ≈ **C / (number of distinct pages)** for every realistic policy. Only OPT, which sees the future, does better.
```python
import random; random.seed(0)
print(','.join(str(random.randint(0, 99)) for _ in range(1000)))   # 1000 refs over 100 pages
```
| Policy | C = 10 | C = 20 | C = 50 |
|---|---|---|---|
| FIFO | 8.9% | 19.5% | 47.8% |
| LRU | 9.3% | 19.4% | 46.9% |
| RAND | 10.8% | 20.1% | 47.2% |
| CLOCK | 10.2% | 19.2% | 48.3% |
| OPT | **34.2%** | **49.5%** | **74.1%** |
- All of them are ≈ C/100. LRU's history is useless when the past doesn't predict the future.

## Problem 4
**Q:** Generate a trace with locality. How does LRU do? How much better is it than RAND? How does CLOCK do, with different numbers of clock bits?

**Ans:** **80/20 workload**: 80% of references go to 20 "hot" pages and 20% go to the other 80 pages.
```python
import random; random.seed(1)
refs = [random.randint(0, 19) if random.random() < 0.8 else random.randint(20, 99)
        for _ in range(1000)]
```
| Policy | C = 10 | C = 20 | C = 50 |
|---|---|---|---|
| FIFO | 31.2% | 51.8% | 78.6% |
| RAND | 29.4% | 51.3% | 81.0% |
| CLOCK (1 bit) | 32.1% | 54.9% | 83.3% |
| **LRU** | **33.2%** | **58.0%** | **84.8%** |
| OPT | 59.9% | 78.8% | 89.0% |
CLOCK with more bits (C = 20): 1 bit = 52.7%, 2 bits = 54.9%, 3 bits = 57.3%.
- **LRU beats RAND** by ~4–7 points here. Its advantage is biggest when the cache is about the size of the hot set (C = 20).
- **CLOCK approximates LRU**. More clock bits give a finer "how recently used" history, so it gets closer to LRU (57.3% vs 58.0%).

## Problem 5
**Q:** Use `valgrind --tool=lackey --trace-mem=yes ls` to get a real reference trace, convert it to page numbers, and find how big a cache is needed. Plot the working set as the cache grows.

**Ans:** Converting the trace (4 KB pages):
```python
import re
pages = []
for line in open('lackey.txt'):                     # lines like " L 1ffefffe40,8"
    m = re.match(r'^\s*[ILSM]\s+([0-9a-f]+),', line)
    if m: pages.append(int(m.group(1), 16) >> 12)   # drop the 12-bit offset → VPN
```
`ls` made **943,810 references** to only **252 distinct pages**. LRU hit rate vs cache size:

| Cache (pages) | 1 | 2 | 4 | 8 | 16 | 32 | 64 | 256 |
|---|---|---|---|---|---|---|---|---|
| Hit rate | 51.6% | 87.2% | 95.1% | 97.3% | 98.4% | 99.8% | 99.95% | 99.97% |

![OSTEP_HW_CH22_ls_ws|700](../Picture/OSTEP_HW_CH22_ls_ws.png)
- A cache of **~8–16 pages (32–64 KB)** already serves > 97% of references, and 32 pages reach 99.8%. Real programs have a **small working set** (code loop + stack + a few data pages), which is why LRU-like policies work so well in practice.
- The 1-page hit rate is already 51.6% because consecutive instruction fetches and stack accesses usually stay in the same page.
