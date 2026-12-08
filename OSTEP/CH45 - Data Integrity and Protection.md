# Data Integrity and Protection

> Context: RAID (CH38) assumed **fail-stop** disks. Real disks also fail **partially**: a few blocks become unreadable, or worse, return **wrong data silently**. Crux: how should a storage system ensure that the data it returns is the data that was written? Tools: **redundancy**, **checksums**, **physical IDs**, **scrubbing**.

## 1. Disk Failure Modes
| Model | Meaning |
|---|---|
| **Fail-stop** | The whole disk works or fails completely (and you know it) |
| **Fail-partial** | Disk works, but some blocks are inaccessible (**LSE**) or hold wrong contents (**corruption**) |

| Fault | Cause | Detected by the disk? |
|---|---|---|
| **LSE (Latent Sector Error)** | Damaged sector (head crash, cosmic rays flipping bits); in-disk **ECC** can't fix it | **Yes** — the read returns an error |
| **Block corruption** | Buggy firmware, misdirected write, faulty bus transfer | **No** — **silent**: wrong data returned as if fine |

### Frequency (Fig 45.1: 1.5M+ drives over ~3 years)
| | Cheap (SATA) | Costly (SCSI/FC) |
|---|---|---|
| LSEs | **9.40%** of drives | **1.40%** |
| Corruption | **0.50%** | **0.05%** |
- Findings: costly drives are better but not immune; errors increase with **age** and **disk size**; LSEs and corruption show **spatial** and **temporal locality** (errors cluster); a disk with one error is likely to get more; **scrubbing** finds most of them.

## 2. Handling Latent Sector Errors
- Easy to detect (the disk reports an error) → just use **redundancy**: read the mirror copy (RAID-1), or reconstruct from parity (RAID-4/5).
- Danger: a **full-disk failure** + an **LSE** during **reconstruction** → data loss on RAID-4/5. Fix: extra redundancy, e.g., NetApp **RAID-DP** (two parity disks ≈ RAID-6).

## 3. Detecting Corruption: The Checksum
- **Checksum**: a small summary (e.g., 4–8 bytes) computed over a chunk of data (e.g., a 4KB block); stored, then recomputed and compared on read.
| Function | How | Strength / cost |
|---|---|---|
| **XOR** | XOR each 4-byte chunk together | Cheap. Misses errors where **two bits in the same position** of different chunks both flip |
| **Addition** | 2's-complement sum of chunks, ignore overflow | Fast. Misses **shifted** data |
| **Fletcher** | `s1 = (s1 + d_i) mod 255; s2 = (s2 + s1) mod 255` → checksum = s1, s2 | Detects all single-bit, double-bit, and many burst errors; almost as strong as CRC |
| **CRC** | Treat the block as a huge binary number, divide by an agreed k, keep the **remainder** | Efficient bit-level hardware/software implementations; used in networking |

### XOR example (16-byte block)
```
365e c4cd ba14 8a92 ecef 2c3a 40be f666   (hex)
→ XOR the four 4-byte columns → checksum 0x201b9403
```
- **Collision**: two different blocks with the **same** checksum — unavoidable (summary is smaller than the data); aim to make likely errors detectable.

### Checksum layout
![OSTEP_CH45_checksum_layout|750](Picture/OSTEP_CH45_checksum_layout.png)
| Layout | Pros / cons |
|---|---|
| **520-byte sectors** (512 data + 8 checksum, drive formatted) | Data and checksum written together |
| **Packed checksum sector** (n checksums in one sector, then n data blocks) | Works on any disk; overwriting one block = read + write the checksum sector + write the block (1 read + 2 writes instead of 1 write) |

## 4. Using Checksums
1. Read block D and its **stored** checksum **Cs(D)**.
2. **Compute** Cc(D) over the data just read.
3. Cs(D) == Cc(D) → data is (very likely) fine. Mismatch → **corruption**: use a redundant copy if one exists; otherwise return an error.

## 5. A New Problem: Misdirected Writes
- The disk/controller writes **correct data** to the **wrong location** (wrong block, or wrong disk in an array) → checksum of that block still matches.
- Fix: a **physical identifier (physical ID)** stored with the checksum — **disk number + block offset**. On read, check that the ID matches where the block was supposed to be.
```
Disk 1: | C[D0] disk=1 block=0 | D0 | C[D1] disk=1 block=1 | D1 | ...
Disk 0: | C[D0] disk=0 block=0 | D0 | ...
```

## 6. One Last Problem: Lost Writes
- The device reports a write **completed**, but it never reached the media → the old block (with its old, **valid** checksum and correct physical ID) remains.
| Fix | Cost |
|---|---|
| **Write verify / read-after-write** | Read the block back after every write → **doubles** I/O |
| Checksum stored **elsewhere** (e.g., in the inode / parent pointer — **ZFS**) | A lost write leaves the old block, whose checksum no longer matches the stored one |

## 7. Scrubbing
- Checksums are checked only when data is **read**; rarely-read data could rot unnoticed (and its redundancy too).
- **Disk scrubbing**: periodically read **every** block and verify its checksum (e.g., nightly or weekly), repairing from redundancy.

## 8. Overheads of Checksumming
| Overhead | Size |
|---|---|
| **Space** on disk | 8-byte checksum per 4KB block ≈ **0.19%** |
| **Space** in memory | Small, often discarded after the check |
| **Time** (CPU) | Compute on every read and write → combine copying and checksumming into one pass |
| **Time** (I/O) | Separately-stored checksums need extra I/Os; scrubbing → schedule it off-peak |

> 💡 **There's no free lunch (TNSTAAFL)**: stronger protection always costs time or space — choose the level the system needs.

## 9. Summary
| Problem | Detection | Recovery |
|---|---|---|
| LSE | Disk returns an error | Redundancy (mirror / parity) |
| Silent corruption | **Checksum** mismatch | Redundancy |
| Misdirected write | **Physical ID** mismatch | Redundancy |
| Lost write | Read-after-write, or checksum kept in the parent | Redundancy |
| Rarely-read data | **Scrubbing** | Redundancy |
