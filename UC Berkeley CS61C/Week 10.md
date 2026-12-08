# Caches I–III: Performance, Terminology, Fully-Associative, Direct-Mapped, Set-Associative
Lec 26 (Caches I: Performance) · Lec 27 (Caches II) · Lec 28 (Caches III) · HW 8
Practice: [Disc 10](HW/Week%2011_Disc%2010.md)

## 1. Why Caches: Library Analogy
- Big memories are **slow** (bigger "catalog", longer "walk"). Goal: the **illusion** of a memory as large as DRAM and as fast as a register.
- Library: instead of walking to the stacks for every book, keep the books you're using on your **desk** (= cache). A desk holds ~10 books out of millions, but that's your **working set**.
- Unlike books, a cache holds **copies** of memory data.

## 2. Memory Hierarchy
![CS61C_W10_memory_hierarchy|850](HW/Picture/CS61C_W10_memory_hierarchy.png)
- **Processor–memory gap**: CPUs got faster much quicker than DRAM → memory access is the bottleneck.
- SRAM (caches): fast, 6 transistors/bit, expensive. DRAM: dense (1 transistor + capacitor), slow, needs refresh.

## 3. Locality
| Type | Meaning | Example |
|---|---|---|
| **Temporal** | recently used → likely used again soon | loop counter, `sum` |
| **Spatial** | nearby addresses → likely used soon | array walk, sequential instructions |
- Caches copy whole **blocks (lines)** (e.g., 64 B) to exploit spatial locality.

## 4. Terminology
| Term | Meaning |
|---|---|
| **Block / line** | unit copied between cache and memory (> 1 word) |
| **Capacity** | # blocks × block size (data only) |
| **Tag** | upper address bits stored with a block to identify which memory block it is |
| **Valid bit** | entry holds real data (cold cache = all invalid) |
| **Dirty bit** | block was written since it was loaded (write-back) |
| **Hit** | data found in the cache |
| **Miss** | not found → fetch the block from the next level, place it, then return data |
| **Hit rate / miss rate** | fraction of hits / misses (miss rate = 1 − hit rate) |
| **Hit time** | time to access the cache, including deciding hit or miss |
| **Miss penalty** | time to bring the block from the lower level |
- Cache "temperature": cold → warming → warm → hot.
- Real example: Apple M1 L1 = 128 KiB, 8-way, 64 B blocks; L2 = 12 MiB, 12-way, 128 B blocks.

## 5. AMAT (Average Memory Access Time)
**AMAT = Hit time + Miss rate × Miss penalty**
- CS61C assumes a miss costs hit time **+** miss penalty (you still pay the lookup).
- Example: hit 1 cycle, miss rate 5%, penalty 200 → AMAT = 1 + 0.05 × 200 = **11 cycles**.

### Multi-level
**AMAT = HT_L1 + MR_L1 × (HT_L2 + MR_L2 × MP_L2)**
- The L1 miss penalty **is** the AMAT of L2.
- **MR_L2 = local miss rate** = misses in L2 / accesses that **reach** L2 (only the hard ones that missed L1 → usually higher than L1's). Global L2 miss rate = MR_L1 × MR_L2.
- Example: L1 hit 1, L1 miss 5%; L2 hit 5, L2 miss 15%; DRAM 200
  - AMAT = 1 + 0.05 × (5 + 0.15 × 200) = 1 + 0.05 × 35 = **2.75 cycles** → ~4× faster than L1-only (11).
- Probability view: 95% of accesses cost 1; 5% × 85% cost 6; 5% × 15% cost 206.

### CPI with memory stalls
- CPI = CPI_base + (memory accesses / instruction) × miss rate × miss penalty
- e.g., CPI_base 1, 1.3 accesses/inst (1 fetch + 0.3 data), 2% miss, 100 cycles → 1 + 1.3 × 0.02 × 100 = **3.6**.

## 6. Four Design Questions
| Question | Answer depends on |
|---|---|
| **Placement**: where can a block go? | fully-associative / direct-mapped / set-associative |
| **Identification**: how do I find it? | tag compare (+ index) |
| **Replacement**: what to evict on a miss? | LRU, FIFO, random (none needed for direct-mapped) |
| **Write policy**: when does a write reach memory? | write-through / write-back |

## 7. Address Breakdown: Tag | Index | Offset
![CS61C_W10_tio|850](HW/Picture/CS61C_W10_tio.png)
| Field | Bits | Purpose |
|---|---|---|
| **Offset** | log₂(block size) | byte within the block |
| **Index** | log₂(# sets) | which set to look in |
| **Tag** | address bits − index − offset | which memory block is stored there |
- **Block address** = tag ++ index (address without the offset).
- Example: 32-bit address, 16 KiB direct-mapped, 16 B blocks → offset 4, 1024 lines → index 10, tag **18**.

## 8. Three Placement Policies
![CS61C_W10_cache_orgs|950](HW/Picture/CS61C_W10_cache_orgs.png)

| | Fully associative | **Direct-mapped** | **N-way set-associative** |
|---|---|---|---|
| Block can go | anywhere | exactly **one** line: block address mod # blocks | any of the **N ways** in one set |
| Index bits | 0 | log₂(# blocks) | log₂(# blocks / N) |
| Tag compares per access | all blocks | 1 | N |
| Replacement policy | needed | not needed | needed (within the set) |
| Conflict misses | none | most | in between |
- Direct-mapped = 1-way; fully associative = M-way (M = total blocks).
- For a fixed size, doubling associativity → halves # sets → **−1 index bit, +1 tag bit**.
- 8-way is common for modern L1 caches.

## 9. Direct-Mapped Walkthrough
12-bit addresses, **16 B cache, 4 B blocks**, write-back → offset 2, index 2, **tag 8**. Cold start.

| Access | Tag | Index | Offset | Result |
|---|---|---|---|---|
| read `0xFE2` | 0xFE | 0 | 2 | miss (invalid) → load block 0xFE0 |
| write `0x61C` | 0x61 | 3 | 0 | miss → load block, write byte, **dirty = 1** |
| read `0x61B` | 0x61 | 2 | 3 | miss → load block 0x618 (same tag, different index) |
| read `0xCAD` | 0xCA | 3 | 1 | miss, tag ≠ 0x61 → **write back dirty block**, load block 0xCAC |

### Ping-pong example (conflict misses)
8-bit addresses, 4 lines, 4 B blocks → tag 4 | index 2 | offset 2

| Addr | Index | Tag | Direct-mapped | 2-way (2 sets, LRU) |
|---|---|---|---|---|
| 0x00 | 0 | 0 | miss | miss (set 0) |
| 0x04 | 1 | 0 | miss | miss (set 1) |
| 0x10 | 0 | 1 | miss, evicts 0x00 | miss (set 0, way 2) |
| 0x00 | 0 | 0 | **miss** (conflict) | **hit** |
| 0x14 | 1 | 1 | miss, evicts 0x04 | miss (set 1, way 2) |
| 0x04 | 1 | 0 | **miss** (conflict) | **hit** |
- Direct-mapped: **0 / 6** hits even though the cache is never full; 2-way: **2 / 6**.
- (For 2-way the split is tag 5 | index 1 | offset 2 → sets computed from bit 2.)

## 10. Set-Associative Walkthrough
Same trace, **32 B, 2-way, 4 B blocks** → 8 blocks, 4 sets → offset 2, index 2, tag 8.
- `0xFE2` set 0 miss; `0x61C` set 3 miss (dirty); `0x61B` set 2 miss; `0xCAD` set 3 → **fills the empty second way**, no eviction, no write-back.
- Each **way** has its own valid bit; an invalid way is always filled first.

## 11. Replacement Policies
| Policy | Idea | Notes |
|---|---|---|
| **LRU** | evict least recently used | best for temporal locality; exact LRU is costly beyond ~4-way |
| **FIFO** | evict oldest inserted | simple |
| **Random** | evict any | cheap; avoids pathological patterns |
| MRU | evict most recently used | valid answer on quizzes, but bad for temporal locality |

## 12. Write Policies
### On a write hit
| Policy | Behavior | Pros / Cons |
|---|---|---|
| **Write-through** | update cache **and** memory | memory always current; lots of traffic (use a write buffer) |
| **Write-back** | update cache only, set **dirty**; write the block to memory on **eviction** | less traffic; eviction slower; harder for coherence |

### On a write miss
| Policy | Behavior | Usually paired with |
|---|---|---|
| **Write-allocate** | load the block, then write it | write-back |
| **No-write-allocate** | write straight to memory | write-through |
- Placement and write policy are independent: any associativity works with either.

## 13. Cache Size Accounting
- Total bits = # lines × (valid + dirty + tag + 8 × block bytes)
- 16 KiB direct-mapped, 16 B blocks, 32-bit address, write-back: 1024 × (1 + 1 + 18 + 128) = **151,552 bits** ≈ 18.5 KiB of SRAM to hold 16 KiB of data.

> 💡 SSD link: the controller DRAM holding the **L2P mapping table** is a cache too — same hit/miss/dirty-writeback trade-offs (and why DRAM-less SSDs use the host's memory via HMB).
