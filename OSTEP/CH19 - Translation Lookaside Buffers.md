# Paging: Faster Translations (TLBs)

> Context: Paging (CH18) needs an extra memory lookup for every reference → too slow. Crux: how to speed up address translation? **TLB (Translation Lookaside Buffer)** — a small **hardware cache of VPN → PFN translations** inside the MMU (a better name would be "address-translation cache"). Most accesses hit the TLB, so paging becomes practical.

## 1. TLB Basic Algorithm (Fig 19.1)
![OSTEP_CH19_tlb_flow|700](Picture/OSTEP_CH19_tlb_flow.png)
```c
VPN = (VirtualAddress & VPN_MASK) >> SHIFT
(Success, TlbEntry) = TLB_Lookup(VPN)
if (Success == True)                        // TLB Hit
    if (CanAccess(TlbEntry.ProtectBits) == True)
        Offset   = VirtualAddress & OFFSET_MASK
        PhysAddr = (TlbEntry.PFN << SHIFT) | Offset
        Register = AccessMemory(PhysAddr)
    else
        RaiseException(PROTECTION_FAULT)
else                                        // TLB Miss
    PTEAddr = PTBR + (VPN * sizeof(PTE))
    PTE = AccessMemory(PTEAddr)
    if (PTE.Valid == False)
        RaiseException(SEGMENTATION_FAULT)
    else if (CanAccess(PTE.ProtectBits) == False)
        RaiseException(PROTECTION_FAULT)
    else
        TLB_Insert(VPN, PTE.PFN, PTE.ProtectBits)
        RetryInstruction()
```
- Miss → walk the page table, insert the translation, **retry** → now a hit. Goal: avoid misses as much as possible.

## 2. Example: Accessing an Array (Fig 19.2)
![OSTEP_CH19_array_tlb|700](Picture/OSTEP_CH19_array_tlb.png)
- 8-bit VA, **16-byte pages** (16 VPNs), 10 ints (4 bytes each) starting at VA **100**: a[0]–a[2] on VPN 06, a[3]–a[6] on VPN 07, a[7]–a[9] on VPN 08.
- Accesses: **miss**, hit, hit, **miss**, hit, hit, hit, **miss**, hit, hit → **70% hit rate**, thanks to **spatial locality**.
- Bigger pages → fewer misses (with 32-byte pages the same array would miss even less; real 4KB pages → a dense array misses about once per page). Running the loop again soon → all hits (**temporal locality**).

> 💡 **Use caching when possible**: one of the most fundamental performance techniques. But caches must be **small to be fast** — a large cache defeats the purpose (physics: speed of light, chip area).

## 3. Who Handles the TLB Miss?
| | Hardware-managed (CISC, e.g., x86) | Software-managed (RISC, e.g., MIPS, SPARC) |
|---|---|---|
| Walks the table | Hardware, via **page-table base register** (x86 **CR3**) | OS **trap handler** (Fig 19.3: hardware just raises `TLB_MISS`) |
| Page-table format | Fixed by hardware (x86 multi-level) | Any structure the OS wants |
| Notes | | Return-from-trap must **retry** the faulting instruction (not resume after it). Avoid **infinite miss chains**: keep the handler in **unmapped** physical memory or use **wired** TLB entries |
- Software-managed: ✅ **flexibility**, ✅ **simplicity** (hardware does little).

> 💡 **RISC vs CISC**: CISC = many powerful instructions (assembly-friendly); RISC = simple, uniform instructions the compiler can optimize. Today both camps borrowed from each other; RISC-style cores run inside x86.

## 4. TLB Contents
```
| VPN | PFN | other bits |
```
- **Fully associative**: a translation can be anywhere; hardware searches **all entries in parallel**. Typical sizes: **32, 64, or 128** entries.
- Other bits: **valid** (≠ PTE valid), **protection**, **ASID**, **dirty**...

> ⚠️ **TLB valid bit ≠ page-table valid bit**. PTE invalid = page not allocated (access → kill the process). TLB invalid = this slot holds no translation (e.g., after a flush at boot or context switch).

## 5. Context Switches
- TLB entries belong to one process; after a switch they're meaningless → VPN 10 of P1 vs VPN 10 of P2 map to different frames.

| Option | How | Cost |
|---|---|---|
| **Flush** | Set all valid bits to 0 on every switch (privileged instruction, or automatic when PTBR changes) | Every switch → a burst of misses |
| **ASID** (Address Space Identifier) | ~8-bit field (like a PID) tags each entry → entries from many processes coexist | OS must set the current ASID register on switch |

| VPN | PFN | valid | prot | ASID |
|---|---|---|---|---|
| 10 | 100 | 1 | rwx | 1 |
| — | — | 0 | — | — |
| 10 | 170 | 1 | rwx | 2 |
- Two processes can **share** a page (two entries, different VPN/ASID, same PFN) — e.g., common code pages.

## 6. Replacement Policy
| Policy | Notes |
|---|---|
| **LRU** | Exploits locality |
| **Random** | Simple; avoids corner cases — a loop over **n + 1** pages with an **n**-entry TLB makes LRU miss **every** access |

## 7. A Real TLB Entry: MIPS R4000 (Fig 19.4)
```
| VPN (19) | G | ASID (8) | PFN (24) | C (3) | D | V |   (+ page mask, unused bits)
```
- 32-bit VA, 4KB pages → 20-bit VPN, but half the space is reserved for the kernel → **19 bits**.
- **24-bit PFN** → up to 2^24 4KB frames = **64GB** physical memory.
- **G** global (shared by all processes → ignore ASID), **ASID** 8 bits (**256** address spaces), **C** coherence (caching), **D** dirty, **V** valid.
- 32 or 64 entries; some **wired** (reserved) for the OS.
- Privileged instructions: `TLBP` (probe), `TLBR` (read), `TLBWI` (write indexed), `TLBWR` (write random).

## 8. Culler's Law: RAM Isn't Always RAM
- Randomly touching many pages can exceed **TLB coverage** (#entries × page size) → lots of misses, so "random access" memory isn't uniform.
- Fix: **larger pages** (DBMSs use huge pages).
- Physically-indexed caches put the TLB on the **critical path** → **virtually-indexed caches** (with their own issues).

> 💡 Measuring TLB size (Fig 19.5): time per access jumps from ~5 ns (≤ 8 pages) to ~20 ns (16+ pages) to ~70 ns (~1024 pages) → a small first-level TLB and a larger (~512) second level.
