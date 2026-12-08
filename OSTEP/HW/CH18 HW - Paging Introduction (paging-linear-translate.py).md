# CH18 HW – Paging: Introduction (`paging-linear-translate.py`)

> **Context.** Homework for CH18 (Paging: Introduction). `paging-linear-translate.py` builds a **linear page table** and asks you to translate VAs. Flags: `-P` page size, `-a` address-space size, `-p` physical memory size, `-u` percent of pages that are valid, `-v` print VPN numbers, `-n` number of VAs, `-s` seed, `-c` answers. PTE format: top bit = valid, low bits = PFN. Translation: `VPN = VA / P`, `offset = VA % P`, `PA = PFN × P + offset`.

## Problem 1
**Q:** How does the linear page table size change as the address space grows? (`-P 1k -a 1m/2m/4m -p 512m -v -n 0`)

**Ans:** Number of entries = address space / page size, so the table grows **linearly with the address space**.

| `-a` | Entries |
|---|---|
| 1m | 1024 |
| 2m | 2048 |
| 4m | 4096 |

## Problem 2
**Q:** How does it change as the page size grows? (`-P 1k/2k/4k -a 1m -p 512m -v -n 0`) Why not just use big pages?

**Ans:** The table **shrinks inversely** with the page size:

| `-P` | Entries |
|---|---|
| 1k | 1024 |
| 2k | 512 |
| 4k | 256 |
- Why not huge pages everywhere? **Internal fragmentation**: a process that uses a few bytes of a page still gets the whole page. Large pages also waste memory when the address space is sparse, and they are coarse for swapping and protection.

## Problem 3
**Q:** Vary the percentage of valid pages with `-u 0/25/50/75/100` (`-P 1k -a 16k -p 32k -v`). What happens as more pages are allocated?

**Ans:** More valid PTEs → more VAs translate successfully instead of faulting:

| `-u` | Valid PTEs (of 16) | Valid VAs (of 5) |
|---|---|---|
| 0 | 0 | 0 |
| 25 | 6 | 1 |
| 50 | 9 | 3 |
| 75 | 16 | 5 |
| 100 | 16 | 5 |
Example with `-u 50`:
```
VA 0x3385 (13189) → VPN 12, PTE valid → PA 0x3f85 (16261)
VA 0x231d (8989)  → VPN 8  → Invalid (VPN 8 not valid)
VA 0x00e6 (230)   → VPN 0  → PA 0x60e6 (24806)
VA 0x2e0f (11791) → VPN 11 → Invalid
VA 0x1986 (6534)  → VPN 6  → PA 0x7586 (30086)
```
- Working by hand: VA 0x3385 with 1 KB pages → VPN = 0x3385 >> 10 = 12, offset = 0x385. PTE[12] holds PFN 0xf → PA = 0xf << 10 | 0x385 = 0x3f85.

## Problem 4
**Q:** Try `-P 8 -a 32 -p 1024 -v -s 1`, `-P 8k -a 32k -p 1m -v -s 2`, `-P 1m -a 256m -p 512m -v -s 3`. Which are unrealistic and why?

**Ans:**
| Args | Entries | Why it's unrealistic |
|---|---|---|
| `-P 8 -a 32 -p 1024` | 4 | **8-byte pages**: a 4-byte PTE per 8 bytes of data = 50% overhead, and a 32-byte address space is far too small |
| `-P 8k -a 32k -p 1m` | 4 | Only 4 pages in the whole address space. Plausible page size, but toy-sized |
| `-P 1m -a 256m -p 512m` | 256 | **1 MB pages** → heavy internal fragmentation. The address space is half of physical memory, so only one or two such processes fit |
- Realistic systems: 4 KB pages (2 MB/1 GB huge pages as an option), 32/48-bit address spaces, and physical memory much bigger than any one process uses.

## Problem 5
**Q:** Find the parameter combinations where the program stops working.

**Ans:**
| Input | Result |
|---|---|
| `-a 64k -p 32k` (address space > physical memory) | `Error: physical memory size must be GREATER than address space size (for this simulation)` |
| `-a 1000` (not a multiple of the page size) | `Error: address space must be a multiple of the pagesize` |
| `-P 3k -a 16k` | same error (16k is not a multiple of 3k) |
| `-P 32k -a 16k` (page > address space) | same error |
| `-P 0` | crashes with `ZeroDivisionError` |
- Real OSes have no "address space < physical memory" rule. That is exactly what swapping (CH21) is for. The simulator only enforces it to keep things simple.
