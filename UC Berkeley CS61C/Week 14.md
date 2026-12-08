# Virtual Memory II: Page Tables, TLB, Full Memory Hierarchy; Course Summary
Lec 37 (Virtual Memory II) · Lec 38–39 (Guest Lectures) · Lec 40 (Summary, What's Next?) · HW 10 · Final Mon 12/14
Practice: [Disc 12](HW/Week%2013_Disc%2012.md) · [Disc 13](HW/Week%2014_Disc%2013.md)

## 1. Page Table Design
- **Page table base register** holds the **physical** start address of the running process's table: `satp` in RISC-V (formerly `sptbr`), CR3 on x86. Context switch = change this register.
- CS61C assumes a **single-level** table: one entry per virtual page.

| VM policy | Choice | Why |
|---|---|---|
| Placement | **fully associative** (any page → any frame, OS decides) | misses (disk) are extremely expensive |
| Identification | look up VPN in the page table | |
| Replacement | approximate **LRU** (hardware use/reference bits that the OS clears and reads) | |
| Write | always **write-back** (dirty bit) | disk writes are slow |

### Page table size
- 32-bit VA, **16 KiB pages**, 4 B PTEs → offset 14 bits, VPN 18 bits → 2¹⁸ × 4 B = **1 MiB per process** = 64 pages of page table, even before any data page is loaded.
- 32-bit VA, 4 KiB pages → 2²⁰ × 4 B = **4 MiB per process**. Too big for any cache → the table lives in **memory**.
- Shrinking it (not tested in CS61C): **multi-level** tables (RISC-V Sv32 = 10 + 10 + 12 bits, only allocate the second level where needed; Sv39 = 3 levels), or **inverted** tables (one entry per physical page, hashed by VPN + PID). Details: [OSTEP CH20](../OSTEP/CH20%20-%20Advanced%20Page%20Tables.md).

## 2. Translation Example
32-bit VA, 4 KiB pages, VA = **`0x0040_3A10`**
- Offset = `0xA10` (low 12 bits), VPN = `0x00403`
- Page table: VPN `0x00403` → PPN `0x1F2` (valid, writable)
- PA = `0x1F2 << 12 | 0xA10` = **`0x001F_2A10`**

## 3. The Problem: Every Access Needs Two Memory Accesses
- Each load/store (and instruction fetch!) = **translate** (read the PTE from memory) + **access the data**.
- Fix: cache the translations → **TLB**.

## 4. TLB (Translation Lookaside Buffer)
- Small cache of recent **VPN → PPN** translations, close to the CPU, separate from the data caches.

| Property | Typical |
|---|---|
| Entries | **32 – 128** |
| Organization | **fully associative** (CS61C assumption; some are set-associative) |
| Replacement | **FIFO or random** (the Disc 13 problems use **LRU**) |
| One per | **core** (page table: one per **process**) |
| **TLB reach** | # entries × page size (64 × 4 KiB = 256 KiB) |
- Context switch: **flush** the whole TLB (simple, but misses after every switch), or tag entries with a **process ID / ASID** and compare PID + VPN.
- Same idea from the OS side: [OSTEP CH19](../OSTEP/CH19%20-%20Translation%20Lookaside%20Buffers.md).

![CS61C_W14_translation|900](HW/Picture/CS61C_W14_translation.png)

| Case | What happens | Cost (rough) |
|---|---|---|
| **TLB hit** | PPN straight from the TLB, no page-table access | ~1 cycle |
| **TLB miss, page in DRAM** | **page table walk** (read PTE from memory); PTE valid → insert into TLB (evict one), retry | ~100 cycles |
| **Page fault** (PTE invalid) | exception → OS picks a frame (evict + write back if dirty), reads the page from disk/SSD, updates the PTE (and may run another process meanwhile), then the TLB is filled and the instruction **retries** | ~millions of cycles (CS61C toy number ~1000) |
- A TLB hit implies the PTE is valid → the page is in DRAM.
- Write to a read-only page → **protection fault** (segfault).

## 5. Putting It All Together
![CS61C_W14_access_flow|850](HW/Picture/CS61C_W14_access_flow.png)
```
VA ─► TLB ─hit─────────────► PA ─► L1 ─hit─► data
       │ miss                        │ miss
       ▼                             ▼
  page table walk ─valid─► fill TLB  L2 / L3 / DRAM
       │ invalid
       ▼
  page fault → OS loads page from disk → update PTE → retry
```

### Caches + VM
| Cache type | Index / tag from | Issue |
|---|---|---|
| Physically indexed, physically tagged (PIPT) | PA | TLB lookup is on the critical path |
| Virtually indexed, virtually tagged (VIVT) | VA | aliasing; flush on context switch |
| **Virtually indexed, physically tagged (VIPT)** | index from the **page offset** bits | ✅ TLB and cache lookup in **parallel**; needs cache size / associativity ≤ page size |

### Effective access time
- EAT ≈ TLB hit rate × (TLB + mem) + TLB miss rate × (TLB + page walk + mem)
- 99% hits, TLB 1 ns, memory 100 ns, single-level walk (1 access): 0.99 × 101 + 0.01 × 201 = **102 ns** — the TLB hides almost all of the translation cost.

> 💡 Many MCUs (and SSD controller firmware) have no MMU, only an **MPU** (protection regions, no translation); firmware runs on flat physical addresses.

## 6. Lec 38–39 Guest Lectures
- Kathy Yelick — "Saving the World with Computing"; Dave Patterson — "Shaping AI + Life Lessons" (RISC/RISC-V co-creator). Not tested.

## 7. Course Summary: the Six Great Ideas Revisited
| Great idea | Where we used it |
|---|---|
| Abstraction | C → RISC-V → machine code → datapath → gates ([Week 2](Week%202.md)–[Week 8](Week%208.md)) |
| Moore's Law (ending) | power wall → multicore and SIMD ([Week 11](Week%2011.md)) |
| Locality / memory hierarchy | caches, TLB, VM ([Week 10](Week%2010.md), [Week 13](Week%2013.md), this week) |
| Parallelism | pipelining, SIMD, threads, coherence ([Week 9](Week%209.md), [Week 11](Week%2011.md)–[Week 13](Week%2013.md)) |
| Performance measurement | Iron Law, AMAT, Amdahl |
| Dependability via redundancy | [Extra - IO and Dependability](Extra%20-%20IO%20and%20Dependability.md) |

## 8. What's Next (for me)
| Next | Why |
|---|---|
| UC Berkeley CS152 / 252A (next architecture course) | OoO, branch prediction, coherence in depth |
| Rebuild Project 3 CPU in SystemVerilog, 5-stage + forwarding + hazard unit | digital design resume |
| Self-checking testbench vs Spike / Venus traces, then UVM | design verification resume |
| MIT 6.S081 (already in progress) | OS side of VM, traps, locking |
