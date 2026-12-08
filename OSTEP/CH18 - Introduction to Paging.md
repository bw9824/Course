# Paging: Introduction

> Context: Segmentation (CH16) chops memory into **variable-sized** pieces → external fragmentation. Paging chops it into **fixed-sized** pieces. Crux: how to virtualize memory with pages so as to avoid segmentation's problems — and what are the new costs?

## 1. Terms
| Term | Meaning |
|---|---|
| **Page** | Fixed-size unit of the **virtual** address space |
| **Page frame** | Fixed-size slot of **physical** memory (holds one page) |
| **Page table** | **Per-process** structure mapping **virtual page → physical frame** |
| **VPN / offset** | Virtual page number / position within the page |
| **PFN (PPN)** | Physical frame number |
- ✅ **Flexibility**: no assumptions about how heap/stack grow or are used.
- ✅ **Simple free-space management**: keep a free list of pages, grab any N.
- ❌ Can be **slow** (extra memory access) and **big** (page table size).

## 2. A Simple Example
![OSTEP_CH18_paging_example|750](Picture/OSTEP_CH18_paging_example.png)
- 64-byte address space, **16-byte pages** → 4 virtual pages (Fig 18.1); 128-byte physical memory → 8 frames, frame 0 reserved for the OS (Fig 18.2).
- Page table: **VP0 → PF3, VP1 → PF7, VP2 → PF5, VP3 → PF2**; frames 1, 4, 6 free.

### Address translation (Fig 18.3)
```
6-bit VA = | VPN (2) | offset (4) |       (64 = 2^6, 16-byte pages → 4-bit offset)

movl 21, %eax
VA 21 = 01 0101 → VPN 1, offset 5
VPN 1 → PFN 7 (111)
PA = 111 0101 = 117
```
- Only the **VPN is translated**; the **offset stays the same**.

## 3. Where Are Page Tables Stored?
- They can be **huge**: 32-bit address space, 4KB pages → 20-bit VPN + 12-bit offset → 2^20 PTEs × 4 bytes = **4MB per process**; 100 processes → **400MB**.
- So they live **in memory** (Fig 18.4: in kernel physical memory) — later even in OS virtual memory, possibly swapped to disk.

## 4. What's Actually in the Page Table?
- Simplest: a **linear page table** — an array indexed by VPN; each entry is a **PTE (page table entry)**.

| PTE bit | Meaning |
|---|---|
| **Valid** | Is this translation valid? Unused space (between heap and stack) is invalid → needs **no frame** → supports sparse address spaces. Access → trap |
| **Protection** | Read / write / execute allowed? |
| **Present** | In physical memory or **swapped** out to disk (CH21)? |
| **Dirty** | Modified since it was brought into memory? |
| **Reference / Accessed** | Accessed recently? (used for page replacement) |

![OSTEP_CH18_x86_pte|750](Picture/OSTEP_CH18_x86_pte.png)

> 💡 **Why no valid bit on x86?** x86 has only the **present** bit (P). If P = 0, the OS uses extra structures to decide whether the page is swapped out or truly invalid.

## 5. Paging: Also Too Slow (Fig 18.6)
```c
// Extract the VPN from the virtual address
VPN = (VirtualAddress & VPN_MASK) >> SHIFT
// Form the address of the page-table entry (PTE)
PTEAddr = PTBR + (VPN * sizeof(PTE))           // PTBR = page-table base register
// Fetch the PTE
PTE = AccessMemory(PTEAddr)
// Check if process can access the page
if (PTE.Valid == False)
    RaiseException(SEGMENTATION_FAULT)
else if (CanAccess(PTE.ProtectBits) == False)
    RaiseException(PROTECTION_FAULT)
else
    // Access is OK: form physical address and fetch it
    offset   = VirtualAddress & OFFSET_MASK
    PhysAddr = (PTE.PFN << PFN_SHIFT) | offset
    Register = AccessMemory(PhysAddr)
```
- **Every** memory reference needs **one extra memory access** to fetch the PTE → roughly **2× slower** (or worse).

## 6. A Memory Trace (Fig 18.7)
```c
int array[1000];
...
for (i = 0; i < 1000; i++)
    array[i] = 0;
```
```asm
1024 movl $0x0,(%edi,%eax,4)   ; array[i] = 0  (edi = base of array, eax = i)
1028 incl %eax                 ; i++
1032 cmpl $0x03e8,%eax         ; i < 1000 ?
1036 jne  0x1024               ; loop
```
- 64KB address space, 1KB pages, page table at physical **1024**.
- Code at VA 1024 → **VPN 1 → PFN 4**; array (4000 bytes at VA 40000) → **VPN 39–42 → PFN 7–10**.
- Per loop iteration: 4 instruction fetches + 1 store = 5 accesses, **each** needing a PTE read → **10 memory accesses**.

## 7. Summary
| ✅ | ❌ |
|---|---|
| No external fragmentation | Extra memory access per reference → **TLB** (CH19) |
| Supports sparse address spaces | Big page tables → **smaller tables** (CH20) |
