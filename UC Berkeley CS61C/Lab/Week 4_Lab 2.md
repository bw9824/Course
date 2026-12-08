# Lab 2 — C Debugging (gdb / cgdb, Valgrind)
Due Tue 9/15/2026, on the hive. Exercises build on each other — do them in order. Notes: [Week 2](../Week%202.md) §10.

## Exercise 1 — Compiler Warnings
**Q:** `gcc -o ex1_compiler_warnings ex1_compiler_warnings.c` gives 3 warnings. Fix them.
**Ans:** First one: a `char` assigned to a `char *` (line 13). Fix → recompile → fix the other two. **Warnings are cheap bugs — fix them before running.**

## Exercise 2 — Intro to GDB (`ex2_commands.txt`)
```bash
gcc -g -o pwd_checker test_pwd_checker.c pwd_checker.c
cgdb pwd_checker                     # the EXECUTABLE, not the .c file
```
| Command | Meaning |
|---|---|
| `start` | run and stop at the first line of `main` |
| `next` / `n` | run one line, **step over** calls |
| `step` / `s` | step **into** a call |
| `finish` / `fin` | run until the current function returns |
| `print` / `p x` | print a variable |
| `quit` / `q` | exit |
**Recorded sequence:** `start` → `next` (over `printf`) → `next` to the `check_password` call → `step` into it → `step` into `check_lower` → `print password` → `finish` → `step` into `check_length` → `next` to its last line → print the return value (false) and `length` → `quit`.
- Bug found: **line 24 in `check_length`** has a logic error. Fix, recompile — it now fails in `check_number` (Ex 3).

## Exercise 3 — More GDB (`ex3_commands.txt`)
| Command | Meaning |
|---|---|
| `break check_number` | breakpoint by **function name** |
| `b 31 if letter == '0'` | conditional breakpoint |
| `run` / `continue` | run / resume until the next breakpoint |
| `backtrace` / `bt` | show the call stack |
**Recorded sequence:** `break check_number` → `run` → `step` into `check_range` → `backtrace` → `b 31 if letter == '0'` → `continue` → `p letter` (`48 '0'`) → `p is_in_range` (false ✘) → `p lower` (`\000`) → `p upper` (`\t`) → `quit`.
**Ans:** `lower` = 0 and `upper` = 9 are the **integers** 0 and 9, not the **characters** `'0'` (48) and `'9'` (57) → fix the call: `check_range(letter, '0', '9')`.

## Exercise 4 — Debug on your own
**Q:** `check_upper` returns false even with an uppercase letter.
**Ans:** The lab's hint: the bug may not be inside `check_upper` — check **how it is called** (the caller and the arguments it passes). Method: `break check_upper`, `run`, `bt`, `print` each argument and compare with what the function expects.

## Exercise 5 — Segfaults (`ex5_answers.txt`)
```bash
gcc -g -o ex5_segfault ex5_segfault.c && cgdb ex5_segfault
(gdb) run          # crashes
(gdb) bt           # read the function name and line number from the top frame
```

## Valgrind Walkthrough (`bork.c`)
- **Bohrbug** = reproducible; **Heisenbug** = changes when you look (usually memory misuse in C).
- `./bork hello` prints garbage, length 21 instead of 7.
- First Valgrind error: *Invalid read of size 1* in `strlen` ← `make_Str` ← `translate_to_bork` ← `main`.
  - Root cause: `alloc_str` allocates `len` bytes, no room for `'\0'` → allocate **`len + 1`** and set `data[len] = '\0'`.
- Then: *8 bytes definitely lost* from `alloc_str` via `concat` → `free_Str(dest_str)` before `main` returns. Don't free `src_str` (its data is `argv`, not heap).
- Goal: *All heap blocks were freed — no leaks are possible*, 0 errors.
- ⚠️ Fix the **first** Valgrind error first; later ones are often consequences. Use `--leak-check=full` for leak details.

## Exercise 6 — Valgrind Quiz
- Match 7 Valgrind outputs to their bugs (invalid read/write, use of uninitialised value, invalid free, leak…).

## Exercise 7 — Vector (optional)
**Q:** Why is `bad_vector_new()` wrong?
**Ans:** It returns a pointer to a vector **on its own stack frame**, which is gone after it returns.
- `vector_new()` → `malloc` the struct, **`calloc`** the data (entries must start at 0); `vector_delete()` → free data, then the struct.

## Exercise 8 — Memory Leaks
**Q:** `ex8_double_pointers.c`: Valgrind shows 4 allocs / 3 frees, one 16-byte block lost (a `Student`), allocated in `main` line 31.
**Ans:** Free that `Student` (and anything it owns) before returning → *no blocks in use at exit*.

## GDB Troubleshooting
| Symptom | Fix |
|---|---|
| Lines skipped / wrong | source newer than binary → recompile with `-g` |
| "not in executable format" | you opened the `.c` file |
| switch window in cgdb | `i` → console, `Esc` → code |
| garbled screen | `Ctrl-L` |
- Also useful: `info locals`, `commands N … end` (auto-print at breakpoint N).
