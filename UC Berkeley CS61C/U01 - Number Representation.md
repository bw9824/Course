# U01 - Number Representation

## Big Picture
- Bits can represent **anything**; meaning comes from interpretation.
- N bits → **2^N** distinct things.
- Need ways to represent **negative** numbers that make hardware simple.

---

## 1. Bases
| Base | Prefix | Digits | Example (decimal 30) |
|---|---|---|---|
| 2 (binary) | `0b` | 0–1 | `0b11110` |
| 10 (decimal) | — | 0–9 | `30` |
| 16 (hex) | `0x` | 0–F | `0x1E` |
- 1 hex digit = **4 bits** (nibble) → convert binary ↔ hex by grouping 4 bits.
- `0b 1010 1111 0011` = `0xAF3`

## 2. Unsigned Integers
- Range: **0 to 2^N − 1**.
- Overflow: result doesn't fit in N bits → wraps around (mod 2^N).

## 3. Signed Representations
| Scheme | Negate | Range (N bits) | Zeros | Notes |
|---|---|---|---|---|
| Sign-magnitude | flip MSB | −(2^(N−1)−1) … 2^(N−1)−1 | 2 (+0, −0) | Arithmetic is messy |
| One's complement | flip all bits | −(2^(N−1)−1) … 2^(N−1)−1 | 2 | End-around carry |
| **Two's complement** | **flip all bits, +1** | **−2^(N−1) … 2^(N−1)−1** | **1** | ✅ What everyone uses |
| Bias (offset) | — | −bias … 2^N−1−bias | 1 | Used in FP exponent |

### Two's Complement
- MSB has **negative weight**: value = −b_(N−1)·2^(N−1) + Σ b_i·2^i
- 8-bit: `0b1111_1111` = −1, `0b1000_0000` = −128, `0b0111_1111` = 127.
- Same adder hardware works for signed and unsigned ✔
- **Sign extension**: copy MSB into new upper bits (`0b1010` 4-bit → `0b1111_1010` 8-bit, both = −6).

### Bias Notation
- value = unsigned bits + bias, bias usually **−(2^(N−1)−1)** → for 8 bits, bias = −127.
- Makes comparisons easy (ordering matches unsigned ordering).

## 4. Overflow Detection
| Type | Overflow when |
|---|---|
| Unsigned add | carry out of MSB |
| Signed add | two operands same sign, result different sign |

> 💡 RISC-V does **not** trap on overflow; software must check if needed (C unsigned overflow is defined, signed overflow is UB).

## 5. Useful Numbers
| Power | Value | IEC prefix |
|---|---|---|
| 2^10 | 1,024 | Ki (kibi) |
| 2^20 | ~10^6 | Mi |
| 2^30 | ~10^9 | Gi |
| 2^32 | 4 Gi | 32-bit address space |
- Trick: 2^34 = 2^4 · 2^30 = 16 Gi.
