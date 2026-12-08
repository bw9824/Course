# C Basics, Pointers, Arrays, Strings, Memory Management
Lec 3 (C Intro – Basics) · Lec 4 (Pointers, Arrays, Strings) · Lec 5 (C Memory Management) · Lab 1, Lab 2 · HW 2 · Project 1 (snek)
Practice: [Disc 2](HW/Week%203_Disc%202.md) · [Lab 1](Lab/Week%203_Lab%201.md) · [Lab 2](Lab/Week%204_Lab%202.md) · [Proj 1](HW/Week%204_Proj%201%20snek.md)

## 1. C vs Java / Python
| | C | Java / Python |
|---|---|---|
| Execution | **Compiled** to machine code (fast, not portable binaries) | JVM bytecode / interpreted |
| Memory | **Manual** (`malloc` / `free`) | Garbage collected |
| Types | Weak; sizes depend on the machine | Strong / dynamic |
| Errors | **Undefined behavior**, no bounds checks | Exceptions |
- C is "portable assembly": close to the machine, which is exactly why CS61C uses it.
- Compile: `gcc -o prog prog.c` (`-g` for gdb, `-Wall` for warnings, `-O2` for optimization).

## 2. Types and Sizes
| Type | Typical size (RV32) | Notes |
|---|---|---|
| `char` | 1 B | signedness is implementation-defined |
| `short` | 2 B | |
| `int` | 4 B | "natural" size; C only guarantees ≥ 2 B |
| `long` | 4 B (RV32) / 8 B (RV64) | |
| pointer | 4 B (RV32) / 8 B (RV64) | = word size |
| `float` / `double` | 4 B / 8 B | IEEE 754 ([Week 4](Week%204.md)) |
- Use `<stdint.h>` for exact widths: `int8_t`, `uint32_t`, `int64_t` (standard in firmware).
- `sizeof(x)` is evaluated at **compile time** and returns bytes.
- No `bool` before C99 → `<stdbool.h>`. In C, **0 is false, everything else is true** (including `NULL` = 0 being false).

## 3. Control Flow and Functions
- Same as Java: `if/else`, `switch` (remember `break`!), `while`, `do…while`, `for`, `goto` (avoid).
- **Function prototypes** must appear before use (usually in a `.h` header).
- `main` returns `int`; `argc` / `argv` give command-line args.
```c
int main(int argc, char *argv[]) {   // argv[0] = program name
    for (int i = 1; i < argc; i++) printf("%s\n", argv[i]);
    return 0;
}
```
- Uninitialized local variables contain **garbage** (whatever was on the stack before).

## 4. Pointers
![CS61C_W2_pointers|750](HW/Picture/CS61C_W2_pointers.png)
- A **pointer is an address**. `&x` = address of x, `*p` = the value at address p (dereference).
```c
int x = 7;
int *p = &x;     // p holds the address of x
*p = 9;          // x is now 9
int **pp = &p;   // pointer to pointer: **pp == 9
```
- **C passes everything by value** (a copy). To let a function change the caller's variable, pass its address:
```c
void swap(int *a, int *b) { int t = *a; *a = *b; *b = t; }
swap(&x, &y);
```
- `NULL` (address 0) dereference → segfault. An **uninitialized pointer** holds a garbage address → may silently corrupt memory (worse than crashing).
- `void *` = generic pointer, cannot be dereferenced directly ([Week 3](Week%203.md)).

### 4.1 Pointer Arithmetic
- `p + 1` moves by **`sizeof(*p)` bytes**, not by 1 byte.

| Expression (int *p = 0x1000) | Value |
|---|---|
| `p + 1` | `0x1004` |
| `(char *)p + 1` | `0x1001` |
| `*(p + 2)` | same as `p[2]` |

## 5. Arrays
- `int a[4];` → 4 contiguous ints, **no bounds checking** (`a[4]` silently reads/writes the next thing in memory).
- **`a[i]` is defined as `*(a + i)`**. The array name **decays** to a pointer to its first element in most expressions.
- Differences array vs pointer:

| | `int a[10];` | `int *p;` |
|---|---|---|
| `sizeof` | 40 (whole array) | 4 / 8 (pointer) |
| Assign `a = …` / `p = …` | ❌ not allowed | ✔ |
| Storage | the elements themselves | just an address |
- Passing an array to a function passes **only a pointer** → `sizeof` inside the function gives the pointer size. **Always pass the length**:
```c
int sum(int *a, size_t n);   // identical to int sum(int a[], size_t n)
```

## 6. Strings
- A C string = `char` array **terminated by `'\0'`** (null terminator, value 0).
```c
char s[] = "abc";      // 4 bytes on the stack: 'a' 'b' 'c' '\0'  (writable)
char *t = "abc";       // points to a string literal in static data (read-only!)
```
- `strlen` counts characters **before** `'\0'`.
```c
size_t my_strlen(const char *s) {
    const char *p = s;
    while (*p) p++;    // stop at '\0' (= false)
    return p - s;      // pointer difference = number of elements
}
```
- Forgetting the terminator (or allocating `strlen(s)` instead of `strlen(s) + 1`) → reads run off the end.

## 7. Structs
```c
typedef struct point {
    int x;
    int y;
} point_t;

point_t pt = {1, 2};
point_t *pp = &pt;
pp->x = 5;             // same as (*pp).x = 5
```
- Assigning one struct to another **copies all fields** (structs are passed by value too).
- `sizeof` may be larger than the sum of fields because of **padding** for alignment ([Week 3](Week%203.md)).

## 8. Memory Layout
![CS61C_W2_memory_layout|600](HW/Picture/CS61C_W2_memory_layout.png)

| Segment | Holds | Lifetime / management |
|---|---|---|
| **Stack** | local variables, parameters, return addresses | automatic; frame popped when the function returns; grows **down** |
| **Heap** | `malloc`'d blocks | until `free`; grows **up** |
| **Static data** | globals, `static` variables, string literals | whole program |
| **Code (text)** | machine instructions | whole program, read-only |
- **Declaration always allocates; allocation does not always declare** (a `malloc`'d block has no name, only a pointer to it).
- The heap is "a heap of memory", **not** the heap data structure.
- OS view of the same thing: [OSTEP CH13](../OSTEP/CH13%20-%20Address%20Spaces.md).

## 9. Heap API
```c
#include <stdlib.h>
int *a = malloc(n * sizeof(int));     // uninitialized, may return NULL
int *b = calloc(n, sizeof(int));      // zero-initialized
int *c = realloc(a, 2 * n * sizeof(int)); // may MOVE the block; a is now invalid
if (c == NULL) { /* a is still valid here */ }
free(c);  c = NULL;
```
- Always **check for `NULL`**, always `free` exactly once, and never touch memory after `free`.
- `sizeof(int) * n`, not `n` → `malloc` takes **bytes**.

## 10. Common Memory Bugs
| Bug | Example | Effect |
|---|---|---|
| Return pointer to a local | `int *f() { int x; return &x; }` | dangling pointer (frame is gone) |
| Use after free | `free(p); *p = 1;` | corrupts allocator / other data |
| Double free | `free(p); free(p);` | heap corruption |
| Memory leak | lose the last pointer to a block | memory grows forever |
| Off-by-one | `for (i = 0; i <= n; i++) a[i] = …` | overwrites neighbor |
| Missing `+1` for `'\0'` | `malloc(strlen(s))` | string runs off the end |
| Free non-heap memory | `free(&x)` | crash |
- Tools: **Valgrind** (`valgrind --leak-check=full ./prog`), `-fsanitize=address`, and **gdb** (Lab 2).

## 11. How `malloc` Works (bonus)
- Each block has a **header** (size + pointer to next). Free blocks form a **circular linked list**.
- `malloc`: walk the free list for a block that fits; if none, ask the OS for more; if the OS refuses → `NULL`.
- `free`: if neighbors are free, **coalesce** them into one bigger block; otherwise add to the list.

| Policy | Picks | Trade-off |
|---|---|---|
| **Best fit** | closest-size block (search all) | tight fit but leaves tiny slivers |
| **First fit** | first block big enough | fast; small leftovers pile up at the front |
| **Next fit** | first fit, but resume where the last search stopped | spreads leftovers out |
- **External fragmentation**: free memory split into small non-contiguous pieces that can't satisfy a big request.
- Stack allocation ≈ 1 instruction (`addi sp`); `malloc` is a function call that may walk a long list → much slower.

> 💡 Firmware usually avoids `malloc` entirely (static pools / fixed-size buffers) to get deterministic timing and zero fragmentation. Same reason SSD FW pre-allocates its command and buffer pools.
