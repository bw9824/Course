# Lab 1 — C
Due Tue 9/8/2026, on the hive. Notes: [Week 2](../Week%202.md).
- `git pull origin main` then `git pull starter main` (add the `starter` remote if missing).
- Every exercise = "fill in the blanks", compile, run, check the output makes sense. Hard-coding the expected output loses points.

## Exercise 1 — Hello
```bash
gcc -o ex1_hello ex1_hello.c && ./ex1_hello     # print "Hello 61C"
```
- Editing the `.c` file changes nothing until you **recompile**; `./` is required to run a file in the current directory.

## Exercise 2 — Pointers and Functions
- To change a caller's variable: pass `&var`, and write through `*p` inside the function (C is pass-by-value).
- After `p += 2` on an `int *`, the address moved **8 bytes**; dereferencing it now is undefined behavior.

## Exercise 3 — Arrays
- Array of `int8_t`: `&arr[2]` is **2 bytes** after `&arr[0]` (1 byte per element).
- An array passed to a function carries no length → pass it separately.

## Exercise 4 — Pointer Arithmetic
- Same as Ex 3 with a different element type → the gap to index 2 is `2 × sizeof(type)`.
- `ptr + n` = address + `n × sizeof(*ptr)` (e.g., `int *` + 5 → +20 bytes).

## Exercise 5 — Strings
- Buffer size = characters **+ 1** for `'\0'`. A string literal already includes its `'\0'`.
- `strlen` excludes `'\0'`; `strcpy` copies it.
- `char *s = "Hello";` → read-only (writing = segfault); `char s[] = "hello";` → writable stack copy.

## Exercise 6 — Structs
```c
typedef struct { int id; char *name; } Student;   // typedef: write Student instead of struct ...
Student s = {61, "Oski"};
Student *sp = &s;
sp->id = 62;                                       // same as (*sp).id
```

## Common Segfault Causes
| Cause | Example |
|---|---|
| Out-of-bounds index | `arr[10]` on a 10-element array |
| NULL / garbage pointer | uninitialized `int *p; *p = 1;` |
| Writing to read-only memory | modifying a string literal |
- Macros: always parenthesize arguments: `#define min(X, Y) ((X) < (Y) ? (X) : (Y))`.
