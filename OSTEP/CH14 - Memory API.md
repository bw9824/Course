# Interlude: Memory API

> Context: CH13 defined the address space; this interlude shows how a C program **allocates and frees** memory in it, and the bugs that come with it. Crux: how to allocate and manage memory correctly?

![OSTEP_CH14_stack_heap|700](Picture/OSTEP_CH14_stack_heap.png)

## 1. Types of Memory
| Type | Managed by | Lifetime |
|---|---|---|
| **Stack** (automatic) | Compiler, implicitly | Freed when the function returns |
| **Heap** | Programmer, explicitly | Until you `free()` it |
```c
void func() {
    int x;                                  // declares an integer on the stack
    int *x2 = (int *) malloc(sizeof(int));  // pointer on the stack, the int itself on the heap
}
```

## 2. malloc()
```c
#include <stdlib.h>
void *malloc(size_t size);
double *d = (double *) malloc(sizeof(double));
```
- Returns a pointer to the new space, or **NULL** on failure.
- `sizeof()` is a **compile-time operator** (not a function call):
```c
int *x = malloc(10 * sizeof(int));
printf("%d\n", sizeof(x));   // 4 or 8 — size of a POINTER, not 40!
int y[10];
printf("%d\n", sizeof(y));   // 40 — static array, the compiler knows its size
```
- Strings: `malloc(strlen(s) + 1)` — **+1 for the end-of-string character**.
- The cast `(int *)` isn't needed in C; it only tells the reader what you mean.

> 💡 **When in doubt, try it out**: write a tiny test program to check how a call behaves.

## 3. free()
```c
int *x = malloc(10 * sizeof(int));
...
free(x);   // no size argument: the library remembers it
```

## 4. Common Errors
| Error | Example / effect |
|---|---|
| **Forgetting to allocate** | `char *dst; strcpy(dst, src);` → **segfault**. Fix: `malloc(strlen(src) + 1)` first, or use `strdup()` |
| **Not allocating enough** (**buffer overflow**) | `malloc(strlen(src))` — one byte short; may "work", silently corrupts memory; classic security hole |
| **Forgetting to initialize** | Read heap memory that was never written → **uninitialized read** (garbage) |
| **Forgetting to free** | **Memory leak** — fatal in long-running programs and the OS itself |
| **Freeing before you're done** | **Dangling pointer** → later use crashes or overwrites valid data |
| **Freeing repeatedly** | **Double free** → undefined behavior (often a crash) |
| **Calling free() incorrectly** | **Invalid free**: passing a pointer that `malloc()` didn't return |

> 💡 **"It compiled" or "it ran" ≠ "it is correct"**. Use tools: **purify**, **valgrind**.

> 💡 **Why no memory is leaked when your process exits**: two levels of management — the **OS** gives memory to processes and takes it all back on exit; `malloc/free` manage memory **inside** the process. A short-lived program that never frees is still "OK" — but freeing is the right habit.

## 5. Underlying OS Support
- `malloc()` / `free()` are **library calls**, not system calls. The library asks the OS for more memory via:
| Call | What it does |
|---|---|
| **`brk` / `sbrk`** | Move the program's **break** (end of the heap) — never call these directly |
| **`mmap()`** | Create an **anonymous** memory region (backed by **swap space**), usable like a heap |

## 6. Other Calls
| Call | Meaning |
|---|---|
| `calloc()` | Allocate **and zero** the memory |
| `realloc()` | Grow/shrink a region: makes a new bigger region, copies the old data, returns the new pointer |
