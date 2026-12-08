Discussion 3 — Floating Point, C Generics, IEC Prefixes · notes: [Week 3](../Week%203.md), [Week 4](../Week%204.md)

## 1. Floating Point Conversions
**Q 1.1:** Convert between IEEE 754 single-precision hex and decimal.

| Given | Work | Answer |
|---|---|---|
| a) 8.25 | 1000.01₂ = 1.00001₂ × 2³ → S 0, Exp 3 + 127 = 130 = `1000 0010`, Sig `00001 0…` | **0x41040000** |
| b) 39.5625 | 100111.1001₂ = 1.001111001₂ × 2⁵ → Exp 132 = `1000 0100`, Sig `001111001 0…` | **0x421E4000** |
| c) 0x00000F00 | Exp = 0 → **denorm**, exponent −126; Sig bits 11–8 set = 2⁻¹² … 2⁻¹⁵ | **(2⁻¹² + 2⁻¹³ + 2⁻¹⁴ + 2⁻¹⁵) × 2⁻¹²⁶** |
| d) 0 | no leading 1 → must be Exp = 0, Sig = 0 | **0x00000000** (or −0: **0x80000000**) |
| e) 0xFF94BEEF | Exp = `1111 1111` = 255, Sig ≠ 0 | **NaN** |
| f) +∞ | Exp 255, Sig 0, S 0 | **0x7F800000** (−∞ = 0xFF800000) |
| g) 1/3 | 0.0101…₂ repeats forever | **can't be exact**, only approximated |

## 2. Step Size
**Q 2.1:** Smallest float bigger than 2?
**Ans:** 2 = 1.0 × 2¹; the smallest significand step is 2⁻²³, scaled by 2¹ → **2 + 2⁻²²**.

**Q 2.2:** Smallest float bigger than 4?
**Ans:** 4 = 1.0 × 2² → step 2⁻²³ × 2² → **4 + 2⁻²¹**.

**Q 2.3:** Largest odd integer a float can represent?
**Ans:** 24 bits of precision (23 + implicit 1). From 2²⁴ upward the step is ≥ 2, so only evens exist → **2²⁴ − 1**.

## 3. C Generics
**Q 3.1:** True/false: you can write `x = *ptr;` when `ptr` is a `void *`.
**Ans:** **False.** The compiler must know the size to read; cast first, e.g. `*(int *)ptr`.

**Q 3.2:** Write a generic `rotate(void *front, void *separator, void *end)` that swaps the block `[front, separator)` with `[separator, end)`. Example on `int a[10] = {1..10}`:
- `rotate(a, a+5, a+10)` → `6 7 8 9 10 1 2 3 4 5`
- then `rotate(a, a+1, a+10)` → `7 8 9 10 1 2 3 4 5 6`
- then `rotate(a+4, a+5, a+6)` → `7 8 9 10 2 1 3 4 5 6`

**Ans:**
```c
void rotate(void *front, void *separator, void *end) {
    size_t width        = (char *)end - (char *)front;        // bytes, not elements
    size_t prefix_width = (char *)separator - (char *)front;
    size_t suffix_width = width - prefix_width;
    char temp[prefix_width];
    memcpy(temp, front, prefix_width);                          // save the prefix
    memmove(front, separator, suffix_width);                    // regions overlap -> memmove
    memcpy((char *)end - prefix_width, temp, prefix_width);     // prefix goes to the end
}
```
- `(char *)` subtraction gives **bytes** (`a + 5` − `a` = 20 bytes for `int`), so it works for any element type.
- The middle copy overlaps its source → must be `memmove`.

## 4. IEC Prefixes
**Q 4.1:** Convert to bytes.

| Given | Work | Bytes |
|---|---|---|
| 1 KiB | 2¹⁰ | **2¹⁰** |
| 32 MiB | 2⁵ · 2²⁰ | **2²⁵** |
| 16 Gib (gibi**bits**) | 2⁴ · 2³⁰ bits ÷ 2³ | **2³¹** |
| 20 KiB | 5 · 2² · 2¹⁰ | **5 · 2¹²** |

**Q 4.2:** Write with IEC prefixes.
**Ans:** 2048 B = 2¹¹ = **2 KiB**; 2³⁸ B = 2⁸ · 2³⁰ = **256 GiB**.
