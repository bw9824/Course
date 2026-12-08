# Redundant Arrays of Inexpensive Disks (RAIDs)

> Context: One disk (CH37) can be too **slow**, too **small**, and not **reliable** enough. **RAID** (Patterson, Gibson, Katz, 1988) uses multiple disks together to build a faster, bigger, more reliable disk. Crux: how to make a large, fast, reliable storage system — and what are the trade-offs?

## 1. Interface and RAID Internals
- To the file system, a RAID looks like **one big disk** — a linear array of blocks.
- A **logical** I/O → the RAID computes which physical disk(s) to access → issues one or more **physical** I/Os.
- A hardware RAID is a specialized computer: a microcontroller running firmware, DRAM to buffer blocks, sometimes **NVRAM** for safe buffering, maybe parity logic.

> 💡 **Transparency enables deployment**: because RAID looks exactly like a disk, it can replace one without changing any software.

## 2. Fault Model
- **Fail-stop**: a disk is either **working** (all blocks readable/writable) or **failed** (permanently lost), and failure is **easily detected**.
- (Silent corruption, latent sector errors → CH45.)

## 3. How to Evaluate a RAID
| Axis | Question |
|---|---|
| **Capacity** | With N disks of B blocks each, how much is usable? |
| **Reliability** | How many disk failures can it tolerate? |
| **Performance** | Throughput for workloads; single-request latency |
- Workloads: **sequential** (big contiguous) with single-disk bandwidth **S** MB/s; **random** (small, scattered) with **R** MB/s.
- Example disk: sequential 10MB transfer, random 10KB transfer, 7 ms avg seek, 3 ms avg rotation, 50 MB/s transfer:
```
S = 10 MB / (7 ms + 3 ms + 200 ms)  = 10 MB / 210 ms    ≈ 47.62 MB/s
R = 10 KB / (7 ms + 3 ms + 0.195 ms) = 10 KB / 10.195 ms ≈ 0.981 MB/s
→ S / R ≈ 50
```

![OSTEP_CH38_raid_layouts|800](Picture/OSTEP_CH38_raid_layouts.png)

## 4. RAID Level 0: Striping
| Disk 0 | Disk 1 | Disk 2 | Disk 3 |
|---|---|---|---|
| 0 | 1 | 2 | 3 |
| 4 | 5 | 6 | 7 |
| 8 | 9 | 10 | 11 |
| 12 | 13 | 14 | 15 |
- Blocks spread **round-robin**; each row is a **stripe** (Fig 38.1). No redundancy.
- Mapping: `Disk = A % number_of_disks`, `Offset = A / number_of_disks` (block 14, 4 disks → disk 2, offset 3).
- **Chunk size** (Fig 38.2: chunk = 2 blocks = 8KB, stripe = 32KB):
  - Small chunks → one file spread over many disks → more **intra-file parallelism**, but more positioning time.
  - Big chunks → less parallelism per file, less positioning time.
- Capacity **N·B** (best); reliability: **any** disk failure → data loss (worst).
- Performance: sequential **N·S**, random **N·R** (best); latency = one disk's latency.

## 5. RAID Level 1: Mirroring
| Disk 0 | Disk 1 | Disk 2 | Disk 3 |
|---|---|---|---|
| 0 | 0 | 1 | 1 |
| 2 | 2 | 3 | 3 |
| 4 | 4 | 5 | 5 |
| 6 | 6 | 7 | 7 |
- Each block kept **twice**; mirrored pairs then striped (**RAID-10**; RAID-01 = mirror of two stripes) (Fig 38.3).
- Read from **either** copy; write must update **both** (in parallel).
- Capacity **N·B/2**; tolerates **1** failure for sure, up to **N/2** with luck (one per pair).
- Sequential write: **(N/2)·S** (each logical write = 2 physical writes). Sequential read: also **(N/2)·S** — each disk receives a request for every other block and its head still has to rotate past the skipped blocks.
- Random read: **N·R** (best — spread reads over all disks); random write: **(N/2)·R**.

> 💡 **The RAID consistent-update problem**: a crash between writing the two copies leaves them **inconsistent**. Fix: a **write-ahead log** (often in battery-backed **NVRAM**) recording what the RAID is about to do; replay after a crash.

## 6. RAID Level 4: Saving Space with Parity
| Disk 0 | Disk 1 | Disk 2 | Disk 3 | Disk 4 |
|---|---|---|---|---|
| 0 | 1 | 2 | 3 | **P0** |
| 4 | 5 | 6 | 7 | **P1** |
| 8 | 9 | 10 | 11 | **P2** |
| 12 | 13 | 14 | 15 | **P3** |
- Parity = **XOR** of all data blocks in the stripe → the number of 1s in each bit position (including parity) is **even**.
| C0 | C1 | C2 | C3 | P |
|---|---|---|---|---|
| 0 | 0 | 1 | 1 | XOR(0,0,1,1) = **0** |
| 0 | 1 | 0 | 0 | XOR(0,1,0,0) = **1** |
- **Recover** a lost block: XOR the surviving data blocks and the parity.
- **Full-stripe write** (Fig 38.5): compute parity, write all N blocks in parallel → sequential writes **(N−1)·S**.
- **Small (random) writes** — update one block:
  - **Additive parity**: read all other data blocks in the stripe, XOR with the new block → write data + parity.
  - **Subtractive parity**: read old data + old parity, then
  ```
  P_new = (C_old ⊕ C_new) ⊕ P_old          (Eq 38.1)
  ```
  → 2 reads + 2 writes.
- ❌ **Small-write problem** (Fig 38.6): writes to blocks 4 and 13 are on different disks but **both** must update the parity disk → it serializes all writes → random write throughput = **R/2**, no matter how many disks.
- Capacity **(N−1)·B**; tolerates **1** failure. Random read **(N−1)·R**. Write latency **2T** (read then write, reads/writes in parallel).

## 7. RAID Level 5: Rotating Parity
| Disk 0 | Disk 1 | Disk 2 | Disk 3 | Disk 4 |
|---|---|---|---|---|
| 0 | 1 | 2 | 3 | **P0** |
| 5 | 6 | 7 | **P1** | 4 |
| 10 | 11 | **P2** | 8 | 9 |
| 15 | **P3** | 12 | 13 | 14 |
| **P4** | 16 | 17 | 18 | 19 |
- Parity **rotates** across disks (Fig 38.7) → removes the parity-disk bottleneck.
- Random reads: **N·R** (all disks hold data). Random writes: each small write = 4 I/Os, spread over all disks → **(N/4)·R**.
- Same capacity and reliability as RAID-4; mostly replaces it in practice.

## 8. RAID Comparison: A Summary (Fig 38.8)
| | RAID-0 | RAID-1 | RAID-4 | RAID-5 |
|---|---|---|---|---|
| Capacity | N·B | (N·B)/2 | (N−1)·B | (N−1)·B |
| Reliability | 0 | 1 (for sure), N/2 (if lucky) | 1 | 1 |
| Sequential read | N·S | (N/2)·S | (N−1)·S | (N−1)·S |
| Sequential write | N·S | (N/2)·S | (N−1)·S | (N−1)·S |
| Random read | N·R | N·R | (N−1)·R | N·R |
| Random write | N·R | (N/2)·R | **½·R** | **(N/4)·R** |
| Read latency | T | T | T | T |
| Write latency | T | T | 2T | 2T |
| Choose when | Performance only, reliability doesn't matter | Random I/O performance + reliability | — | Capacity + reliability, mostly large/sequential I/O |

## 9. Other Interesting RAID Issues
- Other levels: **RAID-2/3** (bit/byte striping), **RAID-6** (tolerates **2** failures).
- **Hot spare**: a standby disk to rebuild onto immediately after a failure.
- Performance **during** failure and **rebuild**; realistic faults (**latent sector errors**, block corruption — CH45).
- **Software RAID**: cheaper, but the consistent-update problem is harder.

## 10. Summary
- RAID turns many disks into one big, faster, more reliable disk; levels trade **capacity**, **reliability** and **performance** (especially small random writes).
