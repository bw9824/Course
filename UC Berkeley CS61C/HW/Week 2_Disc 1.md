Discussion 1 — Number Representation · notes: [Week 1](../Week%201.md)

## 1. Precheck (True / False)
**Q 1.1:** Can the same bits mean different things?
**Ans:** **True.** Bits have no meaning on their own; unsigned, two's complement, an instruction… depends only on how we read them.

**Q 1.2:** Can adding a positive and a negative two's-complement number overflow?
**Ans:** **False.** The sum always lies between the two operands, so it stays inside −2ⁿ⁻¹ … 2ⁿ⁻¹ − 1.

**Q 1.3:** If you read n-bit two's-complement numbers as unsigned, are the negatives smaller than the positives?
**Ans:** **False.** Negatives have MSB = 1, so as unsigned they are **bigger** than every positive.

**Q 1.4:** Same question for bias encoding.
**Ans:** **True.** Bias keeps the unsigned ordering (value = unsigned − bias), so negatives stay smaller.

**Q 1.5:** Can unsigned / bias / two's complement represent fractions?
**Ans:** **False.** Integers only → floating point ([Week 4](../Week%204.md)).

## 2. Unsigned and Signed Integers
**Q 2.1:** Convert each number to the other two bases.

| Given | Binary | Decimal | Hex |
|---|---|---|---|
| `0b10110011` | — | **179** | **0xB3** |
| `0` | **0b0** | — | **0x0** |
| `437` | **0b1 1011 0101** | — | **0x1B5** |
| `0x0123` | **0b1 0010 0011** | **291** | — |

**Q 2.2:** Hex → binary (4 bits per digit).
**Ans:** `0xD3AD` = `1101 0011 1010 1101`; `0x7EC4` = `0111 1110 1100 0100`.

**Q 2.3:** 8 bits (bias 127). Largest value, and what happens when you add 1 to it?

| Scheme | Largest | +1 wraps to |
|---|---|---|
| Unsigned | 255 | 0 |
| Bias (127) | 128 | −127 |
| Two's complement | 127 | −128 |

**Q 2.4 / 2.5:** Write 0, 1, −1, 17, −17 in each 8-bit scheme.

| Value | Unsigned | Bias (127) | Two's complement |
|---|---|---|---|
| 0 | `0000 0000` | `0111 1111` | `0000 0000` |
| 1 | `0000 0001` | `1000 0000` | `0000 0001` |
| −1 | ✘ | `0111 1110` | `1111 1111` |
| 17 | `0001 0001` | `1001 0000` (17 + 127 = 144) | `0001 0001` |
| −17 | ✘ | `0110 1110` (−17 + 127 = 110) | `1110 1111` (invert `0001 0001`, +1) |

**Q 2.6:** Largest integer **any** 8-bit encoding can represent?
**Ans:** **No limit.** An encoding is just a mapping; you could map the 256 patterns to 1 … 256, or to anything. 8 bits only limit **how many** values (256).

**Q 2.7:** Show that x + x̄ + 1 = 0 (x̄ = bitwise NOT).
**Ans:** In every bit position exactly one of x, x̄ is 1 → x + x̄ = `111…1` (no carries) = −1. Adding 1 wraps to 0. That's why **−x = x̄ + 1**.

## 3. Arithmetic and Counting
**Q 3.1:** 6-bit two's complement: compute, and say if it overflows / is even possible.

| Expression | Work | Result |
|---|---|---|
| `011001 − 000111` | 25 − 7 | **18**, no overflow |
| `100011 + 111010` | (−29) + (−6) = −35 < −32; `1011101` → keep 6 bits `011101` | **29**, ❌ overflow (neg + neg = pos) |
| `0x3B + 0x06` | `111011` (−5) + `000110` (6) → `000001` | **1**, no overflow |
| `0xFF − 0xAA` | both need 8 bits | **not possible** in 6 bits |
| `000100 − 001000` | 4 + (−8): `000100 + 111000 = 111100` | **−4**, no overflow |

**Q 3.2:** How many distinct values, and how many of them positive?

| Scheme | Distinct | Positive |
|---|---|---|
| 10-bit unsigned | 1024 | 1023 (all but 0) |
| 8-bit two's complement | 256 | 127 |
| 6-bit bias 30 (value = unsigned − 30) | 64 | 33 (range −30 … 33) |
| 10-bit sign-magnitude | **1023** (+0 and −0 are the same number) | 511 |
