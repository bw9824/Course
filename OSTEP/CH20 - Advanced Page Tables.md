# Paging: Smaller Tables

> Context: TLBs (CH19) fixed paging's **speed**; now its **size**. A linear page table for a 32-bit space with 4KB pages and 4-byte PTEs is **4MB per process**, and most entries are invalid. Crux: how to make page tables smaller? Options: **bigger pages**, **paging + segments**, **multi-level page tables**, **inverted page tables**, **swapping tables to disk**.

## 1. Simple Solution: Bigger Pages
- 16KB pages → 18-bit VPN + 14-bit offset → 2^18 × 4B = **1MB** (4× smaller).
- ❌ **Internal fragmentation**: big pages, mostly unused. Most systems use **4KB** (x86) or **8KB** (SPARCv9) normally.

> 💡 **Multiple page sizes**: MIPS, SPARC, x86-64 support **large pages** (e.g., 2MB). Main benefit: less **TLB pressure** (DBMSs), not smaller tables.

## 2. Hybrid Approach: Paging and Segments (Dennis)
- One page table **per logical segment** (code, heap, stack). Per segment: **base** = physical address of that segment's page table, **bounds** = number of valid pages.
```
32-bit VA = | Seg (2) | VPN (18) | Offset (12) |     00 unused, 01 code, 10 heap, 11 stack
SN           = (VirtualAddress & SEG_MASK) >> SN_SHIFT
VPN          = (VirtualAddress & VPN_MASK) >> VPN_SHIFT
AddressOfPTE = Base[SN] + (VPN * sizeof(PTE))
```
- Fig 20.1/20.2: a 16KB space with 1KB pages has only 4 valid pages out of 16 (code VPN 0 → PFN 10, heap VPN 4 → PFN 23, stack VPN 14 → PFN 28, VPN 15 → PFN 4) → the hybrid stores no entries for the unused middle.
- ❌ Still segmentation: assumes a usage pattern; a big **sparse heap** still wastes table space; page tables of arbitrary size → **external fragmentation** again.

> 💡 **Use hybrids**: combining two good ideas can keep the best of both (cf. Dennis' Multics).

## 3. Multi-Level Page Tables
- Chop the linear page table into **page-sized units**; if an entire page of PTEs is invalid, **don't allocate it** at all.
- **Page directory**: one **PDE** per page of the page table (valid bit + PFN). A PDE is valid if **any** PTE in that page is valid.

![OSTEP_CH20_linear_vs_multilevel|800](Picture/OSTEP_CH20_linear_vs_multilevel.png)
| ✅ Pros | ❌ Cons |
|---|---|
| Space proportional to the address space **actually used** | **Time–space trade-off**: a TLB miss now needs **two** memory loads (PDE + PTE) |
| Each piece fits in one page → easy to allocate (no contiguous region needed); add a page as the table grows | **More complex** lookup (hardware or OS) |
- Used by x86 (CR3 points to the top-level directory).

> 💡 **Understand time–space trade-offs**: faster structures usually take more space, and vice versa.
> 💡 **Be wary of complexity**: hardware/OS designers should use the least complex solution that does the job.

### Detailed Two-Level Example (Fig 20.4/20.5)
- **16KB** address space, **64-byte** pages → 14-bit VA = 8-bit VPN + 6-bit offset.
- Linear table: 256 PTEs × 4B = **1KB** = **16 pages** of 16 PTEs each.
- Program uses VPN **0, 1** (code), **4, 5** (heap), **254, 255** (stack).

![OSTEP_CH20_two_level_split|700](Picture/OSTEP_CH20_two_level_split.png)
```
| PD index (4) | PT index (4) | offset (6) |
PDEAddr = PageDirBase + (PDIndex * sizeof(PDE))
PTEAddr = (PDE.PFN << SHIFT) + (PTIndex * sizeof(PTE))
```
| Page directory | | Page of PT @ PFN 100 | | Page of PT @ PFN 101 | |
|---|---|---|---|---|---|
| PDE 0 | valid, PFN **100** | VPN 0 → PFN 10 (r-x) | VPN 1 → 23 (r-x) | ... | VPN 254 → **PFN 55** (rw-) |
| PDE 1–14 | invalid | VPN 4 → 80 (rw-) | VPN 5 → 59 (rw-) | ... | VPN 255 → **PFN 45** (rw-) |
| PDE 15 | valid, PFN **101** | others invalid | | | |
- Only **3 pages** (1 directory + 2 PT pages) instead of **16**.
- VA **0x3F80** = 11 1111 1000 0000 → PD index **15** → PT index **14** (VPN 254) → **PFN 55** → PA = 55 × 64 + 0 = **0x0DC0**.

### More Than Two Levels
- Goal: **every piece fits within one page** — including the directory.
- 30-bit VA, 512-byte pages, 4B PTEs → **128 PTEs per page** → 21-bit VPN = 7-bit PT index + **14-bit** PD index → directory spans 128 pages → add another level:
```
| PD index 0 (7) | PD index 1 (7) | PT index (7) | offset (9) |
```

### Translation Process (Fig 20.6)
```c
VPN = (VirtualAddress & VPN_MASK) >> SHIFT
(Success, TlbEntry) = TLB_Lookup(VPN)
if (Success == True)    // TLB Hit
    if (CanAccess(TlbEntry.ProtectBits) == True)
        Offset   = VirtualAddress & OFFSET_MASK
        PhysAddr = (TlbEntry.PFN << SHIFT) | Offset
        Register = AccessMemory(PhysAddr)
    else
        RaiseException(PROTECTION_FAULT)
else                    // TLB Miss
    // first, get page directory entry
    PDIndex = (VPN & PD_MASK) >> PD_SHIFT
    PDEAddr = PDBR + (PDIndex * sizeof(PDE))
    PDE     = AccessMemory(PDEAddr)
    if (PDE.Valid == False)
        RaiseException(SEGMENTATION_FAULT)
    else
        // PDE is valid: now fetch PTE from page table
        PTIndex = (VPN & PT_MASK) >> PT_SHIFT
        PTEAddr = (PDE.PFN << SHIFT) + (PTIndex * sizeof(PTE))
        PTE     = AccessMemory(PTEAddr)
        if (PTE.Valid == False)
            RaiseException(SEGMENTATION_FAULT)
        else if (CanAccess(PTE.ProtectBits) == False)
            RaiseException(PROTECTION_FAULT)
        else
            TLB_Insert(VPN, PTE.PFN, PTE.ProtectBits)
            RetryInstruction()
```

## 4. Inverted Page Tables
- **One table for the whole system**: one entry per **physical frame** → which process + which VPN uses it.
- Lookup needs a search → use a **hash table** (PowerPC).

## 5. Swapping Page Tables to Disk
- Some systems (VAX/VMS) put page tables in **kernel virtual memory** → under memory pressure parts of them can be **swapped** out (CH21–23).

> 💡 Page tables are just **data structures** — choose by environment: memory-constrained → small tables; plenty of memory and TLB-miss-heavy workloads → bigger, faster tables. Software-managed TLBs open the whole design space to the OS.
