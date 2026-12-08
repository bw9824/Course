# Beyond Physical Memory: Policies

> Context: CH21 gave the mechanism for paging to disk. When memory is full, the OS must pick a page to **evict** — the **replacement policy**. Crux: how to decide which page to evict? Main memory is a **cache** for all the virtual pages, so the goal is to minimize **cache misses**.

## 1. Cache Management
```
AMAT = T_M + (P_Miss × T_D)          (Eq 22.1)   P_Hit + P_Miss = 1.0
```
- T_M = memory access cost (~**100 ns**), T_D = disk access cost (~**10 ms**).
| Hit rate | AMAT |
|---|---|
| 90% (P_Miss = 0.1) | 100 ns + 0.1 × 10 ms ≈ **1.0001 ms** |
| 99.9% (P_Miss = 0.001) | ≈ **10.1 µs** |
- The disk cost **dominates** — even a tiny miss rate matters.

## 2. The Optimal Replacement Policy (Belady's MIN)
- Evict the page that will be accessed **furthest in the future**.
- Can't be implemented (needs the future) → used as a **baseline** to compare real policies.

Trace **0 1 2 0 1 3 0 3 1 2 1**, cache of 3 pages (Fig 22.1):
| Access | Hit/Miss | Evict | Cache |
|---|---|---|---|
| 0 | Miss | | 0 |
| 1 | Miss | | 0, 1 |
| 2 | Miss | | 0, 1, 2 |
| 0 | Hit | | 0, 1, 2 |
| 1 | Hit | | 0, 1, 2 |
| 3 | Miss | **2** (needed furthest away) | 0, 1, 3 |
| 0 | Hit | | 0, 1, 3 |
| 3 | Hit | | 0, 1, 3 |
| 1 | Hit | | 0, 1, 3 |
| 2 | Miss | **3** (0 or 3 both fine) | 0, 1, 2 |
| 1 | Hit | | 0, 1, 2 |
- **6 hits / 11 = 54.5%** (85.7% if you ignore the compulsory misses).

| Miss type (3 C's) | Cause |
|---|---|
| **Compulsory** (cold-start) | First reference to the item |
| **Capacity** | Cache too small, had to evict |
| **Conflict** | Hardware set-associativity limits — **not** an issue for the OS page cache (fully associative) |

> 💡 **Compare against optimal**: knowing the best possible result tells you how much room for improvement is left.

## 3. Simple Policies: FIFO and Random
| Policy | Idea | Same trace |
|---|---|---|
| **FIFO** | Evict the page that arrived first | **36.4%** (57.1% excluding compulsory) — evicts 0 even though it's about to be used |
| **Random** | Evict a random page | Depends on luck: over 10,000 trials, matches optimal (6 hits) a bit over **40%** of the time, sometimes ≤ 2 hits (Fig 22.4) |

### Belady's Anomaly
- FIFO on trace **1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5**: cache of 3 → **9** misses, cache of 4 → **10** misses — a bigger cache, a worse hit rate!
- Policies with the **stack property** (LRU): a cache of size N+1 always contains the contents of size N → can't get worse.

## 4. Using History: LRU
- **Principle of locality**: **spatial** (nearby pages) and **temporal** (recently used pages will be used again soon).
| Policy | Evicts | Note |
|---|---|---|
| **LRU** (Least Recently Used) | Page unused for the longest time | Matches optimal on the example trace (Fig 22.5) |
| **LFU** (Least Frequently Used) | Page used the fewest times | |
| MRU / MFU | Opposites | Usually bad — ignore locality |

## 5. Workload Examples (100 unique pages, 10,000 accesses)
![OSTEP_CH22_workloads|800](Picture/OSTEP_CH22_workloads.png)
| Workload | Result |
|---|---|
| **No locality** (random pages, Fig 22.6) | LRU = FIFO = Random; hit rate depends only on cache size; all reach 100% when the cache holds everything; OPT is better |
| **80-20** (80% of refs to 20% "hot" pages, Fig 22.7) | **LRU > FIFO ≈ Random**; OPT best. Whether LRU's gain matters depends on the miss cost |
| **Looping-sequential** (pages 0→49 repeatedly, Fig 22.8) | **Worst case for LRU and FIFO**: **0%** hits even with cache 49; **Random** does noticeably better |

## 6. Implementing Historical Algorithms
- Perfect LRU needs updating a structure on **every memory reference** → too costly.
- Hardware help: a time field per frame set on each access → still must scan all frames to find the oldest (4GB / 4KB = **1M pages**) → too slow.
- Crux: how to **approximate** LRU cheaply?

## 7. Approximating LRU: the Clock Algorithm
![OSTEP_CH22_clock|650](Picture/OSTEP_CH22_clock.png)
- Hardware **use bit** (reference bit) per page: set to 1 on access; only the OS clears it.
- **Clock**: all pages in a circular list, a **hand** points at one. On replacement:
  - use bit = 1 → clear it to 0, move to the next page.
  - use bit = 0 → **evict** this page.
- Fig 22.9 (80-20): Clock is a bit worse than LRU but much better than history-free policies.

## 8. Considering Dirty Pages
- Evicting a **dirty** (modified) page = write it to disk first (expensive); a **clean** page can just be dropped.
- Hardware **modified (dirty) bit**. Clock variant: first look for pages that are **unused and clean**, then unused dirty, and so on.

## 9. Other VM Policies
| Policy | Options |
|---|---|
| **Page selection** (when to bring a page in) | **Demand paging** (on access) or **prefetching** (e.g., bring page P+1 along with P when likely) |
| **Writing to disk** | **Clustering / grouping** many pending writes into one large write |

## 10. Thrashing
- Memory **oversubscribed**: the running processes' **working sets** exceed physical memory → the system pages constantly.
- **Admission control**: run only a subset of processes whose working sets fit ("do less work well").
- Linux **out-of-memory (OOM) killer**: kill a memory-hungry process (may kill the X server, leaving the display unusable).

> 💡 Today the best solution to excessive paging is often simple: **buy more memory**.
