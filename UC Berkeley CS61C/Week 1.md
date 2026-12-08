# Great Ideas, Number Representation
Lec 1 (Intro, Great Ideas) · Lec 2 (Number Representation) · HW 1
Practice: [Disc 1](HW/Week%202_Disc%201.md) · [Lab 0](Lab/Week%202_Lab%200.md)

## 1. What CS61C Is About
- How a program **actually runs** on hardware: C → RISC-V assembly → machine code → logic gates → datapath → caches / VM → parallel hardware.
- "Machine structures": the layers between software and transistors.
```
C program        (Lec 3-8)
   │ compiler
RISC-V assembly  (Lec 9-14)
   │ assembler / linker / loader (Lec 15)
machine code     (bits in memory)
   │ executed by
datapath + control (Lec 16-25)  ← built from gates and registers
   │ talks to
caches, VM, parallel hardware (Lec 26-37)
```

## 2. Six Great Ideas in Computer Architecture
| # | Idea | Where it shows up |
|---|---|---|
| 1 | **Abstraction** (layers of representation / interpretation) | C → asm → machine code → gates |
| 2 | **Moore's Law** (transistor count doubles ~every 2 years; now slowing) | Why we went multicore |
| 3 | **Principle of locality / memory hierarchy** | Caches, TLB, VM (Week 10–14) |
| 4 | **Parallelism** (pipeline, SIMD, threads) and **Amdahl's Law** | Week 9, 11–13 |
| 5 | **Performance measurement & improvement** | Iron Law, AMAT, Amdahl |
| 6 | **Dependability via redundancy** | ECC, RAID (see [Extra - IO and Dependability](Extra%20-%20IO%20and%20Dependability.md)) |

## 3. Bits Can Represent Anything
- **Bit** = 0 or 1. **Nibble** = 4 bits = 1 hex digit. **Byte** = 8 bits = 2 hex digits (`0b0010_1111 = 0x2F`).
- **N bits → at most 2ᴺ things.** To represent k things you need **⌈log₂ k⌉** bits.
  - 26 letters → log₂26 ≈ 4.7 → **5 bits** (32 patterns).
- Meaning comes only from **interpretation**: the same 8 bits can be a number, a character (ASCII), part of a color (`0xFDB515` = R 253, G 181, B 21), an instruction…

## 4. Bases
| Base | Prefix | Digits | 30 in this base |
|---|---|---|---|
| 2 (binary) | `0b` | 0–1 | `0b11110` |
| 10 (decimal) | — | 0–9 | `30` |
| 16 (hex) | `0x` | 0–F | `0x1E` |
- Digit at position *i* is worth `digit × baseⁱ`.
- **Binary ↔ hex**: group 4 bits from the right. `0b 1010 1111 0011` = `0xAF3`.
- Decimal → binary: divide by 2 and read remainders bottom-up, or subtract the largest powers of 2 (same methods as [EEP 535A Week 5](../UW%20EEP%20535A%20Digital%20Systems%20Design%20With%20Field%20Programmable%20Gate%20Arrays/Week%205.md)).

## 5. Integer Representations
![CS61C_W1_encodings|900](HW/Picture/CS61C_W1_encodings.png)

| Scheme | Negate | Range (N bits) | Zeros | Verdict |
|---|---|---|---|---|
| **Unsigned** | — | 0 … 2ᴺ − 1 | 1 | Simple, no negatives |
| Sign-magnitude | flip MSB | −(2ᴺ⁻¹−1) … 2ᴺ⁻¹−1 | 2 (+0, −0) | "Straw man": add needs sign logic |
| One's complement | flip all bits | −(2ᴺ⁻¹−1) … 2ᴺ⁻¹−1 | 2 | Plain add works, but two zeros |
| **Two's complement** | **flip all bits, +1** | **−2ᴺ⁻¹ … 2ᴺ⁻¹−1** | **1** | ✅ Standard (required since C23) |
| **Bias** | — | −bias … 2ᴺ−1−bias | 1 | Used for the FP exponent |

### 5.1 Two's Complement
- MSB has **negative weight**: value = **−2ᴺ⁻¹·d₍ₙ₋₁₎ + Σ 2ⁱ·dᵢ**
- 4-bit: `0111` = 7, `1000` = −8, `1111` = −1.
- Addition is **exactly the same hardware as unsigned**: add, drop the carry out of the MSB.
  - `0101 (5) + 1011 (−5) = 1 0000` → drop carry → `0000` ✔
- One more negative than positive (−8 … 7): negating −8 overflows back to −8.

### 5.2 Bias Encoding
- **Store**: add the bias, store as unsigned. **Read**: read as unsigned, subtract the bias.
- Usual bias = **2ᴺ⁻¹ − 1** (4 bits → 7, 8 bits → 127).
- 4-bit, bias 7: `0000` = −7, `0111` = 0, `1000` = 1, `1111` = 8 → range −7 … +8.
- Patterns count up **monotonically** through zero → comparisons are just unsigned compares (why FP uses it, [Week 4](Week%204.md)).

## 6. Overflow
- **Overflow** = the true result is outside the representable range; the stored bits are wrong.
- Unsigned 4-bit: `10 + 7 = 17` → keeps only `0001` (1). `15 + 1` wraps to 0, `0 − 1` wraps to 15.
- Two's complement: overflow only when adding **two numbers of the same sign** gives the other sign (`0111 + 0001 = 1000`: 7 + 1 → −8).

| Type | Overflow detection |
|---|---|
| Unsigned add | carry out of MSB = 1 |
| Signed add | operands same sign, result different sign (= carry into MSB ⊕ carry out of MSB) |
- ⚠️ There is **no integer "underflow"**. Going below the minimum is still overflow; "underflow" is a floating-point idea (too close to 0, [Week 4](Week%204.md)).
- RISC-V **does not trap** on overflow; C: unsigned overflow wraps (defined), signed overflow is **undefined behavior**.

## 7. Sign Extension
- Widening a two's-complement number: **copy the MSB** into all new upper bits.
- `1010` (−6, 4-bit) → `1111 1010` (−6, 8-bit). `0110` (6) → `0000 0110`.
- Shows up everywhere later: `lb` vs `lbu` ([Week 4](Week%204.md)), immediates in instructions ([Week 5](Week%205.md)).

## 8. Useful Powers of 2
| Power | Value | IEC prefix |
|---|---|---|
| 2¹⁰ | 1,024 | Ki (kibi) |
| 2²⁰ | ~10⁶ | Mi (mebi) |
| 2³⁰ | ~10⁹ | Gi (gibi) |
| 2⁴⁰ | ~10¹² | Ti (tebi) |
| 2³² | 4 Gi | size of a 32-bit address space |
- Trick: split the exponent. 2³⁴ = 2⁴ · 2³⁰ = **16 Gi**. 2²⁷ = 2⁷ · 2²⁰ = **128 Mi**.
- KB (10³) vs KiB (2¹⁰): disk makers use KB/MB/GB; memory sizes are really KiB/MiB/GiB.
