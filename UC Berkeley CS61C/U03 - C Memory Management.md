# U03 - C Memory Management

## Big Picture
- A C program's address space has **4 regions**: code, static, heap, stack.
- Heap is managed manually with `malloc` / `free` → common source of bugs.
- OS-level view: [[CH13 - Address Spaces]], [[CH14 - Memory API]], [[CH17 - Free-Space Management]].

---

## 1. Memory Layout
```
 ~ 0xFFFF_FFFF  ┌──────────────┐
                │    Stack     │  local vars, grows ↓
                │      ↓       │
                │              │
                │      ↑       │
                │    Heap      │  malloc, grows ↑
                ├──────────────┤
                │ Static data  │  globals, static vars, string literals
                ├──────────────┤
                │    Code      │  program text (read-only)
 ~ 0x0000_0000  └──────────────┘
```
| Region | Lifetime | Allocated by |
|---|---|---|
| Code | whole program | loader |
| Static | whole program | loader |
| Heap | until `free` | `malloc` / `calloc` / `realloc` |
| Stack | until function returns | compiler (move `sp`) |

## 2. Heap API
```c
int *a = malloc(n * sizeof(int));   // uninitialized
int *b = calloc(n, sizeof(int));    // zeroed
a = realloc(a, 2 * n * sizeof(int)); // may move! keep return value
free(a); a = NULL;
```
- Always check `malloc` returns non-NULL.
- `realloc` may copy to a new address → old pointer is invalid.

## 3. Common Memory Bugs
| Bug | Example | Effect |
|---|---|---|
| Returning pointer to stack var | `int *f() { int x; return &x; }` | Dangling pointer |
| Use after free | `free(p); *p = 1;` | Corruption |
| Double free | `free(p); free(p);` | Heap corruption |
| Memory leak | lose last pointer to block | Memory grows |
| Off-by-one / overflow | `a[n]` | Overwrites neighbor |
| Freeing non-heap | `free(&x)` | Crash |
| Uninitialized read | `int x; printf("%d", x);` | Garbage |
- Tool: **Valgrind** (`valgrind --leak-check=full ./prog`), or `-fsanitize=address`.

## 4. How malloc Works (sketch)
- Heap = list of **free blocks**, each with header (size, next).
- Policies: **first-fit**, **next-fit**, **best-fit** (trade speed vs fragmentation).
- `free` coalesces adjacent free blocks to fight **external fragmentation**.
- Slab / buddy allocators in real systems.

> 💡 Firmware typically avoids `malloc` entirely (static pools / fixed-size buffers) to get deterministic timing and no fragmentation.

## 5. Stack Frames
- Each call pushes a frame: return address, saved registers, locals, args beyond registers.
- Details in RISC-V: [[U06 - RISC-V Procedures and Calling Convention]].
