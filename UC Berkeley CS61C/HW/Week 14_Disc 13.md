Discussion 13 — Virtual Memory: Page Table Walk, TLB, Exam Practice · notes: [Week 13](../Week%2013.md), [Week 14](../Week%2014.md)

## 1. Page Table Walk
System: 16-bit VPN, 12-bit PPN, 8-bit offset, 32-bit PTEs. PTE bit 31 = valid, bit 30 = dirty, bits 11:0 = PPN.

**Q 1.1:** Decode the first six PTEs.

| VPN | PTE | Top hex digit (bits 31–28) | Valid | Dirty | PPN |
|---|---|---|---|---|---|
| 0 | 0xB61C0483 | B = `1011` | ✔ | ✘ | 0x483 |
| 1 | 0xFB83A61C | F = `1111` | ✔ | ✔ | 0x61C |
| 2 | 0x84833F01 | 8 = `1000` | ✔ | ✘ | 0xF01 |
| 3 | 0x7ABC4103 | 7 = `0111` | ✘ | — | — |
| 4 | 0xC012F7CB | C = `1100` | ✔ | ✔ | 0x7CB |
| 5 | 0x15DAC203 | 1 = `0001` | ✘ | — | — |
- Trick: valid / dirty are just the **first two bits of the first hex digit**; PPN = the **last 3 hex digits**.

**Q 1.2:** Translate (each access independent; next free page PPN 0x42D).

| VA | VPN | Offset | PTE | Result | PA |
|---|---|---|---|---|---|
| 0x000429 | 0x0004 | 0x29 | valid, PPN 0x7CB | page-table hit | **0x7CB29** |
| 0x00018D | 0x0001 | 0x8D | valid, PPN 0x61C | page-table hit | **0x61C8D** |
| 0x000345 | 0x0003 | 0x45 | **invalid** | **page fault** → load into 0x42D, update PTE | **0x42D45** |

**Q 1.3:** PTBR = 0x10000. Physical address of the PTE `0xC012F7CB`?
**Ans:** It's VPN 4 → 0x10000 + 4 × 4 B = **0x10010**.

**Q 1.4:** Make the first 10 physical pages read-only?
**Ans:** Add a **read-only / write-protect bit** in each PTE's status bits; a write to such a page raises an exception.

## 2. Page Table + TLB
16-bit addresses, **256 B pages** (offset 8 bits → VPN = top byte), 8-entry fully associative TLB, LRU kept as a 3-bit age (0 = most recent). Free pages, in order: 0x17, 0x18, 0x19.

**Q 2.1:** Physical address of each access and the final TLB.

| # | VA | VPN | TLB | PA | Note |
|---|---|---|---|---|---|
| 1 | 0x11F0 (R) | 0x11 | hit → PPN 0x14 | **0x14F0** | |
| 2 | 0x1301 (W) | 0x13 | miss | **0x1701** | gets free PPN 0x17, fills an invalid TLB entry; dirty |
| 3 | 0x20AE (W) | 0x20 | hit → PPN 0x12 | **0x12AE** | set dirty |
| 4 | 0x2332 (W) | 0x23 | miss | **0x1832** | free PPN 0x18, fills the last invalid entry; dirty |
| 5 | 0x20FF (R) | 0x20 | hit | **0x12FF** | |
| 6 | 0x3415 (W) | 0x34 | miss | **0x1915** | free PPN 0x19, evicts the **LRU** entry; dirty |

Final TLB:

| VPN | PPN | Dirty | LRU age |
|---|---|---|---|
| 0x01 | 0x11 | ✔ | 5 |
| 0x13 | 0x17 | ✔ | 3 |
| 0x10 | 0x13 | ✔ | 6 |
| 0x20 | 0x12 | ✔ | 1 |
| 0x23 | 0x18 | ✔ | 2 |
| 0x11 | 0x14 | ✘ | 4 |
| 0xAC | 0x15 | ✔ | 7 |
| 0x34 | 0x19 | ✔ | 0 |
- LRU update rule: the accessed entry → 0; every entry that was younger than it → +1; older entries unchanged.
- With 256 B pages, translation is just "**replace the top byte**": 0x11F0 → 0x14F0.

## 3. Past Exam (SU25 Final Q8)
**Q 3.1:** 64 GiB physical, 128 GiB virtual, 1 MiB pages, 32-bit PTEs.

| Part | Work | Answer |
|---|---|---|
| a) # physical addresses | 64 GiB = 2⁶ · 2³⁰ | **2³⁶** |
| b) offset / VPN / PPN | 1 MiB = 2²⁰; 128 GiB = 2³⁷; 2³⁶ | **20 / 17 / 16 bits** |
| c) # PTEs | one per virtual page | **2¹⁷** |
| d) pages to hold the table | 2¹⁷ × 4 B = 2¹⁹ B = 512 KiB < 1 MiB | **1 page** |

**Q 3.2:** 24-bit VPN, 20-bit PPN, 12-bit offset, 64-bit PTEs (bit 63 = valid, PPN = bits 19:0). TLB holds only VPN 0 → PPN 0x0061C. Next free page 0x0B1A4.

| VA | VPN | Offset | Result | PA |
|---|---|---|---|---|
| 0x00000C16 | 0x000000 | 0xC16 | **TLB hit** | **0x0061CC16** |
| 0x0000200F | 0x000002 | 0x00F | TLB miss, PTE invalid → **page fault** | **0x0B1A400F** |
| 0x00003505 | 0x000003 | 0x505 | TLB miss, PTE valid (PPN 0x15100) → **page-table hit** | **0x15100505** |
