Discussion 2 — C Memory, Pointers, Endianness · notes: [Week 2](../Week%202.md), [Week 3](../Week%203.md)

## 1. Memory Management
**Q 1.1:** Which memory segment holds each of these?

| Item | Segment | Why |
|---|---|---|
| a) local variables | **stack** | live until the function returns |
| b) global variables | **static data** | whole program |
| c) constants | **code, data, or stack** | folded into an instruction (`x + 1`) → code; global const → data; local const → stack |
| d) functions | **code (text)** | machine instructions |
| e) `malloc` / `calloc` results | **heap** | until `free` |
| f) string literals | **static data** | `char *s = "hi"` points there (read-only); `char s[] = "hi"` copies it to the stack |

**Q 1.2:** Write the allocation.
**Ans:**
```c
int  *arr = malloc(sizeof(int) * k);               // a) k ints
char *str = malloc(sizeof(char) * (p + 1));        // b) p chars + '\0'
int  *mat = calloc(n * m, sizeof(int));            // c) n x m zeroed matrix (flat, row-major)
arr = realloc(arr, 5 * sizeof(int));               // d) keep only the first 5 values
```
- (c) alternative: an array of n row pointers, each `calloc(m, sizeof(int))` → easy to swap rows.

**Q 1.3:** Two `strdup` versions: one copies into `malloc`'d memory, one into `calloc`'d memory. Which is correct?
**Ans:**
- `malloc` version: ❌ memory is uninitialized, so the copy may have **no `'\0'`**. Fix: `new_str[n] = '\0';`.
- `calloc` version: ✔ zeroed memory already has the terminator.

## 2. Pointers
**Q 2.1:** Find the bugs.
**Ans:**
- a) `sum(int *arr, size_t n)` → correct: an array argument is only a pointer, so the length must be passed (it is).
- b) `increment` a string's characters:
  - loop variable not declared → `int i = 0`;
  - stop at `'\0'`, not at some `n`;
  - `*(string + i)++` increments the **pointer**: postfix `++` binds tighter than `*` → write `(*(string + i))++`;
  - a char `0xFF` + 1 wraps to `0x00` = a new `'\0'` → would end the string early.
- c) `char *srcptr, replaceptr;` declares **one pointer and one `char`** → `char *srcptr, *replaceptr;`.

**Q 2.2:** Implement `swap(int *x, int *y)` and `mystrlen(char *str)`.
**Ans:**
```c
void swap(int *x, int *y) { int temp = *x; *x = *y; *y = temp; }

int mystrlen(char *str) {
    int count = 0;
    while (*str++) count++;   // stop at '\0'
    return count;
}
```

## 3. Endianness
**Q 3.1:** 32-bit machine. `int32_t nums[2] = {10, 20};` at `0x36432100`; `int32_t *q = nums;` at `0x20000000`; `int32_t **p = &q;` at `0x10000000`. Fill in memory byte-by-byte for little and big endian.

| Variable (value) | Address | Little endian (+0 +1 +2 +3) | Big endian |
|---|---|---|---|
| `nums[0]` = 10 | 0x36432100 | `0A 00 00 00` | `00 00 00 0A` |
| `nums[1]` = 20 | 0x36432104 | `14 00 00 00` | `00 00 00 14` |
| `q` = 0x36432100 | 0x20000000 | `00 21 43 36` | `36 43 21 00` |
| `p` = 0x20000000 | 0x10000000 | `00 00 00 20` | `20 00 00 00` |
- Picture of the same rule: [Week 3 §4](../Week%203.md).

**Q 3.2:** What do these evaluate to?

| Expression | Little endian | Big endian | Why |
|---|---|---|---|
| `*y` where `y` is an 8-byte (`int64_t *`) view of `nums` | `0x00000014_0000000A` | `0x0000000A_00000014` | 8 bytes starting at 0x36432100 read as one number |
| `&q` | 0x20000000 | 0x20000000 | an address, not a stored value (= what `p` holds) |
| `&nums` | 0x36432100 | 0x36432100 | array name → address of element 0 |
| `*(q + 1)` | 20 | 20 | `q + 1` = 0x36432104 (+4 bytes); an `int` read gives back the same value in either order |
