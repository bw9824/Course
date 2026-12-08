# Beyond Physical Memory: Mechanisms

> Context: So far every address space fit in physical memory. Now relax that: support **many** processes, each with a **large** address space. Add a level to the memory hierarchy — **swap space** on a slower, bigger device (HDD/SSD). Crux: how can the OS use a big, slow device to transparently provide the illusion of a large virtual address space? (No more manual **overlays** by programmers.)

## 1. Swap Space
- Disk space reserved for moving **pages** in and out of memory (page-sized units). The OS remembers each swapped page's **disk address**.

![OSTEP_CH21_swap_space|750](Picture/OSTEP_CH21_swap_space.png)
- Fig 21.1: 4-frame memory, 8-block swap. Proc 0, 1, 2 are partly in memory and partly on disk; **Proc 3 is fully swapped out**; block 1 is free.
- Code pages can also be re-loaded from the **program binary** on disk instead of swap.

> 💡 **Storage technologies**: the backing device is usually an HDD, today often an SSD (CH37, CH44). Either is far slower than DRAM.

## 2. The Present Bit
- On a TLB miss, hardware walks the page table and checks the PTE's **present bit**:
| Present | Meaning |
|---|---|
| 1 | Page is in physical memory → proceed |
| 0 | Page is on disk → **page fault** |

> 💡 "Page fault" is a slight misnomer: accessing a non-present but **valid** page is legal — the OS just has to bring it in. (Some people also call illegal accesses "page faults".)

## 3. The Page Fault
- Handled by the **OS** even on systems with hardware-managed TLBs:
  - Disk I/O is slow anyway → software overhead is negligible.
  - Hardware would have to understand swap space and disk I/O.
- The PTE bits normally holding the PFN can store the page's **disk address**.
- The OS issues the disk read; the faulting process is **Blocked** → another process runs (**overlap**).
- I/O done → update the PTE (present = 1, PFN = new frame) → **retry** the instruction → TLB miss → TLB hit.

## 4. What If Memory Is Full?
- Must first **page out** one or more pages → the **page-replacement policy** decides which (CH22).
- A poor choice can make a program run **10,000–100,000×** slower (disk-like speeds).

## 5. Page Fault Control Flow
![OSTEP_CH21_page_fault_flow|800](Picture/OSTEP_CH21_page_fault_flow.png)

### Hardware (Fig 21.2)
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
    PTEAddr = PTBR + (VPN * sizeof(PTE))
    PTE = AccessMemory(PTEAddr)
    if (PTE.Valid == False)
        RaiseException(SEGMENTATION_FAULT)
    else
        if (CanAccess(PTE.ProtectBits) == False)
            RaiseException(PROTECTION_FAULT)
        else if (PTE.Present == True)
            // assuming hardware-managed TLB
            TLB_Insert(VPN, PTE.PFN, PTE.ProtectBits)
            RetryInstruction()
        else if (PTE.Present == False)
            RaiseException(PAGE_FAULT)
```
### OS page-fault handler (Fig 21.3)
```c
PFN = FindFreePhysicalPage()
if (PFN == -1)              // no free page found
    PFN = EvictPage()       // run replacement algorithm
DiskRead(PTE.DiskAddr, PFN) // sleep (waiting for I/O)
PTE.present = True          // update page table with present
PTE.PFN     = PFN           // bit and translation (PFN)
RetryInstruction()          // retry instruction
```

| Case on TLB miss | Valid | Present | Result |
|---|---|---|---|
| In memory | 1 | 1 | Hardware (or OS) fills the TLB, retry |
| Swapped out | 1 | 0 | **Page fault** → OS reads page from disk |
| Bad address | 0 | – | **Segfault** → OS kills the process |

## 6. When Replacements Really Occur
- The OS doesn't wait until memory is completely full; it keeps a little memory **free**.

![OSTEP_CH21_watermarks|550](Picture/OSTEP_CH21_watermarks.png)
- **High watermark (HW)** and **low watermark (LW)**: when free pages < LW, a background thread — the **swap daemon** / **page daemon** — evicts pages until HW pages are free, then sleeps.
- Evicting many at once lets the OS **cluster** writes to swap → fewer seeks, better disk efficiency.
- Page-fault handler with no free pages: wake the daemon and wait for it.

> 💡 **Do work in the background**: batching, clustering and using idle time (also used for buffered file writes) improves efficiency.
