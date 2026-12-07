# U14 - Caches I: Direct-Mapped

## Big Picture
- **Processor–memory gap**: CPU got fast much quicker than DRAM → memory access is the bottleneck.
- **Cache** = small, fast SRAM holding copies of recently used memory → exploit **locality**.
- Same idea at every level: registers → L1 → L2 → L3 → DRAM → SSD/disk. TLB is a cache of translations ([[CH19 - Translation Lookaside Buffers]]).

---

## 1. Locality
| Type | Meaning | Example |
|---|---|---|
| **Temporal** | Recently accessed → likely accessed again soon | loop counter, `sum` |
| **Spatial** | Nearby addresses → likely accessed soon | array traversal, sequential code |
- Caches move whole **blocks (lines)** (e.g., 64 B) to exploit spatial locality.

## 2. Memory Hierarchy
| Level | Size (typ.) | Latency (typ.) | Tech |
|---|---|---|---|
| Registers | < 1 KB | < 1 cycle | flip-flops |
| L1 | 32–64 KB | ~4 cycles | SRAM |
| L2 | 256 KB–2 MB | ~12 cycles | SRAM |
| L3 | MBs–100s of MB | ~40 cycles | SRAM |
| DRAM | GBs | ~100 ns | DRAM |
| SSD | TBs | ~10–100 µs | NAND flash |

## 3. Address Breakdown: T / I / O
```
| Tag | Index | Offset |
```
| Field | Bits | Purpose |
|---|---|---|
| **Offset** | log2(block size) | byte within the block |
| **Index** | log2(# of lines / sets) | which line (set) to look in |
| **Tag** | remaining | which memory block is actually stored there |

**Example**: 32-bit address, 16 KiB direct-mapped cache, 16 B blocks
- Offset = log2(16) = **4**
- Lines = 16 KiB / 16 B = 1024 → Index = **10**
- Tag = 32 − 10 − 4 = **18**

## 4. Direct-Mapped Cache
- Each memory block maps to **exactly one** line: `index = (addr / block_size) mod #lines`.
- Each line stores: **Valid** bit, **Tag**, **Data block** (+ **Dirty** bit if write-back).
- Lookup:
1. Use index to pick the line.
2. **Hit** if `Valid && stored_tag == addr_tag` → return data[offset].
3. Else **miss** → fetch block from next level, replace the line.

### Trace Example
8-bit address, 4 lines, 4 B blocks → Offset = 2, Index = 2, Tag = 4

| Addr | Binary (T \| I \| O) | Index | Tag | Result | Why |
|---|---|---|---|---|---|
| 0x00 | 0000 \| 00 \| 00 | 0 | 0 | Miss | compulsory |
| 0x04 | 0000 \| 01 \| 00 | 1 | 0 | Miss | compulsory |
| 0x10 | 0001 \| 00 \| 00 | 0 | 1 | Miss | compulsory, evicts tag 0 |
| 0x00 | 0000 \| 00 \| 00 | 0 | 0 | Miss | **conflict** |
| 0x14 | 0001 \| 01 \| 00 | 1 | 1 | Miss | compulsory, evicts tag 0 |
| 0x04 | 0000 \| 01 \| 00 | 1 | 0 | Miss | **conflict** |
- **0 / 6 hits** — the cache is only ¼ full, but 0x00 and 0x10 fight over line 0 (ping-pong). Same trace with 2-way set-associative → [[U15 - Caches II Associativity and Performance]].

## 5. Writes
### On a write hit
| Policy | Behavior | Pros / Cons |
|---|---|---|
| **Write-through** | Write cache **and** memory | Simple, memory always up to date; lots of traffic (use a write buffer) |
| **Write-back** | Write cache only; set **dirty** bit; write to memory on eviction | Less traffic; eviction is slower; coherence harder |

### On a write miss
| Policy | Behavior | Usually paired with |
|---|---|---|
| **Write-allocate** | Fetch block into cache, then write | Write-back |
| **No-write-allocate** | Write straight to memory | Write-through |

## 6. Cache Size Accounting
- Total bits = #lines × (1 valid + 1 dirty + tag bits + 8 × block bytes)
- Example above (write-back): 1024 × (1 + 1 + 18 + 128) = 1024 × 148 = **151,552 bits** ≈ 18.5 KiB of SRAM for 16 KiB of data.

> 💡 SSD link: the controller's DRAM holding the **L2P mapping table** is a cache too — same hit/miss/eviction/dirty-writeback trade-offs (and why DRAM-less SSDs use HMB).
