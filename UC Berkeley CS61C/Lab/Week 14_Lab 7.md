# Lab 7 — Parallelism (SIMD, OpenMP)
Due Tue 11/24/2026, on the hive (use the provided `make` targets). Notes: [Week 11](../Week%2011.md), [Week 12](../Week%2012.md) · Worksheet: [Disc 11](../HW/Week%2012_Disc%2011.md).

## Example — Loop Unrolling (not graded)
- `sum()` adds the elements **> 127** of a ~2¹⁶ array, repeated ~2¹⁴ times, timed with `clock()`.
- `sum_unrolled()`: 4 elements per iteration + a **tail loop** → "slightly faster". Costs: harder to read, bigger code (I-cache), compilers often do it anyway (optimizations are off in this lab).

## Exercise 1 — SIMD
**Q 1:** `sum_simd()`: vectorize the inner loop with 128-bit intrinsics (4 × int).
**Ans:**
```c
long long sum_simd(int vals[NUM_ELEMS]) {
    __m128i _127 = _mm_set1_epi32(127);
    long long result = 0;
    for (unsigned w = 0; w < OUTER_ITERATIONS; w++) {
        __m128i sum_vec = _mm_setzero_si128();                  // ONE accumulator, reset per outer pass
        unsigned i;
        for (i = 0; i + 4 <= NUM_ELEMS; i += 4) {
            __m128i v    = _mm_loadu_si128((__m128i *)(vals + i));
            __m128i mask = _mm_cmpgt_epi32(v, _127);            // lane = 0xFFFFFFFF if v > 127
            sum_vec = _mm_add_epi32(sum_vec, _mm_and_si128(v, mask));
        }
        int tmp[4];
        _mm_storeu_si128((__m128i *)tmp, sum_vec);               // store AFTER the inner loop
        result += tmp[0] + tmp[1] + tmp[2] + tmp[3];
        for (; i < NUM_ELEMS; i++)                              // tail, keep the > 127 test!
            if (vals[i] > 127) result += vals[i];
    }
    return result;
}
```
- Naive ≈ 7 s on the hive → SIMD ≈ 1–2 s.

**Q 2:** `sum_simd_unrolled()`: same, inner loop unrolled 4× (16 ints per iteration) + tail → only slightly faster.

**Gotchas from the lab**
| Mistake | Effect |
|---|---|
| store every inner iteration | slow |
| store only after the **outer** loop | int lanes overflow |
| new sum vector inside the inner loop | wrong sum |
| `long long` array for the lanes | mixing widths → wrong result (lanes are 32-bit ints) |
| forget `> 127` in the tail | classic wrong answer |
| forget the `(__m128i *)` cast | compile error |
- Unaligned loads (`loadu`) are the safe choice; loads crossing cache lines cost extra.

## Exercise 2 — OpenMP Dot Product
**Q 1:** `dotp_critical`: protect the accumulation with `critical`.
```c
#pragma omp parallel for
for (int i = 0; i < n; i++) {
    double p = x[i] * y[i];
    #pragma omp critical
    global_sum += p;
}
```
- Gets **slower with more threads** — every addition is serialized and contended.

**Q 2:** `dotp_reduction`:
```c
#pragma omp parallel for reduction(+:global_sum)
for (int i = 0; i < n; i++) global_sum += x[i] * y[i];
```

**Q 3:** `dotp_manual_reduction` (no `reduction` keyword):
```c
#pragma omp parallel
{
    double local = 0;                       // private per thread
    #pragma omp for
    for (int i = 0; i < n; i++) local += x[i] * y[i];
    #pragma omp critical
    global_sum += local;                    // one critical section per THREAD, not per element
}
```
- Put `{` of a `#pragma omp parallel` block on its own line.
