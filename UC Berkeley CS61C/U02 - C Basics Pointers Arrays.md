# U02 - C Basics, Pointers, Arrays

## Big Picture
- C is "portable assembly": compiled (not interpreted), close to the machine, **no safety net**.
- Key ideas: **pointers = addresses**, arrays decay to pointers, strings are `char` arrays ending in `'\0'`.

---

## 1. C vs Java / Python
| | C | Java / Python |
|---|---|---|
| Execution | Compiled to machine code | JVM bytecode / interpreted |
| Memory | Manual (`malloc` / `free`) | Garbage collected |
| Types | Weak, sizes machine-dependent | Strong / dynamic |
| Undefined behavior | Yes (lots) | Mostly exceptions |

## 2. Types and Sizes (typical 32-bit RISC-V / RV32)
| Type | Size |
|---|---|
| `char` | 1 B |
| `short` | 2 B |
| `int` | 4 B |
| `long` | 4 B (RV32) / 8 B (RV64) |
| pointer | 4 B (RV32) / 8 B (RV64) |
- Use `<stdint.h>`: `uint8_t`, `int32_t`, `uint64_t` → explicit widths (standard in firmware).

## 3. Pointers
```c
int x = 5;
int *p = &x;     // p holds address of x
*p = 7;          // dereference: x is now 7
int **pp = &p;   // pointer to pointer
```
- `&` = address-of, `*` = dereference.
- **C passes by value** → to modify a caller's variable, pass a pointer.
```c
void swap(int *a, int *b) { int t = *a; *a = *b; *b = t; }
```
- `NULL` deref → segfault. Uninitialized pointer → garbage address (worse: may not crash).

### Pointer Arithmetic
- `p + 1` advances by **`sizeof(*p)`** bytes, not 1 byte.
```c
int arr[4] = {1, 2, 3, 4};
int *p = arr;        // arr decays to &arr[0]
*(p + 2) == arr[2];  // true — a[i] is defined as *(a + i)
```

## 4. Arrays
- `int a[10];` → contiguous block, **no bounds checking**.
- `sizeof(a)` = 40 inside the declaring scope, but when passed to a function it's just a pointer → `sizeof` = 4/8. **Always pass the length.**
```c
int sum(int *a, int n);   // same as int sum(int a[], int n)
```
- Array name is **not** an lvalue: `a = p;` ❌

## 5. Strings
- `char s[] = "abc";` → 4 bytes: `'a' 'b' 'c' '\0'`.
- `strlen` counts until `'\0'` (excludes it).
```c
int my_strlen(char *s) { int n = 0; while (*s++) n++; return n; }
```
- `char *s = "abc";` → points to **read-only** string literal; writing to it is UB.

## 6. Structs
```c
typedef struct node {
    int val;
    struct node *next;
} node_t;
node_t *n = ...;
n->val = 3;          // same as (*n).val
```
- `sizeof(struct)` may include **padding** for alignment (e.g., `{char c; int i;}` → 8 B).

## 7. Endianness
- **Little endian** (RISC-V, x86): least significant byte at lowest address.
- `int x = 0x12345678` at addr 0x100 → bytes `78 56 34 12` at 0x100–0x103.

> 💡 Firmware angle: NVMe / PCIe structures are little endian; network byte order is big endian (`htonl`).

## 8. Function Pointers
```c
int (*op)(int, int) = &add;
int r = op(2, 3);
```
- Used for callbacks / dispatch tables (common in firmware command handlers).
