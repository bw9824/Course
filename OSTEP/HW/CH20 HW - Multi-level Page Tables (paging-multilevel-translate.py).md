# CH20 HW – Smaller Tables: Multi-level Paging (`paging-multilevel-translate.py`)

> **Context.** Homework for CH20 (Paging: Smaller Tables). `paging-multilevel-translate.py` simulates a **two-level page table**. Parameters: **32-byte pages**, a **32 KB** virtual address space (15-bit VA), and **4 KB** physical memory (128 pages, 12-bit PA). VA layout = `PDE index (5) | PTE index (5) | offset (5)`. Each PDE/PTE is 1 byte: `valid (1) | PFN (7)`. The page directory lives in the page given by the **PDBR**. Flags: `-s` seed, `-c` answers.

## Problem 1
**Q:** A linear page table needs one register to locate it. How many registers do you need for a two-level page table? A three-level one?

**Ans:** **Still one** in both cases. The hardware only needs the **PDBR** (page directory base register, e.g., x86 CR3) to find the top-level table. Every lower level is found by following the **PFN stored in the entry above it**, so adding levels adds memory references, not registers.

## Problem 2
**Q:** Translate the VAs for seeds 0, 1 and 2 and check with `-c`. How many memory references does each lookup take?

**Ans:** Worked example (seed 0, PDBR = page 108), **VA 0x611c** = `11000 01000 11100`:
1. PDE index = 24 → read page 108, byte 24 = **0xa1** → valid, PFN 0x21 = 33.
2. PTE index = 8 → read page 33, byte 8 = **0xb5** → valid, PFN 0x35 = 53.
3. offset 0x1c → PA = 53 × 32 + 28 = **0x6bc** → value **0x08**.

![OSTEP_HW_CH20_walk|750](../Picture/OSTEP_HW_CH20_walk.png)

| Seed 0 VA | Result | Seed 1 VA | Result | Seed 2 VA | Result |
|---|---|---|---|---|---|
| 0x611c | PA 0x6bc → 0x08 | 0x6c74 | PA 0xc34 → 0x06 | 0x7570 | PTE fault |
| 0x3da8 | PTE fault | 0x6b22 | PA 0x8e2 → 0x1a | 0x7268 | PA 0xca8 → 0x16 |
| 0x17f5 | PA 0x9d5 → 0x1c | 0x03df | PA 0x0bf → 0x0f | 0x1f9f | PTE fault |
| 0x7f6c | PTE fault | 0x69dc | PTE fault | 0x0325 | PA 0xba5 → 0x0b |
| 0x0bad | PTE fault | 0x317a | PA 0x6ba → 0x1e | 0x64c4 | PTE fault |
| 0x6d60 | PTE fault | 0x4546 | PTE fault | 0x0cdf | PA 0x2ff → 0x00 |
| 0x2a5b | PTE fault | 0x2c03 | PA 0xae3 → 0x16 | 0x2906 | **PDE fault** |
| 0x4c5e | PTE fault | 0x7fd7 | PTE fault | 0x7a36 | PA 0xcd6 → 0x09 |
| 0x2592 | PA 0x7b2 → 0x1b | 0x390e | **PDE fault** | 0x21e1 | **PDE fault** |
| 0x3e99 | PA 0x959 → 0x1e | 0x748b | PTE fault | 0x5149 | PA 0x029 → 0x1b |

Memory references per access (with no TLB):

| Outcome | References |
|---|---|
| Valid translation | **3**: PDE + PTE + the data itself |
| PTE not valid | 2: PDE + PTE, then fault |
| PDE not valid | 1: PDE, then fault |

## Problem 3
**Q:** How will page-table memory references behave in the CPU cache? Mostly hits or misses?

**Ans:** **Mostly hits** for typical programs:
- The **page directory** is a single page that every translation touches, so it stays hot in the cache.
- Programs have **locality**: consecutive accesses usually fall in the same or nearby pages. Their PTEs sit next to each other in the same page-table page (often the same cache line).
- In practice most lookups are caught by the **TLB** before any page-table access happens.

Misses happen when a program jumps randomly across a huge, sparse address space (each access needs a different page-table page), or when page-table pages get evicted by the program's own data. That is the worst case: up to 2 extra **DRAM** accesses per memory reference.
