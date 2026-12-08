Discussion 10 — Caches · notes: [Week 10](../Week%2010.md), [Week 11](../Week%2011.md)

## 1. Direct-Mapped
**Q 1.1:** 32-bit addresses, 32 B direct-mapped cache, 8 B blocks. Which bits are tag / index / offset?
**Ans:** offset = log₂8 = **3 bits [2:0]**; 32 / 8 = 4 blocks → index **2 bits [4:3]**; tag = **27 bits [31:5]**.

**Q 1.2:** Trace (C = compulsory miss, NC = non-compulsory miss).

| Addr | Tag | Index | Offset | Result |
|---|---|---|---|---|
| 0x04 | 0 | 0 | 4 | miss (C) |
| 0x05 | 0 | 0 | 5 | **hit** |
| 0x68 | 3 | 1 | 0 | miss (C) |
| 0xC8 | 6 | 1 | 0 | miss (C), evicts tag 3 |
| 0x68 | 3 | 1 | 0 | miss (NC) — evicted by 0xC8 |
| 0xDD | 6 | 3 | 5 | miss (C) |
| 0x45 | 2 | 0 | 5 | miss (C) |
| 0xCF | 6 | 1 | 7 | miss (NC) — tag 3 replaced tag 6 |
| 0xF3 | 7 | 2 | 3 | miss (C) |
→ **1 hit / 9**.
- Example decode: 0x68 = `011 01 000` → tag `011` = 3, index `01` = 1, offset 0.

## 2. 2-Way Set-Associative (LRU)
**Q 2.1:** 8-bit addresses, 32 B, 2-way, 8 B blocks → 4 blocks / 2 ways = **2 sets** → offset 3 bits, index **1 bit [3]**, tag 4 bits [7:4].

| # | Tag | Set | Result | Set contents (LRU first) |
|---|---|---|---|---|
| 1 | 0000 | 0 | miss (C) | {0000} |
| 2 | 0000 | 0 | **hit** | {0000} |
| 3 | 0110 | 1 | miss (C) | {0110} |
| 4 | 1100 | 1 | miss (C) | {0110, 1100} |
| 5 | 0110 | 1 | **hit** | {1100, 0110} |
| 6 | 1101 | 1 | miss (C), evict 1100 | {0110, 1101} |
| 7 | 0100 | 0 | miss (C) | {0000, 0100} |
| 8 | 0000 | 0 | **hit** | {0100, 0000} |
| 9 | 0011 | 0 | miss (C), evict 0100 | {0000, 0011} |
| 10 | 1100 | 1 | miss (NC) | evicted in #6 |
| 11 | 0100 | 0 | miss (NC) | evicted in #9 |

**Q 2.2:** Hit rate? **Ans:** 3 / 11 ≈ **27.3%**.

## 3. Cache Behavior of Code
1 MiB memory, 16 KiB direct-mapped cache, 1 KiB blocks. `int A[8192]` (32 KiB) at 0x10000.
- Line 1: `for (i = 0; i < 8192; i += 128) A[i] = i;`
- Line 2: `for (i = 0; i < 8192; i += 128) total += A[i];`

**Q 3.1:** Address bits? **Ans:** 2²⁰ bytes → **20 bits**.

**Q 3.2:** T/I/O? **Ans:** offset log₂(1 KiB) = **10**; index log₂(16) = **4**; tag 20 − 14 = **6**.

**Q 3.3:** Hit rate of Line 1?
**Ans:** Stride 128 ints = 512 B; a 1 KiB block holds 256 ints → **2 accesses per block**: first = compulsory miss, second = hit → **50%**.

**Q 3.4:** Hit rate of Line 2?
**Ans:** A (32 KiB) is twice the cache. After Line 1 the cache holds the **second** half of A, but Line 2 starts from the first half → nothing reused → again miss + hit per block → **50%** (`total` in a register).

## 4. AMAT
**Q 4.1:** Hit time 25 cycles, miss rate 25%, miss penalty 100, 1 GHz. AMAT?
**Ans:** 25 + 0.25 × 100 = **50 cycles = 50 ns**.

**Q 4.2:** 100 accesses, 20 miss in L2. Global L2 miss rate?
**Ans:** 20 / 100 = **20%**.

**Q 4.3:** L1 local miss rate 50%. Local L2 miss rate?
**Ans:** L2 sees 50 accesses → 20 / 50 = **40%**.

**Q 4.4:** L1 local miss rate 20%, L2 **global** miss rate 5%. Local L2 miss rate?
**Ans:** global = MR_L1 × MR_L2,local → 5% / 20% = **25%**.

**Q 4.5:** L1 hit 2, L1 miss 20%; L2 hit 15, L2 local miss 25%; memory 100. AMAT?
**Ans:** 2 + 0.20 × (15 + 0.25 × 100) = 2 + 0.2 × 40 = **10 cycles**.

**Q 4.6:** Add an L3 (local miss rate 30%, memory 100). Largest L3 hit time H for AMAT ≤ 8?
**Ans:** 2 + 0.2 × (15 + 0.25 × (H + 0.3 × 100)) ≤ 8 → 0.25(H + 30) ≤ 15 → **H ≤ 30 cycles**.
