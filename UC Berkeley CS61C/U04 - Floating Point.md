# U04 - Floating Point (IEEE 754)

## Big Picture
- Integers can't represent fractions or very large/small numbers efficiently.
- **Floating point** = scientific notation in binary: `±1.xxxx × 2^exp`.
- Trade-off: huge **range**, but limited **precision** and non-uniform spacing.

---

## 1. Fixed Point (for comparison)
- Put the binary point at a fixed place: `0b10.11` = 2 + 0.5 + 0.25 = 2.75.
- Simple hardware (just integers), limited range. Common in DSP / ML inference (int8).

## 2. Single Precision Layout (32 bits)
```
| S (1) | Exponent (8) | Significand / Mantissa (23) |
  31      30 ....... 23   22 .................... 0
```
- **Normalized** value = (−1)^S × **1**.M × 2^(E − **127**)
- Exponent uses **bias notation** (bias 127) → FP numbers compare like sign-magnitude integers.
- Implicit leading 1 → 24 bits of precision from 23 stored bits.

| | Single (`float`) | Double (`double`) |
|---|---|---|
| Sign | 1 | 1 |
| Exponent | 8 (bias 127) | 11 (bias 1023) |
| Mantissa | 23 | 52 |

## 3. Special Values
| Exponent | Mantissa | Meaning |
|---|---|---|
| 0 | 0 | **±0** |
| 0 | ≠ 0 | **Denormalized**: (−1)^S × **0**.M × 2^(**−126**) |
| 1–254 | any | Normalized |
| 255 | 0 | **±∞** |
| 255 | ≠ 0 | **NaN** |
- Denorms fill the gap near 0 (gradual underflow). Note exponent is **−126**, not −127.
- Smallest normal: 2^−126. Smallest denorm: 2^−149. Largest: (2 − 2^−23) × 2^127.

## 4. Example: Decimal → Float
**−0.75**
1. Binary: 0.75 = 0.11₂ = 1.1₂ × 2^−1
2. S = 1, E = −1 + 127 = 126 = `0111 1110`, M = `100 0000 …`
3. Bits: `1 01111110 10000000000000000000000` = **`0xBF40_0000`**

**Float → Decimal**: `0x4120_0000` = `0 10000010 0100…` → E = 130 − 127 = 3, 1.01₂ × 2^3 = 1010₂ = **10.0**

## 5. Precision & Gotchas
- Gap between consecutive floats **doubles** each time the exponent increases.
- Integers above **2^24** can't all be represented in `float` (e.g., 2^24 + 1 rounds).
- **Not associative**: `(1e20 + −1e20) + 1 = 1`, but `1e20 + (−1e20 + 1) = 0`.
- 0.1 is not exactly representable → never compare floats with `==`.
- Rounding modes: round-to-nearest-even (default), toward 0, +∞, −∞.

> 💡 ML link: FP16 (5-bit exp, 10-bit mantissa), BF16 (8-bit exp, 7-bit mantissa — same range as FP32, less precision). Relevant for the ResNet-18 GPU project.
