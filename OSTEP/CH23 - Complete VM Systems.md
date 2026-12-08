# Complete Virtual Memory Systems

> Context: CH13–CH22 built the pieces (page tables, TLBs, swapping, replacement). This chapter shows how they fit together in two real systems: **VAX/VMS** (1970s, clean design) and **Linux** (modern). Many "modern" ideas — **demand zeroing**, **copy-on-write** — date back to VMS. Crux: how to build a complete VM system?

## 1. VAX/VMS: Memory Management Hardware
- VAX-11: 32-bit VA, **512-byte** pages (tiny!) → **23-bit VPN + 9-bit offset**.
- The upper **2 bits** of the VPN pick the segment → a **hybrid of paging and segmentation** (CH20).

![OSTEP_CH23_address_spaces|800](Picture/OSTEP_CH23_address_spaces.png)
| Region | Range | Contents |
|---|---|---|
| **P0** (user) | 0 – 2^30 | User code, heap (grows toward higher addresses) |
| **P1** (user) | 2^30 – 2^31 | User stack (grows toward lower addresses) |
| **S** (system) | 2^31 – 2^32 | OS code, data, trap tables — **shared** by all processes; half of S unused |
- Small pages → huge linear page tables. VMS reduces the pressure:
  1. Per-segment base/bounds → no table entries for the space between heap and stack.
  2. User page tables (P0, P1) live in **kernel virtual memory** (S) → can be **swapped** out under pressure. Translating a user address may then need a lookup in the system page table first (TLB hides most of it).
- VAX PTE: valid bit, 4-bit **protection**, **modify (dirty)** bit, 5 bits for the OS, PFN — but **no reference bit**!

> 💡 **The curse of generality**: an OS that must run on many machine variants (VMS on everything from cheap to expensive VAXes) must work well everywhere — hard.

### A Real Address Space
- **Page 0 is invalid** → a **null-pointer dereference** traps (segfault) instead of silently reading memory.
- The **kernel is mapped into every address space** (protected from user mode): the OS can easily read user pointers (e.g., `write()` buffers), and switching processes doesn't change the kernel mappings.

> 💡 **Why null-pointer accesses cause segfaults**: `int *p = NULL; *p = 10;` → VPN 0 → PTE marked invalid → OS gets the trap → kills the process.

### Page Replacement: Segmented FIFO
- Each process has a max number of pages in memory: its **resident set size (RSS)**; its pages are kept in a FIFO list. When a process exceeds its RSS, its first-in page is evicted.
- Evicted pages go to one of two **global second-chance lists**: **clean-page free list** or **dirty-page list**.
- If a process faults on a page still on one of these lists → **reclaim** it with no disk I/O → behaves close to LRU.
- **Clustering**: group many dirty pages into one big write to swap.

> 💡 **Emulating reference bits**: mark pages inaccessible; on access the OS gets a trap → records "used" → restores protection (Babaoglu & Joy, BSD on VAX).

### Other Neat Tricks — Be Lazy
| Trick | Meaning |
|---|---|
| **Demand zeroing** | On heap growth, just mark the page inaccessible in the page table; zero a physical page only on the **first access** (security: must not leak another process's data) |
| **Copy-on-write (COW)** | To copy a page between address spaces, map it **read-only** in both; only on a **write** does the OS make a real copy. Makes `fork()` + `exec()` cheap; also used for shared libraries |

> 💡 **Be lazy**: postponing work can make it cheaper, or avoid it entirely (the page may never be touched).

## 2. The Linux Virtual Memory System
### The Linux Address Space (32-bit x86)
- Split at **0xC0000000**: user 0x00000000–0xBFFFFFFF (3/4), kernel the top 1GB (same in every process).
| Kernel memory | Allocator | Properties |
|---|---|---|
| **Kernel logical** | `kmalloc` | Direct map: VA 0xC0000000 → PA 0. **Contiguous** physically → good for **DMA**; can't be swapped |
| **Kernel virtual** | `vmalloc` | Not necessarily contiguous physically; for large buffers; lets 32-bit Linux address > ~1GB of RAM |

### Page Table Structure (x86-64)
- Hardware-managed, **multi-level**: **4 levels** (5 on newer CPUs).
```
64-bit VA: | unused (16) | P1 (9) | P2 (9) | P3 (9) | P4 (9) | offset (12) |
```
- Only the bottom **48 bits** are used today; P1 indexes the top-level page directory.

### Large Page Support
- x86: **2MB** and **1GB** huge pages → fewer TLB misses, shorter TLB-miss path, faster allocation.
- First explicit (`mmap()` / `shmget()` flags), now **transparent huge pages** (THP, usually 2MB) allocated automatically.
- ❌ Costs: internal fragmentation, slow swapping (swap amplification).

> 💡 **Consider incrementalism**: Linux added huge pages step by step — first explicit, then transparent — rather than all at once.

### The Page Cache
- **Unified** cache in memory for: **memory-mapped files**, file data + metadata from the disk, and **anonymous** memory (heap, stack — backed by swap).
- Dirty data written back by background threads (**pdflush**) after a time or when too much is dirty.
- Replacement: **2Q**:

![OSTEP_CH23_2q|650](Picture/OSTEP_CH23_2q.png)
- First access → **inactive list**; accessed again → **active list** (about **2/3** of the cache). Evict from the inactive list.
- Defeats the **cyclic large-file scan** that ruins plain LRU (scanning a huge file only fills the inactive list).
- Lists are managed with a clock-like approximation of LRU.

> 💡 **The ubiquity of memory-mapping**: `mmap()` maps files into the address space; `pmap` shows a process's mappings (code, heap, stack, libraries, anonymous regions).

### Security and Buffer Overflows
| Attack / defense | Idea |
|---|---|
| **Buffer overflow** | Overflow a stack buffer to inject code and overwrite the return address |
| **NX bit** (no-execute) | Mark stack/heap pages non-executable → injected code can't run |
| **ROP** (return-oriented programming) | Chain short existing code sequences (**gadgets**) ending in `ret` |
| **ASLR** | Randomize where code, stack, heap are placed → gadgets/addresses hard to guess; **KASLR** for the kernel |
| **Meltdown / Spectre** (2018) | **Speculative execution** leaks memory (incl. kernel memory) through cache side channels |
| **KPTI** (kernel page-table isolation) | Keep most kernel memory **unmapped** in user page tables → switch page tables on kernel entry; costs performance |

## 3. Summary
- VMS: small pages + segmented FIFO + lazy tricks; Linux: multi-level tables, huge pages, unified page cache with 2Q, plus security defenses. Same ideas, adapted to different hardware and workloads.
