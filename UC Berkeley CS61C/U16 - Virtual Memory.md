# U16 - Virtual Memory

## Big Picture
- Each process sees its **own** large, contiguous address space; the OS + hardware map it onto physical memory.
- Gives: **isolation / protection**, more memory than DRAM (swap to disk), easier loading/sharing.
- Hardware view here; OS view in OSTEP: [[CH15 - Address Translation]], [[CH18 - Introduction to Paging]], [[CH19 - Translation Lookaside Buffers]], [[CH20 - Advanced Page Tables]], [[CH21 - Swapping Mechanisms]]. xv6: [[LEC04 - Page Tables]], [[LEC08 - Page Faults]].

---

## 1. Paging Basics
- Memory split into fixed-size **pages** (typ. **4 KiB**). Virtual page → physical page (frame).
```
Virtual address:   | VPN | page offset |
                      │         │ (unchanged)
                  page table    │
                      ▼         ▼
Physical address:  | PPN | page offset |
```
- 32-bit VA, 4 KiB pages → offset 12 bits, **VPN 20 bits**.

## 2. Page Table Entry (PTE)
| Field | Meaning |
|---|---|
| Valid | page is in physical memory |
| PPN | physical page number |
| R / W / X | permissions |
| User | accessible in user mode |
| Dirty | written since loaded (write back to disk on eviction) |
| Accessed / Ref | for replacement (clock algorithm) |
- Page table lives in **memory**; **page table base register** (`satp` in RISC-V, CR3 in x86) points to it.

## 3. Page Table Size Problem
- Single-level, 32-bit, 4 KiB pages, 4 B PTE → 2^20 × 4 B = **4 MiB per process** (mostly empty).
- **Multi-level page table** (RISC-V **Sv32**): 10-bit L1 index + 10-bit L2 index + 12-bit offset.
```
| VPN[1] (10) | VPN[0] (10) | offset (12) |
satp → L1 table[VPN[1]] → L2 table[VPN[0]] → PPN
```
- Only allocate L2 tables for used regions. RV64 **Sv39** = 3 levels (9+9+9+12).

## 4. TLB
- Every load/store would need extra memory accesses for the page walk → **TLB** caches VPN → PPN.
- Typically small (32–128 entries), fully/highly associative; hit rate > 99%.
- On miss: **page table walk** (hardware in RISC-V/x86).
- Context switch: flush TLB or tag entries with **ASID**.

## 5. Full Access Flow
```
VA ─► TLB ─hit─► PA ─► cache ─hit─► data
       │ miss               │ miss
       ▼                    ▼
  page table walk      next level / DRAM
       │ PTE invalid
       ▼
  PAGE FAULT → OS: find frame (evict if needed, write dirty page),
               read page from disk, update PTE, restart instruction
```
- Page fault cost ≈ **millions of cycles** (disk) → handled by software (OS), must be rare.
- Protection violation (e.g., write to read-only) → also an exception → segfault.

## 6. Caches + VM Interaction
| Cache type | Indexed by | Issue |
|---|---|---|
| Physically indexed, physically tagged (PIPT) | PA | TLB on critical path |
| Virtually indexed, virtually tagged (VIVT) | VA | aliasing, flush on context switch |
| **Virtually indexed, physically tagged (VIPT)** | index from page offset | ✅ TLB and cache lookup in **parallel**; requires cache size / associativity ≤ page size |

## 7. Example
32-bit VA, 4 KiB pages, VA = **0x0040_3A10**
- Offset = 0xA10, VPN = 0x00403
- Page table: VPN 0x00403 → PPN 0x1F2 (valid, RW)
- PA = 0x1F2 << 12 | 0xA10 = **0x001F_2A10**

## 8. Effective Access Time with VM
- EAT = TLB hit rate × (TLB time + mem) + TLB miss rate × (TLB time + page-walk accesses + mem)
- e.g., 99% hits, 1 ns TLB, 100 ns mem, 2-level walk: 0.99 × 101 + 0.01 × (1 + 200 + 100) = 99.99 + 3.01 ≈ **103 ns**

> 💡 Many embedded MCUs have no MMU — only an **MPU** (protection regions, no translation). SSD controllers often use flat physical addressing for firmware.
