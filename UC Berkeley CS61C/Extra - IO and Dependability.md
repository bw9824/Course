# Extra: I/O and Dependability
Not a Fa26 lecture (earlier semesters covered it). Kept for Great Idea #6 and because it maps directly onto SSD firmware.

- The CPU must talk to devices (keyboard, network, SSD) that are **much slower** and **asynchronous**: polling, interrupts, DMA.
- **Dependability via redundancy**: parity, ECC, RAID.
- OS view: [OSTEP CH36](../OSTEP/CH36%20-%20IO%20Devices.md), [OSTEP CH38](../OSTEP/CH38%20-%20RAID.md), [OSTEP CH44](../OSTEP/CH44%20-%20Flash-based%20SSDs.md), [OSTEP CH45](../OSTEP/CH45%20-%20Data%20Integrity%20and%20Protection.md). xv6: [6.S081 LEC09](../MIT%206.S081/LEC09%20-%20Interrupts.md).

## 1. Talking to Devices
| Method | How | Used by |
|---|---|---|
| Special I/O instructions | `in` / `out` (x86 ports) | legacy x86 |
| **Memory-mapped I/O (MMIO)** | device registers appear at memory addresses; normal `lw` / `sw` | RISC-V, ARM, PCIe BARs |
- Device registers: **control** (what to do), **status** (ready? error?), **data**.
- Must be **uncached** and accessed with `volatile` in C.
```c
#define UART_STATUS (*(volatile uint32_t *)0x10000005)
#define UART_DATA   (*(volatile uint32_t *)0x10000000)
while (!(UART_STATUS & TX_READY)) ;   // polling
UART_DATA = c;
```

## 2. Polling vs Interrupts vs DMA
| | Polling | Interrupts | DMA |
|---|---|---|---|
| Idea | CPU loops checking status | device signals CPU when ready | device/DMA engine moves data to memory itself |
| CPU cost | wastes cycles when device is slow | context-save overhead per event | CPU only sets up + handles completion |
| Best for | very fast or very frequent events (e.g., NVMe polling at high IOPS) | infrequent, unpredictable events | bulk data (disk, network) |
- Polling cost example: polling 30×/s at 400 cycles each on 1 GHz CPU → 0.0012% (fine for a mouse); polling a 16 MB/s disk with 16-B transfers → 1M polls/s → 40% CPU (bad) → use DMA.

### Interrupt handling (RISC-V)
1. Device raises interrupt → CPU finishes current instruction.
2. Save PC in `mepc`/`sepc`, cause in `mcause`/`scause`, jump to `mtvec`/`stvec`.
3. Handler saves registers, services device, `mret`/`sret`.
- Exceptions (sync, caused by an instruction: page fault, illegal inst) vs interrupts (async, external).

### DMA flow
1. CPU writes source/dest/length to DMA engine (MMIO).
2. DMA transfers data between device and memory.
3. DMA raises **interrupt** on completion.
- Issues: cache coherence with DMA (flush/invalidate or coherent DMA), uses physical addresses (IOMMU).

> 💡 This is exactly the SSD path: host writes NVMe **submission queue** entry + rings **doorbell** (MMIO) → controller DMAs data (PCIe) → posts **completion queue** entry → MSI-X interrupt.

## 3. Dependability Metrics
| Metric | Meaning |
|---|---|
| **MTTF** | mean time to failure |
| **MTTR** | mean time to repair |
| MTBF | MTTF + MTTR |
| **Availability** | MTTF / (MTTF + MTTR) |
| AFR | annualized failure rate ≈ (8760 h / MTTF) |
- "Five nines" (99.999%) ≈ 5 minutes downtime / year.
- 1000 disks, MTTF 1,000,000 h each → ~8.76 failures / year.

## 4. Error Detection and Correction
### Parity
- 1 extra bit so total # of 1s is even. Detects **any single-bit (odd #) error**, corrects nothing.

### Hamming Code (SEC)
- Parity bits at positions **1, 2, 4, 8, …** (powers of 2); each covers positions whose index has that bit set.
- On read, recompute parities → the **syndrome** (binary) = position of the flipped bit.
- **Hamming distance** = # bits that differ between two codewords.
| Min distance | Capability |
|---|---|
| 2 | detect 1 error (parity) |
| 3 | correct 1 error (SEC) |
| 4 | correct 1, detect 2 (**SEC-DED**, typical DRAM ECC: 72 bits for 64 data) |

### Example: Hamming(7,4), data 1011
- Positions: p1 p2 d1 p4 d2 d3 d4 → d = 1, 0, 1, 1
- p1 covers 1,3,5,7: p1 ⊕ 1 ⊕ 0 ⊕ 1 = 0 → p1 = 0
- p2 covers 2,3,6,7: p2 ⊕ 1 ⊕ 1 ⊕ 1 = 0 → p2 = 1
- p4 covers 4,5,6,7: p4 ⊕ 0 ⊕ 1 ⊕ 1 = 0 → p4 = 0
- Codeword: **0 1 1 0 0 1 1**

## 5. RAID
| Level | Idea | Overhead | Survives |
|---|---|---|---|
| RAID 0 | striping | none | nothing (faster only) |
| RAID 1 | mirroring | 100% | 1 disk |
| RAID 4 | striping + dedicated parity disk | 1/N | 1 disk; parity disk is a write bottleneck |
| **RAID 5** | striping + **rotated** parity | 1/N | 1 disk; small writes = 4 I/Os (read old data + old parity, write both) |
| RAID 6 | two parities | 2/N | 2 disks |
- Parity = XOR of the data blocks in the stripe; any one lost block = XOR of the others.

> 💡 SSD link: NAND uses **BCH → LDPC** ECC (much stronger than Hamming), plus die-level **RAID-like parity (RAIN / XOR)** across dies — same principles, bigger codes.
