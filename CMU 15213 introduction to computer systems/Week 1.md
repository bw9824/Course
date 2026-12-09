# Course Overview; Bits, Bytes & Integers; Floating Point

> Context: Week 1 sets up the whole course. Lecture 1 explains *why* a programmer needs to know what is under the abstractions (the "great realities"). Lecture 2 starts at the bottom: how integers are stored as bits and why `int` arithmetic is **not** math arithmetic. Floating point (CS:APP §2.4) is covered here too because Data Lab (L1) has float puzzles. Bootcamps 1–2 (Linux/Git, GDB) are summarized at the end. Labs this week: **L0 C Programming Lab** (out Aug 25) and **L1 Data Lab** (out Aug 27).

## 1. Five Great Realities
| # | Reality | Example |
|---|---|---|
| 1 | `int`s are not integers, `float`s are not reals | `40000 * 40000 = 1600000000`, but `50000 * 50000 = -1794967296` (32-bit `int`). `(1e20 + -1e20) + 3.14 = 3.14`, but `1e20 + (-1e20 + 3.14) = 0` |
| 2 | You've got to know assembly | Debugging, performance tuning, malware / exploits (Bomb Lab, Attack Lab) |
| 3 | Memory matters: RAM is not an unbounded array | Out-of-bounds writes corrupt *other* data → bugs appear far from the cause (Week 3) |
| 4 | Performance is more than asymptotic complexity | Same O(n³) matrix multiply: loop order alone changes speed ~ 20× (Week 5 caches) |
| 5 | Computers do more than execute programs | I/O, networking, concurrency, processes (Weeks 10–15) |

> 💡 Integer arithmetic still obeys **ring** properties (commutative, associative, distributive) → the compiler can reorder it. Float arithmetic does **not** obey associativity → the compiler must be careful.

## 2. From Source to Running Program
![CSAPP_W1_compile_flow|850](HW/Picture/CSAPP_W1_compile_flow.png)

| Phase | Tool | Input → Output | What happens |
|---|---|---|---|
| Pre-process | `cpp` | `.c` → `.i` | expand `#include`, `#define`, remove comments |
| Compile | `cc1` | `.i` → `.s` | C → assembly text |
| Assemble | `as` | `.s` → `.o` | assembly → machine code (relocatable object) |
| Link | `ld` | `.o` + libs → executable | merge objects, resolve symbols (`printf`), fix addresses (Week 4) |

- Useful flags: `gcc -E` (stop after cpp), `-S` (stop after compile), `-c` (stop after assemble), `-Og` (debug-friendly optimization), `-g` (debug info).

## 3. Hardware Organization and the OS
- **Bus → I/O bridge → main memory**; CPU = **PC** (program counter) + **register file** + **ALU**.
- Running `./hello`: shell reads the command → loads code/data from disk to memory (DMA) → CPU executes `main` → string goes memory → register → display.
- Most of the time is spent **moving data**, not computing → caches.

![CSAPP_W1_memory_hierarchy|750](HW/Picture/CSAPP_W1_memory_hierarchy.png)

**OS abstractions** (each one is a later part of the course):

| Abstraction | Hides | Week |
|---|---|---|
| File | I/O devices | 11 |
| Virtual memory | main memory + disk | 6 |
| Process | CPU + memory + I/O | 10 |
| Thread | concurrent flow inside a process | 13–15 |

**Amdahl's law**: speeding up a fraction α of the work by k gives overall speedup `S = 1 / ((1 − α) + α/k)`.
- Example: α = 0.6, k = 3 → S = 1 / (0.4 + 0.2) = **1.67×**. Even k = ∞ only gives 1/0.4 = 2.5×.

## 4. Bits and Bytes
- **Byte** = 8 bits = 2 hex digits (00₁₆ – FF₁₆). Memory is a byte-addressable array.
- **Word size** = pointer size; on x86-64 it is 64 bits (8 bytes).

| C type | 32-bit | x86-64 |
|---|---|---|
| `char` | 1 | 1 |
| `short` | 2 | 2 |
| `int` | 4 | 4 |
| `long` | 4 | **8** |
| `float` | 4 | 4 |
| `double` | 8 | 8 |
| pointer | 4 | **8** |

> ⚠️ The C standard only guarantees `int` ≥ 16 bits. Use `<stdint.h>` (`int32_t`, `uint64_t`) when the width matters; `intN_t` is guaranteed two's complement with no padding bits. **C23** finally requires two's complement for all signed types.

### 4.1 Byte ordering
![CSAPP_W1_endianness|650](HW/Picture/CSAPP_W1_endianness.png)
- x86-64 is **little endian**; network protocols are **big endian** (`htonl`, `ntohl`). ARM/Power/MIPS are bi-endian.
- Reading disassembly: `mov $0x12345678,%eax` is stored as bytes `78 56 34 12`.

## 5. Boolean Algebra and Bit-Level Operations
| Op | C | Meaning per bit |
|---|---|---|
| AND | `&` | 1 if both 1 |
| OR | `\|` | 1 if either 1 |
| XOR | `^` | 1 if different |
| NOT | `~` | flip |

- **Bit vectors as sets**: bit j = 1 ↔ j ∈ A. `&` = intersection, `|` = union, `^` = symmetric difference, `~` = complement.
- **Logical ops** `&&`, `||`, `!` treat any non-zero as true, return 0/1, and **short-circuit** (`p && *p` is a safe null check).
  - `!0x41 = 0x00`, `!!0x41 = 0x01`, `0x69 & 0x55 = 0x41`, `0x69 && 0x55 = 0x01`.

### 5.1 Shifts
| Shift | Fills with | Example x = `1010 0010` |
|---|---|---|
| `x << 3` | 0 on the right | `0001 0000` |
| logical `x >> 2` | 0 on the left (unsigned) | `0010 1000` |
| arithmetic `x >> 2` | **sign bit** (signed; GCC) | `1110 1000` |
- ⚠️ Shift by ≥ word size is **undefined** in C (x86 uses `k mod 64`). Right shift of a negative signed value is implementation-defined (GCC: arithmetic).
- Idiom: `n >> 31` on a 32-bit `int` gives `0` (n ≥ 0) or `-1 = 0xFFFFFFFF` (n < 0) → a "sign mask".
- Idiom (branch-free abs): `mask = n >> 31; abs = (n ^ mask) - mask;` (XOR with −1 = `~n`, then subtracting −1 = +1 → two's-complement negate).

## 6. Integer Encodings
For a w-bit vector x = [x_{w−1} … x₀]:
- **Unsigned**: `B2U(x) = Σ xᵢ·2ⁱ`
- **Two's complement**: `B2T(x) = −x_{w−1}·2^{w−1} + Σ_{i<w−1} xᵢ·2ⁱ` → the top bit has **negative** weight.

![CSAPP_W1_twos_wheel|650](HW/Picture/CSAPP_W1_twos_wheel.png)

| Value | w = 8 | w = 16 | w = 32 | w = 64 |
|---|---|---|---|---|
| UMax | 255 | 65,535 | 4,294,967,295 | 2⁶⁴−1 |
| TMax | 127 | 32,767 | 2,147,483,647 | 2⁶³−1 |
| TMin | −128 | −32,768 | −2,147,483,648 | −2⁶³ |
- `|TMin| = TMax + 1` (asymmetric range) and `UMax = 2·TMax + 1`.
- `−1` is all ones in any width. `−x = ~x + 1` (e.g. 3-bit: 011 (+3) → 100 → **101 (−3)**).
- Why two's complement won: one zero (ones' complement and sign-magnitude both have +0 and −0), and the **same adder** works for signed and unsigned.

### 6.1 Conversion and casting
![CSAPP_W1_t2u_map|750](HW/Picture/CSAPP_W1_t2u_map.png)
- Casting keeps the bits: `T2U(x) = x + 2^w` if x < 0, else x.
- **In a mixed expression, signed is converted to unsigned** (this includes `<`, `>`, `==`).

| Expression (32-bit) | Type | Result |
|---|---|---|
| `0 == 0U` | unsigned | 1 |
| `-1 < 0` | signed | 1 |
| `-1 < 0U` | unsigned | **0** |
| `2147483647 > -2147483647-1` | signed | 1 |
| `2147483647U > -2147483647-1` | unsigned | **0** |
| `-1 > -2` | signed | 1 |
| `(unsigned)-1 > -2` | unsigned | 1 |

> ⚠️ Classic bugs:
> - `for (int i = n-1; i - sizeof(char) >= 0; i--)` never ends: `sizeof` is `size_t` (unsigned), so the condition is always true.
> - `for (unsigned i = cnt-2; i >= 0; i--)` never ends. Safe unsigned countdown: `for (size_t i = cnt-2; i < cnt; i--)` (stops when i wraps to a huge value).
> - Passing a negative length to `memcpy(void *, const void *, size_t n)` → huge copy (a real FreeBSD `getpeername` bug).

### 6.2 Extension and truncation
- **Sign extension** (signed, w → w+k): copy the sign bit k times. Value is preserved. `short -12345 (0xCFC7) → int 0xFFFFCFC7`.
- **Zero extension** for unsigned.
- **Truncation** (w+k → w): drop high bits = `mod 2^w`. For signed, the result is re-interpreted (e.g. `(char)200 = −56`).
- C: `(int)(unsigned short)x` = zero-extend, `(unsigned)(short)x` = sign-extend first, then reinterpret.

## 7. Integer Arithmetic
### 7.1 Addition
- Unsigned: `UAdd(u, v) = (u + v) mod 2^w` — overflow iff result `< u`.
- Two's complement: same bits as unsigned add. **Positive overflow**: pos + pos → neg. **Negative overflow**: neg + neg → pos (or 0).
```c
int tadd_ok(int x, int y) {          // CS:APP Exercise 2.30
    int sum = x + y;                 // (wraps in practice; UB in ISO C!)
    int neg_over = x <  0 && y <  0 && sum >= 0;
    int pos_over = x >= 0 && y >= 0 && sum <  0;
    return !neg_over && !pos_over;
}
```
- Overflow ⇔ the sum's sign differs from **both** operands: `((x ^ sum) & (y ^ sum)) < 0`.
> ⚠️ Signed overflow is **undefined behavior** in C. The compiler may assume it never happens (e.g. optimize `x + 1 > x` to `1`). Use `-fwrapv` or `__builtin_add_overflow`.

### 7.2 Negation, multiplication, shifts
- `TNeg(TMin) = TMin` (no positive counterpart).
- Multiplication keeps the low w bits of the 2w-bit product; signed and unsigned give the **same low bits**.
- `u << k` = `u * 2^k` (both signed and unsigned). Compilers turn `x * 12` into `(x << 3) + (x << 2)` or `lea`.
- `u >> k` = `⌊u / 2^k⌋` for unsigned.
- Signed `x >> k` rounds toward **−∞**, but C division rounds toward **0** → for negative x add a bias: `(x + (1 << k) - 1) >> k`.

| x | x >> 4 | x / 16 (C) | biased |
|---|---|---|---|
| −15213 | −951 (rounds down) | −950 | −950 |

### 7.3 When to use unsigned
- Modular arithmetic, bit sets, sizes (`size_t`), and protocols. Otherwise prefer signed: unsigned bugs are silent.

## 8. Floating Point (CS:APP §2.4)
- Fractional binary: `bᵢ … b₁b₀ . b₋₁ b₋₂ …` = Σ bᵢ·2ⁱ. Only numbers `x / 2^k` are exact → `0.1₁₀ = 0.000110011[0011]…₂` is **not** representable.

![CSAPP_W1_float_layout|800](HW/Picture/CSAPP_W1_float_layout.png)

### 8.1 Encoding example
`15213.0₁₀ = 11101101101101₂ = 1.1101101101101₂ × 2¹³`
- M = 1.1101101101101 → frac = `11011011011010000000000` (23 bits)
- E = 13 → exp = 13 + 127 = 140 = `10001100`
- Bits: `0 10001100 11011011011010000000000` = **0x466DB400**

### 8.2 Tiny 8-bit float (s=1, exp=4, frac=3, bias=7) — the Data Lab way of thinking
| s exp frac | E | Value |
|---|---|---|
| 0 0000 001 | −6 | 1/8 × 1/64 = 1/512 (smallest denorm) |
| 0 0000 111 | −6 | 7/512 (largest denorm) |
| 0 0001 000 | −6 | 8/512 (smallest norm) |
| 0 0110 111 | −1 | 15/16 |
| 0 0111 000 | 0 | 1 |
| 0 1110 111 | 7 | 240 (largest norm) |
| 0 1111 000 | — | +∞ |
- Smooth transition: largest denorm 7/512 → smallest norm 8/512. That is why denorm uses `E = 1 − bias` instead of `−bias`.

### 8.3 Properties
- `+0` is all zeros → integer compare works for zero; floats are ordered like sign-magnitude integers (careful with −0 and NaN).
- Rounding: default **round-to-even** (round half to the nearest even LSB). `1.0100₂` → `1.01`, `1.0110₂` → `1.10` (to 2 frac bits).
- Not associative: `(3.14 + 1e10) - 1e10 = 0`, `3.14 + (1e10 - 1e10) = 3.14`. Not distributive. Every element except ∞/NaN has an additive inverse.
- Casting: `int → double` exact; `int → float` may round; `double/float → int` truncates toward 0, out-of-range gives `TMin` (x86 "integer indefinite").

> 💡 Real-world example (HackMD notes): a "computer counterexample" to Fermat's Last Theorem, `3987¹² + 4365¹² = 4472¹²`, only works because a calculator keeps ~10 digits; the sides differ by about 2 × 10⁻¹¹ relative.

## 9. Bootcamps 1–2: Linux, Git, GDB essentials
| Task | Command |
|---|---|
| Connect to course machine | `ssh andrewid@shark.ics.cs.cmu.edu` |
| Unpack handout | `tar xvf datalab-handout.tar` |
| Commit often | `git add -A && git commit -m "msg" && git push` |
| Find text | `grep -rn "pattern" .` |
| Manual | `man 2 read` (section 2 = syscalls, 3 = libc) |

**GDB cheat sheet** (Bomb Lab will need all of these):
| Command | Effect |
|---|---|
| `gdb ./prog`, `run args` | start |
| `break fn` / `break *0x4011a0` | breakpoint at function / address |
| `stepi` / `nexti` | one instruction (into / over calls) |
| `disas` | disassemble current function |
| `info registers`, `p $rax`, `p/x $rsp` | registers |
| `x/8xg $rsp`, `x/s 0x402400` | examine memory (8 giant words hex, string) |
| `bt`, `frame 1` | backtrace |
| `layout asm`, `layout regs` | TUI views |
