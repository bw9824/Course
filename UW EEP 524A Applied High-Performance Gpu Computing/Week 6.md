# Week 6 – Final Project Intro, SRAM, L1/Shared Memory, Caches, Bank Conflicts

> **Lecture 6 (Tue Nov 10, 2026).** Final project introduction, then the second half of the memory deep dive: on-chip SRAM, the L1/shared-memory unit, caches, and shared-memory bank conflicts (matrix transpose case study). Project details: [[Final Project]].
>
> **Logistics**
> - No pop quiz. **HW4 extended to Sun 11/15, 11:59 PM**.
> - Winter follow-on course (multi-GPU scaling) is offered; SLN was still pending.
> - Final project: **ResNet-18 inference engine**, teams of **exactly 3** (sign up by Mon 11/16, else auto-assigned). Proposal, T0 smoke test, tiers, leaderboard, freeze 12/15, presentations 12/15-12/17 (15 min), report 12/17.

---

## 1. SRAM
- **6T cell**: two cross-coupled inverters + 2 access transistors (M5, M6) to the bit lines. Larger and costlier than DRAM's 1T1C, but **faster** and no refresh. High-speed GPU SRAM often uses an **8T** variant.
- Arrays are built wide (e.g. 32×32) with a **column mux**, even though each bank outputs one **4-byte word**.
- Multi-port cells grow area ~quadratically → used only for **register files**. Shared memory / L1 use the **banked** design: 32 banks, all accessible in the same cycle.

| | SRAM (SMEM / L1) | DRAM (global) |
|---|---|---|
| Parallelism | 32 banks per SM, every cycle | channels × banks, bursts |
| Latency | tens of cycles | hundreds of cycles |
| Main problem | **bank conflicts** | **uncoalesced access** |

## 2. Bank Rules
- Words are spread round-robin: word 0, 32, 64 … → bank 0; word 1, 33, 65 … → bank 1.
```
bank = (byte_address / 4) % 32
```
| Pattern | Wavefronts |
|---|---|
| 32 lanes → 32 distinct banks (any permutation) | 1 |
| All lanes read the **same word** (broadcast), or several broadcasts on different banks | 1 |
| k lanes hit the **same bank, different words** | k (k−1 bank conflicts) |
| Stride 16 B (4 words) between lanes | 4-way conflict → 4 wavefronts |
| Fixed column, lanes walk rows of a 32-wide tile | **32-way** conflict |
- Conflicts apply **within one warp request** (not across warps; a *wave* is all warps on the device).

![EEP524_W6_banks|700](HW/Picture/EEP524_W6_banks.png)
*The stride sets how many ways the bank conflict is*

## 3. Caches
- Exploit **spatial** and **temporal locality**; automatic (not programmer-controlled).
- Hit / miss / **miss penalty**; NVIDIA line size **128 B**.
- **Associativity**:
  - *Fully associative*: block can go anywhere → few conflicts, but search the whole cache.
  - *Direct mapped*: one slot (e.g. block 12 mod 8 → slot 4) → no search, many conflicts (12 and 20 collide).
  - *Set associative*: index a set (mod #sets), search inside the set → trade-off.
- **Replacement**: random, **LRU** (good, harder to track for large sets), FIFO, …
- **Write policy**: write-through (always write to memory) vs **write-back** (set a dirty bit, write on eviction - efficient but needs coherence).
- **L1: incoherent, write-through. L2: coherent (inter-slice fabric), write-back.**

## 4. L1TEX Unit and Carve-Out
- One per SM; same SRAM for L1 cache and shared memory.
- **T4: 96 KB total; shared memory carve-out 32, 48 or 64 KB** (rest is L1).
- Bigger SMEM → bigger tiles → higher AI (MMULT). Setting the carve-out requires **dynamic shared memory** + `cudaFuncSetAttribute(...)`. Valid options are shown in the NCU occupancy calculator.
- L1 global traffic and SMEM accesses share the 32 banks → they can **conflict with each other** (hard to predict, shows up in NCU).
- **Pipeline**: LSU request (`LDG`, `STG`, `LDS`, `STS`; one request per warp instruction) → **tag stage** (hit?) → **miss stage** (to L2) → **data stage** → register file. Requests are turned into **wavefronts**; conflicts add excess wavefronts.
- Metric names follow the unit: `l1tex__t_requests_pipe_lsu_mem_global_op_ld.sum`, `l1tex__data_pipe_lsu_wavefronts_mem_shared…`, `lts__…` for L2 slices.

**Stride experiment (4-byte elements, 1024 warps)**
| Stride | Sectors / request |
|---|---|
| 4 B | 4 |
| 8 B | 8 |
| … up to 128 B | 32 (max) |
- L1: requests stay 1 per warp; sectors grow until 32; **wavefronts keep growing linearly** with stride (more cache lines touched).
- SMEM: wavefronts follow **bank conflicts** → spikes at bad strides, and many "sweet spot" strides with 0 conflicts.

## 5. L2
- On chip, between L1 and DRAM, split into **slices** (partitions), much larger than all L1/SMEM combined; same 128 B line / 32 B sector.
- All global traffic goes through L2. Has coherence and **L2 atomics** (device-wide sync).

## 6. When to Use Shared Memory
- Data reused **multiple times within a block**.
- Cooperation / synchronization among threads or warps of a block.
- You want an **explicitly managed cache** (data stays until you overwrite it or the block ends).
- Access patterns that don't fit L1 well (strided sweet spots).
- Reduce traffic through L2; shared-memory atomics are much faster than L2 atomics.

## 7. Case Study: Matrix Transpose
| Kernel | Idea | Problem |
|---|---|---|
| K0 copy | global → shared → global, no transpose | speed-of-light reference |
| K1 naive | coalesced loads | **uncoalesced stores** (32 sectors/request) |
| K2 shared | coalesced load and store via a 32×32 tile | **32-way bank conflict** on the column read |
| K3 padded | `tile[32][33]` | none |
| K4 swizzled | `tile[r][c ^ r]` | none |

**K2 setup**: tile 32×32, block 32×8 → each warp = one tile row; each thread copies 4 elements (`j += 8`). Write `tile[ty+j][tx]` (distinct banks), `__syncthreads()`, swap `blockIdx.x/y`, read `tile[tx][ty+j]` (fixed column → bank depends only on j → 32-way conflict).

**Padding**: bank = (33·i + j) mod 32 = **(i + j) mod 32** → rows skew across banks. Padding P must be **odd** (gcd(32+P, 32) = 1); P = 1 is cheapest (one unused column, 128 B).

**XOR swizzle**: store at column `c ^ r`, read back with `^ r` again (XOR is an **involution**: (a ^ b) ^ b = a). Each row is a different permutation of banks.
- No extra memory; data stays **power-of-2 aligned** → works with vector (`float4`) and **tensor-core** loads, which padding breaks.
- Rule: padding = quick fix; production libraries use swizzle.

**NCU check**
- Expected for K2: 32,768 shared requests; wavefronts = 32 × instructions; bank conflicts = total − ideal (e.g. 1,048,576 − 32,768).
- **Source view** shows conflicts per instruction (`STS`/`LDS`: ideal vs excessive wavefronts); **Memory table** shows the whole unit → often slightly higher because L1 global traffic competes for the same banks, and it is **non-deterministic** run to run.
- K3/K4: excessive wavefronts = 0 per instruction; global loads/stores 4 sectors/request.
- Performance: coalesced K2 ≈ 92% of copy; padded and swizzled ≈ copy speed (swizzled even slightly faster at 1024²).

![EEP524_W6_padding_swizzle|700](HW/Picture/EEP524_W6_padding_swizzle.png)
*Padding vs XOR swizzle for conflict-free column reads*

## 8. Profiling Setup Reminder
- Release x64, `-lineinfo`, verbose PTX (`-Xptxas -v`) for register / smem usage.
- Run **Nsight Compute as Administrator**, full set (memory workload + source metrics). NCU runs many replay passes per kernel (e.g. 45).

---

## 9. Takeaways
- **Shared memory and L1 are the same physical SRAM unit**: 32 banks × 4 B = 128 B per row (= one cache line). The split is set by the **carve-out**.
- SRAM's problem is **bank conflicts**; DRAM's problem is **uncoalesced access**.
- **Bank** of a word = `(byte address / 4) mod 32`. Conflict only when **different threads of one warp access different words in the same bank** → serialized → **extra wavefronts**.
- Broadcast (same word) and any permutation across distinct banks are free.
- Fix conflicts with **padding** (`[32][33]`, quick) or **XOR swizzle** (`col ^ row`, no extra memory, keeps alignment → used in production).
- L1 is **write-through and not coherent**; L2 is **write-back and coherent**.
