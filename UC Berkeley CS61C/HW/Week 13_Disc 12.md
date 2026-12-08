Discussion 12 — OpenMP Review, Virtual Memory · notes: [Week 12](../Week%2012.md), [Week 13](../Week%2013.md), [Week 14](../Week%2014.md)

## 1. OpenMP (same problems as [Disc 11 §4](Week%2012_Disc%2011.md))
- 1.1 manual split by `tid`, stride `N`; 1.2 `#pragma omp parallel for`.
- 1.3 `result ^= …` races; 1.4 fix with `critical` (slow) or **`reduction(^:result)`** (preferred).
- 1.5 80% parallel, 8× → **3.33×**; 1.6 ∞ threads → **5×**; 1.7 serial part bounds the speedup.

## 2. VM True / False
| Statement | Answer | Why |
|---|---|---|
| VM helps protect the system | **True** | page permissions isolate processes |
| Virtual address space is limited by physical memory size | **False** | set by the ISA / OS; physical memory limits only the physical space |
| VPN and PPN must have the same number of bits | **False** | only the **page size** (offset) must match; there can be fewer physical pages |
| A TLB miss means a page fault | **False** | the TLB only caches the page table; a fault = **no valid PTE** |

## 3. Address Breakdown
**Q 3.1 – 3.3:** For each system: VPN / PPN / offset bits, # page-table entries, table size (4 B PTEs).

| System | Offset | VPN | PPN | Entries | Table size |
|---|---|---|---|---|---|
| a) 16 MiB virtual, 1 MiB physical, 1 KiB pages | 10 | 14 | 10 | 2¹⁴ | 2¹⁶ B |
| b) 512 MiB virtual, 32 KiB physical, 512 B pages | 9 | 20 | 6 | 2²⁰ | 2²² B |
| c) 4 GiB virtual, 1 GiB physical, 4 KiB pages | 12 | 20 | 18 | 2²⁰ | 2²² B |
- bits = log₂(size); VPN = log₂(virtual size) − offset; PPN = log₂(physical size) − offset; entries = 2^VPN.

**Q 3.4:** A 2³⁰-byte page table with 4 KiB pages occupies how many pages?
**Ans:** 2³⁰ / 2¹² = **2¹⁸ pages**.

**Q 3.5:** 12-bit VPN, 8-bit PPN, 8-bit offset. Split VA 0x51B38 and PA 0xB1DC.
**Ans:** VA → VPN **0x51B**, offset **0x38**; PA → PPN **0xB1**, offset **0xDC**.

**Q 3.6:** Three benefits of VM?
**Ans:** (1) illusion of a huge memory (DRAM as a cache for disk); (2) no address conflicts between programs (each links/loads as if it owns memory); (3) **protection** between and within processes (e.g., read-only pages).

## 4. Page Table Walk
Same problem as [Disc 13 §1](Week%2014_Disc%2013.md): PTE top bit = valid, next bit = dirty, low 12 bits = PPN; 8-bit offset; PTBR = 0x10000.
- 0x000429 → VPN 4 → PPN 0x7CB → **0x7CB29** (hit)
- 0x00018D → VPN 1 → PPN 0x61C → **0x61C8D** (hit)
- 0x000345 → VPN 3 invalid → **page fault**, map to free PPN 0x42D → **0x42D45**
- PTE of VPN 4 lives at 0x10000 + 4 × 4 = **0x10010**.
- Read-only first 10 physical pages → add a **read-only (write-protect) bit** to the PTE.
