# U06 - RISC-V Procedures and Calling Convention

## Big Picture
- Functions need: pass args, transfer control, get storage, return value, return control.
- **Calling convention** = rules so separately compiled functions can call each other.
- Kernel view of the same thing: [[LEC05 - Calling Conventions and Stack Frames RISC-V]].

---

## 1. Six Steps of a Call
1. Caller puts args in `a0`–`a7` (more on the stack).
2. Caller `jal ra, func` → `ra = pc + 4`, jump.
3. Callee allocates a stack frame (`addi sp, sp, -N`).
4. Callee does the work.
5. Callee puts return value in `a0` (`a1`).
6. Callee restores and `ret` (`jalr x0, 0(ra)`).

## 2. Caller-saved vs Callee-saved
| | Registers | Rule |
|---|---|---|
| **Callee-saved** (preserved) | `sp`, `s0`–`s11` | If the callee uses them, it must save/restore them |
| **Caller-saved** (not preserved) | `ra`, `t0`–`t6`, `a0`–`a7` | Callee may overwrite → caller saves if it needs them after the call |

> 💡 Mental model: **`s` = "safe" across calls**, `t` = "temporary", `a` = argument/clobbered.

## 3. Stack
- Grows **down**; `sp` points to the last used word. 16-byte aligned (RISC-V ABI).
```asm
func:
    addi sp, sp, -12   # prologue
    sw   ra, 8(sp)
    sw   s0, 4(sp)
    sw   s1, 0(sp)
    # ... body uses s0, s1, may call other functions ...
    lw   s1, 0(sp)     # epilogue
    lw   s0, 4(sp)
    lw   ra, 8(sp)
    addi sp, sp, 12
    ret
```
- **Leaf function** (calls nothing) doesn't need to save `ra`.

## 4. Example: Recursive Factorial
```c
int fact(int n) { return n <= 1 ? 1 : n * fact(n - 1); }
```
```asm
fact:
    addi sp, sp, -8
    sw   ra, 4(sp)
    sw   a0, 0(sp)       # save n (caller-saved, we need it after call)
    li   t0, 1
    bgt  a0, t0, recurse
    li   a0, 1
    addi sp, sp, 8
    ret
recurse:
    addi a0, a0, -1
    jal  ra, fact        # a0 = fact(n-1)
    lw   t1, 0(sp)       # restore n
    lw   ra, 4(sp)
    addi sp, sp, 8
    mul  a0, t1, a0      # needs RV32M
    ret
```

## 5. Common Bugs (Proj 2)
| Bug | Symptom |
|---|---|
| Forgot to save `ra` before nested `jal` | Infinite loop / return to wrong place |
| Used `t` register after a call | Value randomly changes |
| Overwrote `s` register without saving | Caller breaks (hard to find) |
| `sp` not restored | Crash later, far from bug |

> 💡 CS61C provides a **calling convention checker** in Venus (`-cc` flag) — great for catching these.
