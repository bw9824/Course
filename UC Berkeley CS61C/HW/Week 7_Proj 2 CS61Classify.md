# Project 2 — CS61Classify (RISC-V)
Part A due Fri 9/25/2026, Part B due Thu 10/8/2026, local (Venus). Notes: [Week 4](../Week%204.md), [Week 5](../Week%205.md) · Lab: [Lab 3](../Lab/Week%205_Lab%203.md), [Lab 4](../Lab/Week%207_Lab%204.md).
- Goal: classify handwritten digits (MNIST) with a tiny neural network, all in RISC-V assembly, following the **calling convention**.
- Tools: `bash test.sh download_tools`; `java -jar tools/venus.jar . -dm` → `mount local vmfs` in Venus. Debug: `cd /vmfs/test-src`, `vdb <test>.s`; add `-mc` / `-mcv` to `test.sh` for memcheck.
- Rules: no `.import` additions, **no `ecall`** (use the provided `exit`, `malloc`, `fopen`… wrappers). Part A: avoid `s` registers.

![CS61C_Proj2_classify_flow|900](Picture/CS61C_Proj2_classify_flow.png)

## Part A
| Task | Function | Args → return | Error (`a0` = code, `j exit`) |
|---|---|---|---|
| 1 | `abs` | a0 = `int *` → |x| written back in place | — |
| 2 | `relu` | a0 = `int *arr`, a1 = n → each x = max(x, 0) in place | n < 1 → **36** |
| 3 | `argmax` | a0 = `int *arr`, a1 = n → a0 = index of max (**smallest index on ties**) | n < 1 → **36** |
| 4 | `dot` | a0, a1 = arrays, a2 = count, a3/a4 = **strides (in elements)** → a0 = Σ a[i·s1]·b[i·s2] | count < 1 → **36**; stride < 1 → **37** |
| 5 | tests only | write `test_…` for the loss functions + `initialize_zero` in `studenttests.py` → **100% coverage** (`bash test.sh coverage`) | malloc fail → **26** |

**Task 1 walkthrough bugs:** the branch was inverted (should skip negation when x ≥ 0: `bge t0 zero done`), and the store used `4(a0)` instead of `0(a0)` (out of bounds — memcheck shows the line).

**`dot` core loop**
```asm
    slli t3 a3 2          # stride1 in bytes
    slli t4 a4 2          # stride2 in bytes
    li   t0 0             # sum
    li   t1 0             # i
loop:
    bge  t1 a2 done
    lw   t5 0(a0)
    lw   t6 0(a1)
    mul  t5 t5 t6
    add  t0 t0 t5
    add  a0 a0 t3         # advance by stride
    add  a1 a1 t4
    addi t1 t1 1
    j    loop
done:
    mv   a0 t0
    jr   ra
```
- Example: [1..9] · [6,1,6,1,…] with stride 1, 9 elements = **170**; stride 2, 5 elements = **150**.

## Part B
| Task | Function | Args → return | Errors |
|---|---|---|---|
| 6 | `matmul` | a0 = A, a1/a2 = A rows/cols, a3 = B, a4/a5 = B rows/cols, a6 = C (pre-allocated) | any dim < 1 or A cols ≠ B rows → **38** |
| 7 | `read_matrix` | a0 = filename, a1 = `int *rows`, a2 = `int *cols` → a0 = heap matrix | malloc **26**, fopen **27**, fclose **28**, fread **29** |
| 8 | `write_matrix` | a0 = filename, a1 = matrix, a2 = rows, a3 = cols | fopen **27**, fclose **28**, fwrite **30** |
| 9 | `classify` | a0 = argc, a1 = argv, a2 = print flag (**0 = print**) → a0 = label | malloc **26**, argc ≠ 5 → **31** |

**`matmul`:** C[i][j] = `dot(&A[i][0], &B[0][j], n = A cols, stride1 = 1, stride2 = B cols)`. After every `dot` call, **all t/a registers are garbage** → keep loop counters and pointers in `s` registers (saved in the prologue).

**Matrix file format:** binary 4-byte ints: rows, cols, then rows × cols elements in **row-major** order (`xxd -e file.bin` to inspect).
- `read_matrix`: fopen(read = 0) → fread 4 B into `*rows`, 4 B into `*cols` → malloc(rows·cols·4) → fread the data → fclose. Compare `fread`'s **byte count** to what you asked for.
- `write_matrix`: rows / cols must first be **stored in memory** (fwrite takes a pointer); fwrite(a2 = count, a3 = element size 4).

**`classify` steps:** read m0, m1, input → h = matmul(m0, input) → relu(h) → o = matmul(m1, h) → write_matrix(o) → label = argmax(o) → print if a2 == 0 → **free everything** (also the matrices and the rows/cols buffers) → return label.
- argv: `argv[1]` m0 (offset 4), `[2]` m1 (8), `[3]` input (12), `[4]` output path (16).
- `test_chain` runs classify **twice** → any leftover calling-convention bug shows up there.

## Venus Library (`a`-register interface)
| Function | Args | Returns |
|---|---|---|
| `malloc` | a0 = bytes | a0 = pointer (0 on failure) |
| `free` | a0 = pointer | — |
| `fopen` | a0 = filename, a1 = 0 read / 1 write | a0 = fd (−1 on failure) |
| `fread` | a0 = fd, a1 = buffer, a2 = bytes | a0 = bytes read |
| `fwrite` | a0 = fd, a1 = buffer, a2 = count, a3 = element size | a0 = items written |
| `fclose` | a0 = fd | a0 = 0 ok, −1 fail |
| `print_int` / `print_char` | a0 | — |
