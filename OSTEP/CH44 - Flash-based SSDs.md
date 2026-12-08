# Flash-based SSDs

> Context: After HDDs (CH37), the other major persistent device: the **solid-state drive (SSD)** — no moving parts, built from transistors, keeps data without power (unlike DRAM). Technology: **NAND flash**, with odd properties: to write a **page** you must first **erase** a much bigger **block**, and writing too often **wears it out**. Crux: how to build a fast, reliable SSD from flash? → the **FTL** (Flash Translation Layer).

## 1. Storing a Single Bit
| Type | Bits per cell | Notes |
|---|---|---|
| **SLC** (single-level cell) | 1 | Fastest, most durable, most expensive |
| **MLC** (multi-level cell) | 2 | Four charge levels |
| **TLC** (triple-level cell) | 3 | Cheapest per bit, slowest, least durable |
- Bits stored as trapped **charge** in a transistor.

## 2. From Bits to Banks/Planes
![OSTEP_CH44_flash_chip|750](Picture/OSTEP_CH44_flash_chip.png)
| Unit | Size | Role |
|---|---|---|
| **Bank / plane** | Many blocks | Independent units (parallelism) |
| **Block** (erase block) | 128 KB or 256 KB | Unit of **erase** |
| **Page** | 4 KB | Unit of **read** and **program** |

> 💡 **Be careful with terminology**: a flash "block" and "page" are not the disk "block" or VM "page" you know.

## 3. Basic Flash Operations
| Operation | Unit | What it does |
|---|---|---|
| **Read** (a page) | Page | Any page, any time; ~10s of µs; random access is fast |
| **Erase** (a block) | Block | Sets every bit in the block to **1**; destroys its contents → copy out anything you want to keep first; ~ms |
| **Program** (a page) | Page | Changes some 1s to **0s** in an **erased** page; ~100s of µs |
- Page states: **INVALID → (erase block) → ERASED → (program) → VALID**. Re-programming a VALID page requires erasing the **whole block** again.

### A detailed example (4-page block, 8-bit pages)
| | Page 0 | Page 1 | Page 2 | Page 3 |
|---|---|---|---|---|
| Initial | 00011000 VALID | 11001110 VALID | 00000001 VALID | 00111111 VALID |
| Erase block | 11111111 ERASED | 11111111 ERASED | 11111111 ERASED | 11111111 ERASED |
| Program page 0 | 00000011 VALID | 11111111 ERASED | 11111111 ERASED | 11111111 ERASED |
- Overwriting page 0 **wiped pages 1–3** → must copy them elsewhere (or back) first.

### Raw flash performance (Fig 44.2)
| Device | Read (µs) | Program (µs) | Erase (µs) |
|---|---|---|---|
| SLC | 25 | 200–300 | 1500–2000 |
| MLC | 50 | 600–900 | ~3000 |
| TLC | ~75 | ~900–1350 | ~4500 |

## 4. Flash Performance and Reliability
| Problem | Meaning |
|---|---|
| **Wear out** | Each program/erase (P/E) cycle leaves a little extra charge → eventually 0 and 1 can't be distinguished. Rated: **MLC ~10,000**, **SLC ~100,000** P/E cycles (real lifetimes are often longer) |
| **Disturbance** | Reading or programming a page can flip bits in **neighboring** pages (**read disturb**, **program disturb**) → program pages **in order**, low page to high page |

> 💡 **The importance of backwards compatibility**: SSDs present the same **block interface** as HDDs (read/write sectors) so they could drop into existing systems — even though flash works very differently inside.

## 5. From Raw Flash to Flash-Based SSDs
![OSTEP_CH44_ssd_diagram|650](Picture/OSTEP_CH44_ssd_diagram.png)
- SSD = flash chips + volatile memory (SRAM: caching, mapping tables) + **control logic** (flash controller).
- **FTL**: turns logical block reads/writes from the host into physical **read / erase / program** operations.
| FTL goal | How |
|---|---|
| **Performance** | Use many chips **in parallel**; minimize **write amplification** = (bytes written to flash) / (bytes written by the client) |
| **Reliability** | **Wear leveling** (spread P/E cycles evenly); avoid program disturbance (program pages in order within a block) |

## 6. FTL Organization: A Bad Approach — Direct Mapped
- Logical page N → physical page N.
- Every write: **read** the whole block, **erase** it, **program** old + new pages back → huge write amplification, terrible performance.
- Hot logical blocks (e.g., FS metadata) wear out their physical blocks quickly; the client can choose where to wear the device.

## 7. A Log-Structured FTL
- Like LFS (CH43): write each logical block to the **next free page** of the currently-written block; record logical → physical in an in-memory **mapping table**.

![OSTEP_CH44_log_ftl|800](Picture/OSTEP_CH44_log_ftl.png)
| Step | Physical pages | Mapping table |
|---|---|---|
| Erase block 0, then write(100, a1), write(101, a2), write(2000, b1), write(2001, b2) | pages 0–3 = a1, a2, b1, b2 | 100→0, 101→1, 2000→2, 2001→3 |
| Read 100 | Look up table → physical page 0 | |

> 💡 **FTL mapping information persistence**: the table is in volatile memory → the SSD also stores mapping info in the **out-of-band (OOB)** area of each page and takes periodic **checkpoints**, so it can rebuild the table after power loss.

## 8. Garbage Collection
- Overwrite 100 and 101 with c1, c2 → written to pages 4, 5; pages 0, 1 now hold **garbage** (dead versions).
- **GC**: find a block with dead pages, read its **live** pages (b1, b2), write them to the log (pages 6, 7), **erase** the old block → reusable.
- Liveness: each block stores which logical address each page holds; check it against the mapping table.
- Ideal: blocks with **only dead pages** → just erase, no copying.
- **Overprovisioning**: extra hidden capacity → GC can run in the background and spread work.

> 💡 **TRIM**: a newer storage API; the file system tells the device a block was deleted → the FTL can drop it from the map and skip copying it during GC.

## 9. Mapping Table Size
- Page-level map for a **1 TB** SSD, 4 KB pages, 4-byte entries → **1 GB** of mapping memory — too much.

### Block-based mapping
- Map per **block** (like using bigger pages); logical address = chunk number + offset.
- Example: logical 2000–2003 (chunk 500) in physical block 1 → map **500 → 4** (first page of block 1). Writing 2002 (c′) → read the whole chunk, write all 4 pages to a new block (pages 8–11), map **500 → 8**.
- ❌ **Small writes** force copying whole blocks → high write amplification.

### Hybrid mapping
- A few **log blocks** are **page-mapped** (**log table**); the rest is **block-mapped** (**data table**). New writes go to log blocks; lookups check the log table first.
- Periodically **merge** log blocks into data blocks:
| Merge | When | Cost |
|---|---|---|
| **Switch merge** | A log block holds all pages of one logical block, in order → just switch the pointer (e.g., 250 → 0) | Cheapest |
| **Partial merge** | Log block holds only some pages (e.g., 1000, 1001 overwritten) → copy the rest from the old data block | More copying |
| **Full merge** | Pages of a logical block scattered over many log blocks → gather them all | Expensive |

### Page mapping plus caching
- Keep only the **active** part of the page-level map in memory (exploits locality); a miss costs an extra flash read (and possibly a write-back of a dirty entry).

## 10. Wear Leveling
- Spread erase/program load **evenly** across blocks.
- Problem: blocks holding **long-lived data** are never overwritten → never erased → they don't share the load.
- Fix: the FTL periodically **migrates** long-lived data so those blocks can be reused (adds write amplification).

## 11. SSD Performance and Cost (Fig 44.4)
| Device | Random reads (MB/s) | Random writes | Sequential reads | Sequential writes |
|---|---|---|---|---|
| Samsung 840 Pro SSD | 103 | 287 | 421 | 384 |
| Seagate 600 SSD | 84 | 252 | 424 | 374 |
| Intel SSD 335 SSD | 39 | 222 | 344 | 354 |
| Seagate Savvio 15K.3 HDD | 2 | 2 | 223 | 223 |
- Random I/O: SSDs are **tens to hundreds of times** faster than the HDD.
- Random **writes** beat random **reads** on SSDs: the log-structured FTL turns random writes into sequential ones.
- Sequential: the gap is much smaller → file systems should still think about sequential vs random.
- **Cost**: SSDs cost much more per GB (~10× in the book's comparison) → HDDs remain for large, cold data; hybrid setups use both.

## 12. Key SSD Terms
| Term | Meaning |
|---|---|
| Block / page | Erase unit / read-program unit |
| Program, erase | Write to an erased page / reset a whole block to 1s |
| FTL | Maps logical blocks to physical pages; hides flash quirks |
| Write amplification | Extra flash writes per client write |
| GC, TRIM, overprovisioning | Reclaiming dead pages efficiently |
| Wear leveling | Even out P/E cycles |
