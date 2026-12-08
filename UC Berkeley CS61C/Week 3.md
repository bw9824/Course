# C Bitwise Ops, Endianness, Abstract Data Types, Generics, Function Pointers
Lec 6 (C Generics) · Lec 7 (C Abstract Data Types) · readings "C Odds and Ends" + "C Generics" · HW 3
Practice: [Disc 2](HW/Week%203_Disc%202.md) · [Disc 3](HW/Week%204_Disc%203.md) · [Proj 1](HW/Week%204_Proj%201%20snek.md)

## 1. Bitwise Operators
| Op | C | Output is 1 when |
|---|---|---|
| AND | `a & b` | both bits are 1 |
| OR | `a \| b` | either bit is 1 |
| XOR | `a ^ b` | exactly one bit is 1 |
| NOT | `~a` | input bit is 0 |

**Single-bit identities** (the whole trick behind bitmasks)

| | with 0 | with 1 |
|---|---|---|
| AND | `x & 0 = 0` (clear) | `x & 1 = x` (keep) |
| OR | `x \| 0 = x` (keep) | `x \| 1 = 1` (set) |
| XOR | `x ^ 0 = x` (keep) | `x ^ 1 = ~x` (flip) |
- XOR = **conditional inverter** → used in the adder/subtractor ([Week 7](Week%207.md)).

### Bitwise vs Logical
| | Bitwise `& \| ^ ~` | Logical `&& \|\| !` |
|---|---|---|
| Works on | each bit | whole value as true/false |
| `0b0101 ? 0b0100` | `&` → `0b0100` (4) | `&&` → 1 (true) |
| NOT `0b0101` (4-bit) | `~` → `0b1010` | `!` → 0 (false) |
- `&&` / `||` **short-circuit**; `&` / `|` always evaluate both sides.

## 2. Bitmasks
```c
x |=  (1u << k);        // set bit k
x &= ~(1u << k);        // clear bit k
x ^=  (1u << k);        // toggle bit k
int on = (x >> k) & 1;  // read bit k
uint8_t lsb = n & 0xFF; // least significant byte
```
> 💡 Exactly how firmware reads/writes hardware registers (`REG |= ENABLE_BIT;`), usually through a `volatile` pointer.

## 3. Shifts
| Shift | Fill | Meaning |
|---|---|---|
| `x << n` | 0s on the right | × 2ⁿ (high bits fall off → overflow) |
| `x >> n` on **unsigned** | 0s on the left (**logical**) | ⌊x / 2ⁿ⌋ |
| `x >> n` on **signed** | copies of sign bit (**arithmetic**) | ⌊x / 2ⁿ⌋ (rounds toward −∞) |
- 8-bit examples: `17 << 2` = `0100 0100` (68); `17 << 4` = `0001 0000` (16, overflow). `(char)−15 >> 2`: `1111 0001` → `1111 1100` = −4.
- Left shift has only one kind (logical = arithmetic).
- Practice: `N = 0x34FF; N & ((N << 16) >> 8)` → `0x34FF0000 >> 8 = 0x0034FF00` → `& 0x000034FF` = **`0x3400`**.

## 4. Words, Alignment, Endianness
- **Word** = natural data size of the machine: 4 B on 32-bit (RV32), 8 B on 64-bit. Pointer size = word size.
- **Word-aligned** = address is a multiple of the word size (e.g., 0x100, 0x104, …).
- **Endianness** = which byte of a multi-byte value sits at the **lowest address**.

![CS61C_W3_endianness|750](HW/Picture/CS61C_W3_endianness.png)

| | Lowest address holds | Used by |
|---|---|---|
| **Little endian** | least significant byte | RISC-V, x86, ARM (default) — almost all modern CPUs |
| **Big endian** | most significant byte | network byte order (`htonl`) |
- Endianness only matters for **multi-byte values viewed byte-by-byte** (e.g., casting `int *` to `char *`, dumping memory with gdb `x/4bx` vs `x/1wx`).

### Struct Padding
```c
struct foo { int32_t a; char c; char *p; };   // 4 + 1 + 4 = 9 bytes of members
sizeof(struct foo) == 12  // on RV32: 3 bytes of padding after c so p is 4-aligned
```
- Layout is compiler-specific → check with `sizeof` / gdb. Reorder members largest-first to reduce padding.

## 5. Abstract Data Types: Linked List
![CS61C_W3_linked_list|850](HW/Picture/CS61C_W3_linked_list.png)
- **Header (`.h`)** = interface: forward-declared (**opaque**) types + function prototypes, wrapped in **include guards**. **Source (`.c`)** = the actual struct definitions → users can't touch the internals.
```c
// list.h
#ifndef LIST_H
#define LIST_H
typedef struct node node_t;
typedef struct linked_list linked_list_t;
linked_list_t *list_create(void);
void list_add_front(linked_list_t *list, const char *s);
void list_print(const linked_list_t *list);
void list_free(linked_list_t *list);
#endif
```
```c
// list.c (my version)
struct node { char *str; struct node *next; };
struct linked_list { node_t *head; };

void list_add_front(linked_list_t *list, const char *s) {
    node_t *n = malloc(sizeof(node_t));
    char *copy = malloc(strlen(s) + 1);          // +1 for '\0'
    if (n == NULL || copy == NULL) { perror("malloc"); exit(1); }
    strcpy(copy, s);
    n->str = copy;
    n->next = list->head;                        // new node points to old head
    list->head = n;                              // list now starts at new node
}

void list_free(linked_list_t *list) {
    node_t *cur = list->head;
    while (cur != NULL) {
        node_t *next = cur->next;                // save BEFORE freeing
        free(cur->str);                          // free what the node owns first
        free(cur);
        cur = next;
    }
    free(list);
}
```
- Variant without a list struct: `void add_front(node_t **head, …)` → needs a **pointer to pointer** so the function can change the caller's `head`.

## 6. Generics
- Goal: one function for **any type** → no duplicated `swap_int`, `swap_short`, `swap_string`…
- **`void *`** = generic pointer, "points to anything", but:
  - ❌ cannot be dereferenced (`*vp`) — the compiler doesn't know how many bytes to read.
  - ❌ `void temp;` is illegal.
  - Pointer arithmetic on `void *` is not standard C (GCC allows it) → cast to **`char *`** for byte steps.
- Already-generic library functions: `malloc` / `realloc` / `free` (return/take `void *`), and `string.h`'s `memcpy`, `memmove`, `memset` (work on raw bytes).

### Generic Swap
![CS61C_W3_generic_swap|800](HW/Picture/CS61C_W3_generic_swap.png)
```c
void swap(void *p1, void *p2, size_t nbytes) {
    char temp[nbytes];               // byte buffer (sizeof(char) == 1)
    memcpy(temp, p1, nbytes);        // 1. save *p1
    memcpy(p1, p2, nbytes);          // 2. *p1 = *p2
    memcpy(p2, temp, nbytes);        // 3. *p2 = saved
}
swap(&a, &b, sizeof(a));             // works for int, double, struct, pointers…

// swap the first and last element of ANY array
void swap_ends(void *arr, size_t nelems, size_t nbytes) {
    swap(arr, (char *)arr + (nelems - 1) * nbytes, nbytes);
}
```
| | `memcpy(dst, src, n)` | `memmove(dst, src, n)` |
|---|---|---|
| Overlapping regions | ❌ undefined | ✔ handled |
| Speed | usually faster | may use a temp copy |

## 7. Function Pointers
```c
int (*fp)(int) = &times2;     // pointer to a function: int -> int
int r = (*fp)(21);            // call through it (fp(21) also works)

void map(int *arr, size_t n, int (*f)(int)) {
    for (size_t i = 0; i < n; i++) arr[i] = (*f)(arr[i]);
}
map(a, 3, &times2);   // {3,1,4} -> {6,2,8}
map(a, 3, &times10);  // -> {60,20,80}
```
- Pointer type must **match the function signature** exactly.
- Enables higher-order functions: map, filter, `qsort(base, n, size, cmp)` with `int cmp(const void *, const void *)`.
- `&f` and `(*fp)(…)` are optional but recommended for readability.

> 💡 Firmware: dispatch tables like `handler_t cmd_table[256]` indexed by opcode (e.g., NVMe admin/IO command handlers).

## 8. IEC Prefixes (reading for Lec 7)
| SI (10ⁿ) | IEC (2ⁿ) |
|---|---|
| kilo (KB) = 10³ | kibi (KiB) = 2¹⁰ |
| mega (MB) = 10⁶ | mebi (MiB) = 2²⁰ |
| giga (GB) = 10⁹ | gibi (GiB) = 2³⁰ |
| tera (TB) = 10¹² | tebi (TiB) = 2⁴⁰ |
- Order: Ki, Mi, Gi, Ti, Pi, Ei, Zi, Yi (each step × 2¹⁰).
- 2^(10k + n) = 2ⁿ × (k-th prefix): 2³⁷ = 2⁷ · 2³⁰ = **128 Gi**.
