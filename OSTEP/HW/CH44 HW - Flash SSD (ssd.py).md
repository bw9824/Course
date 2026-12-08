# CH44 HW – Flash-based SSDs (`ssd.py`)

> **Context.** Homework for CH44 (Flash SSDs). `ssd.py` simulates **7 flash blocks × 10 pages** behind three FTLs: `-T ideal` (overwrite in place, no erase cost), `-T direct` (direct mapping: rewrite = read the block, erase it, program it back), `-T log` (page-mapped log-structured FTL with garbage collection).
> - Page states: `i` invalid/never erased, `E` erased, `v` valid. `Live +` = the mapping still points to that page.
> - Default costs: **erase 1000 µs, program (write) 40 µs, read 10 µs**.
> - Flags: `-n` commands, `-s` seed, `-P` op mix, `-r` read-failure %, `-K 80/20` skew, `-k` skew start, `-G`/`-g` GC high/low watermarks, `-E`/`-W`/`-R` timings, `-C` commands, `-q` quiz commands, `-F` flash state, `-J` GC, `-S` stats, `-c` answers.

## Problem 1
**Q:** `-T log -s 1 -n 10 -q`: from the flash states, which operations happened?

**Ans:** Each state change reveals the operation:
- A new page turns `v` with a `+` → **write**.
- A `+` disappears with no new page → **trim**.
- Nothing changes → **read**.
```
cmd 0:: write(12, u)   cmd 1:: write(32, M)   cmd 2:: read(32) -> M
cmd 3:: write(38, 0)   cmd 4:: write(36, e)   cmd 5:: trim(36)
cmd 6:: read(32) -> M  cmd 7:: trim(32)       cmd 8:: read(12) -> u   cmd 9:: read(12) -> u
FTL 12:0 38:2 | Block 0 State vvvvEEEEEE | Data uM0e | Live + . + .
```
The **first write erases block 0** (state `EEEEEEEEEE`), then pages are programmed **in order** 0, 1, 2, 3, regardless of the logical address. After the trims, only pages 0 (lpn 12) and 2 (lpn 38) are live.

## Problem 2
**Q:** `-T log -s 2 -n 10 -C`: predict the flash state after each command. Check with `-F`.

**Ans:** Rules:
- **write** → program the next erased page at the log head and update the FTL entry. The old page (if any) stays `v` but loses its `+`.
- **trim** → remove the FTL entry.
- **read** → look up the FTL. The log head moves to the next block (erasing it) only when the current block is full.

## Problem 3
**Q:** Add `-r 20`. What changes?

**Ans:** 20% of reads go to addresses that were **never written**, and they fail:
```
cmd 2:: read(41) -> fail: uninitialized read
cmd 6:: read(27) -> fail: uninitialized read
```
The FTL has no mapping for them, so the SSD returns an error instead of data.

## Problem 4
**Q:** Estimate the time for `-T log -s 1 -n 10`. Check with `-S`. Vary `-E`, `-W`, `-R`.

**Ans:** 1 erase + 4 programs + 4 reads (the failed and trimmed ones don't touch flash):
```
1 × 1000 + 4 × 40 + 4 × 10 = 1200 µs      (-S: Erase 1000, Write 160, Read 40, Total 1200)
```
| Change | Total |
|---|---|
| `-E 100` | 300 (100 + 160 + 40) |
| `-W 400` | 2640 (1000 + 1600 + 40) |
| `-R 100` | 1560 (1000 + 160 + 400) |
With these few ops the **erase dominates**.

## Problem 5
**Q:** Compare `-T direct` with `-T log`. How much better is log-structured?

**Ans:**
| FTL | Erase | Write | Read | **Total** |
|---|---|---|---|---|
| ideal | 0 | 160 | 40 | 200 |
| log | 1000 | 160 | 40 | **1200** |
| direct | **4000** | 280 | 70 | **4350** |
Direct mapping must **erase the whole block for every write** (and read and re-program the other live pages in it), so here it does 4 erases instead of 1. Log is **3.6× faster** even on 10 ops, and the gap grows with more writes.

## Problem 6
**Q:** `-T log -n 1000` with the default GC watermark (`-G 10`). What happens?

**Ans:** The GC only starts when **all 70 pages** are in use, which is too late, because it then has no free block to copy live pages into. The device fills up:
```
cmd 129:: write(48, v) -> failure: device full
Write count 520 (450 failed)   Read count 374 (209 failed)   Trim 106 (67 failed)
```
After ~130 commands, **every write fails** (and reads of never-written data fail too).

## Problem 7
**Q:** Enable GC with lower watermarks (`-G N -g M`). Which values work?

**Ans:**
| `-g` / `-G` | Result | Physical writes | Total time |
|---|---|---|---|
| 8 / 10, 5 / 8 | **fails** (device full: 450 failed writes) | 520 | 11,450 |
| **4 / 6** | works (0 failures) | 1,737 | 261,390 |
| 2 / 4 | works | 4,582 | 688,640 |
| 1 / 2 | works | 4,672 | 702,140 |
- The high watermark must leave **at least one free block in reserve**, so the GC has somewhere to copy live pages (over-provisioning).
- Too low a watermark makes GC run all the time, copying the same live pages over and over → **2.7× slower** (4/6 vs 1/2).

## Problem 8
**Q:** `-T log -n 1000 -C -J`: how much extra work does GC cause? Compare with ideal and direct.

**Ans:** (`-g 4 -G 6`)

| FTL | Physical writes | Physical reads | Erases | Total time |
|---|---|---|---|---|
| ideal | 520 | 374 | 0 | 24,540 |
| **log** | **1,737** (1,217 GC copies) | 1,591 (1,217 GC reads) | 176 | 261,390 |
| direct | 4,724 | many | 520 | 759,440 |
- Log FTL **write amplification** = 1737 / 520 ≈ **3.3×**. That's still ~3× faster than direct (whose write amplification is ≈ 9×, plus an erase per write).
- `-J` shows GC picking the block with the fewest live pages, copying its live pages to the log head and then erasing it.

## Problem 9
**Q:** Add skew `-K 80/20` (80% of ops to 20% of the addresses). Look at `-T direct`, then the effect on `-T log`. Then try `-k 100`.

**Ans:**
![OSTEP_HW_CH44_ssd|750](../Picture/OSTEP_HW_CH44_ssd.png)

| Setup | Total erases | Erases per block | Physical writes | Total time |
|---|---|---|---|---|
| direct, uniform | 520 | 117 104 98 110 91 0 0 | 4,724 | 759,440 |
| direct, `-K 80/20` | 520 | **442** 20 23 15 20 0 0 | 4,735 | 760,130 |
| log, uniform | 176 | 25 27 27 25 23 23 26 | 1,737 | 261,390 |
| log, `-K 80/20` | **65** | 10 10 9 9 9 9 9 | **625** | **94,850** |
| log, `-K 80/20 -k 100` | 80 | 12 12 12 12 11 10 11 | 767 | 116,820 |
- **direct + skew**: the hot logical pages map to the **same physical block**, which gets 442 of 520 erases → it **wears out early**. No wear leveling.
- **log + skew**: writes always go to the log head, so erases are spread evenly (natural wear leveling). It's also **faster**: hot pages get overwritten quickly, so victim blocks are mostly dead and GC has little to copy (625 vs 1737 writes).
- `-k 100` starts the skew after 100 uniform ops. The early cold data stays live and must be copied by GC, so it costs a bit more (767 writes). Cold data mixed into blocks with hot data is what makes GC expensive.
