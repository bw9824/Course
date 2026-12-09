# Week 9 – Lab 07: Pseudo Random Number Generator across Three Clock Domains (PRGN_TOP)

> **Context.** The CDC lab (Lecture 07). The computation is trivial (Xorshift32); the work is moving a seed from clk1 to clk2 with a **handshake synchronizer** and 256 results from clk2 to clk3 with an **async FIFO**, and getting **Jasper CDC** to report zero violations. TAs rate it ★★.
> Sources: 2023 Fall Lab07 spec + Jasper CDC note. Other semesters: CDC on a matrix multiply (2024 Spring) and on a convolution (2024 Fall).

---

## 1. The assignment

![NYCU_ICLAB_Lab07_prng|850](../HW/Picture/NYCU_ICLAB_Lab07_prng.png)

### 1.1 Rules
| Item | Requirement |
|---|---|
| Files | `PRGN_TOP.v` (given, don't change), `DESIGN_module.v` (`CLK_1/2/3_MODULE`), `Handshake_syn.v`, `FIFO_syn.v` |
| Given | `NDFF_syn`, `NDFF_BUS_syn`, `PULSE_syn`; dual-port SRAM `DUAL_64X32X1BM1` (64 words × 32 bits) for the FIFO; `PRGN_TOP.sdc` with async clock groups |
| Clocks | clk1 14.1 ns, clk2 3.9 ns, clk3 20.7 ns (RTL also demoed at 4.1 / 67.3 / 99.9 ns) |
| Compute | Xorshift **only in CLK_2_MODULE** |
| Output | 256 values, `out_valid` high 256 cycles (needn't be continuous); `rand_num` = 0 when `out_valid` = 0 |
| Latency | < 2000 clk3 cycles, from `in_valid` ↓ to the **last** `out_valid` ↓ (includes output) |
| Checks | DC MET, **PrimeTime MET** (`./02_run_pt`), no latch, no gate-sim violation, JG < 1 h with empty `violation.csv` |
| Grading | Function 70 % + JasperGold 25 % + **Latency × Area²** 5 % |

### 1.2 Xorshift32
```
x ^= x << 13;   x ^= x >> 17;   x ^= x << 5;     // 32-bit, X1 … X256 from seed X0
```
- Check values (computed): seed 1 → `0x00042021`, `0x04080601`, `0x9DCCA8C5`.
- One step is a few XOR levels: easily one value per clk2 cycle (3.9 ns).

## 2. Handshake synchronizer (clk1 → clk2)
```
source (clk1):  latch data; sreq = 1; wait until ack_sync = 1; sreq = 0; wait until ack_sync = 0
dest   (clk2):  wait until req_sync = 1; capture data; dack = 1; wait until req_sync = 0; dack = 0
req and ack each cross through NDFF_syn; data never goes through a synchronizer
```
- Data must stay stable from `sreq` ↑ until the ACK returns (Jasper `DAT_HS_STBL`).
- Don't start a new request before the old ACK drops (`NRQ_WO_DACK`).

## 3. Async FIFO (clk2 → clk3)
| Piece | Detail |
|---|---|
| Storage | Given dual-port SRAM, 64 × 32: write port in clk2, read port in clk3 |
| Pointers | 7 bits (6 address bits + 1 wrap bit), binary for addressing, **Gray** for crossing via `NDFF_BUS_syn` |
| empty (clk3) | `rptr_gray == wptr_gray_synced` |
| full (clk2) | `wptr_gray == {~rptr_sync[6:5], rptr_sync[4:0]}` |
| Read data | Register the SRAM output in clk3 (avoids `CDC_NO_SYNC`) and account for the SRAM's 1-cycle read latency |
- The producer (3.9 ns) is far faster than the consumer (up to 99.9 ns), so the FIFO **will** fill: clk2 must stall on `full` and resume later. The 4 demo clk3 periods test exactly this.

## 4. Optimization (5 % only)
- Latency is mostly the 256 output cycles at clk3. Keep the FIFO from ever running empty while clk3 is reading: start writing as soon as the seed arrives, and start reading as soon as `empty` drops.
- Area² weighs area heavily, but the given SRAM dominates; keep the logic small.

## 5. Takeaways
- Pick the synchronizer by what crosses: 1-bit level → NDFF; one word, rarely → handshake; a stream → async FIFO.
- Gray pointers + "full in write domain / empty in read domain" is the standard FIFO; learn it by heart.
- Exclude async paths in STA (`set_clock_groups`), but prove the crossing is safe with a CDC tool.
