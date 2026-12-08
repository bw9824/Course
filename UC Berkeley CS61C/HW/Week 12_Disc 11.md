Discussion 11 — SIMD, Thread-Level Parallelism, OpenMP · notes: [Week 11](../Week%2011.md), [Week 12](../Week%2012.md) · Lab: [Lab 7](../Lab/Week%2014_Lab%207.md)

## 1. Data-Level Parallelism
Intrinsics used: `_mm_loadu_si128`, `_mm_storeu_si128`, `_mm_set1_epi32`, `_mm_add_epi32`, `_mm_mullo_epi32`, `_mm_cmpeq_epi32`, `_mm_and_si128` (128-bit = 4 × int).

**Q 1.1:** SIMD-ize `product_naive` (multiply all elements of an array), any length.
**Ans:**
```c
int product_vectorized(int *a, int n) {
    int result[4];
    __m128i prod_v = _mm_set1_epi32(1);                       // start each lane at 1, not 0!
    for (int i = 0; i < n / 4 * 4; i += 4)
        prod_v = _mm_mullo_epi32(prod_v, _mm_loadu_si128((__m128i *)(a + i)));
    _mm_storeu_si128((__m128i *)result, prod_v);
    for (int i = n / 4 * 4; i < n; i++) result[0] *= a[i];   // tail
    return result[0] * result[1] * result[2] * result[3];
}
```

**Q 1.2:** Vectorize "sum only the elements equal to 20".
**Ans:** mask = `_mm_cmpeq_epi32(v, twenty)` (lane = all 1s where equal) → `_mm_and_si128(v, mask)` zeroes the other lanes → add into `sum_v`. After the loop: store, add the 4 lanes, then a **tail loop** that adds `a[i]` only `if (a[i] == 20)`.
```c
__m128i twenty = _mm_set1_epi32(20), sum_v = _mm_set1_epi32(0);
for (int i = 0; i < n / 4 * 4; i += 4) {
    __m128i v    = _mm_loadu_si128((__m128i *)(a + i));
    __m128i mask = _mm_cmpeq_epi32(v, twenty);
    sum_v = _mm_add_epi32(sum_v, _mm_and_si128(v, mask));
}
```
- (The worksheet code has a stray `}` after `_mm_set1_epi32(0)` and omits the tail + return.)

## 2. Thread-Level Parallelism: Correct? Faster?
| Code | Verdict | Why |
|---|---|---|
| `#pragma omp parallel` + plain `for` (no `omp for`) setting `arr[i] = i` | **Always correct, slower** | every thread does the **whole** loop (same values) + thread overhead |
| `parallel for`: `arr[i] = arr[i-1] + arr[i-2]` | **Sometimes correct, slower** | loop-carried dependency → depends on thread order |
| `parallel for`: `arr[i] = 0` | **Always correct, faster** | `i` private, iterations independent |
| `parallel for`: `*arr = i; arr++;` (shared pointer) | **Sometimes correct, slower** | data race on `arr` |

## 3. Critical Sections
**Q 3.1:** Parallel product: each thread computes a `subproduct`, then `product *= subproduct;` on a shared `product`. What's wrong, and fix it?
**Ans:** Data race on `product`. Put `#pragma omp critical` **only** on `product *= subproduct;` (keep the subproduct work outside, so it stays parallel).

**Q 3.2:** Replace it with a reduction.
**Ans:** `#pragma omp parallel for reduction(*:product)`.

**Q 3.3:** Two threads both run a nested loop that adds `A[i]` (A = {1, 2, 3, 4, 5}) into shared `x` and then zero `A[i]`. Possible max / min of `x`?
**Ans:** **max 30** (each element added by both threads before it's zeroed: 2 × 15); **min 0** (worksheet answer: one thread zeroes all of A, the other only ever adds zeros, and its stale write of x overwrites the first thread's sum — a lost update).

## 4. OpenMP Programming
`C[i] = A[i] - B[i]` for `ARRAY_LEN = 1000`.

**Q 4.1:** Split the work by hand.
```c
#pragma omp parallel
{
    int N = omp_get_num_threads(), tid = omp_get_thread_num();
    for (int i = tid; i < ARRAY_LEN; i += N) C[i] = A[i] - B[i];
}
```
**Q 4.2:** With a pragma: `#pragma omp parallel for` above the loop.

**Q 4.3:** `result ^= A[i] - B[i]` in a `parallel for` — problem?
**Ans:** `result` is shared → **data race**.

**Q 4.4:** Two fixes?
**Ans:** (a) `#pragma omp critical` on the update — correct, but serialized; (b) `#pragma omp parallel for reduction(^:result)` — correct **and** fast.

**Q 4.5:** 80% of the program is parallel and runs 8× faster on 8 threads. Speedup?
**Ans:** 1 / (0.2 + 0.8/8) = 1 / 0.3 ≈ **3.33×**.

**Q 4.6:** Unlimited threads?
**Ans:** 1 / (0.2 + 0) = **5×**.

**Q 4.7:** Lesson?
**Ans:** The **serial 20% caps the speedup at 5×** no matter how many threads (Amdahl).
