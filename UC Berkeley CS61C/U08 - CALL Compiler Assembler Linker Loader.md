# U08 - CALL: Compiler, Assembler, Linker, Loader

## Big Picture
- How does `foo.c` become a running process?
```
foo.c ──Compiler──► foo.s ──Assembler──► foo.o ─┐
                                                 ├─Linker──► a.out ──Loader──► running process
lib.o / libc.a ──────────────────────────────────┘
```
- Interpretation (Python) vs translation (C): translation is faster at run time; interpretation is easier to debug / more portable.

---

## 1. Compiler
- Input: high-level (C). Output: **assembly** (may contain pseudo-instructions).
- Does parsing, optimization (`-O0` … `-O3`), register allocation.

## 2. Assembler
- Input: `.s`. Output: **object file** `.o` (machine code + metadata).
- Tasks:
  - Read **directives**: `.text`, `.data`, `.globl sym`, `.word`, `.string`.
  - Expand **pseudo-instructions** (`li`, `la`, `mv`, `j`).
  - Produce machine code.
- **Two passes**: pass 1 records label addresses (forward references), pass 2 emits code.

### Object File Contents
| Section | Contents |
|---|---|
| Header | sizes and positions of other parts |
| Text | machine code |
| Data | static data in binary |
| **Relocation table** | instructions/data that depend on **absolute addresses** (fix later) |
| **Symbol table** | labels this file defines (`.globl`) or references |
| Debug info | for `gdb` |
- Standard format: **ELF**.

### What Needs Relocation?
| Item | Resolved by assembler? |
|---|---|
| PC-relative branch within same file (`beq`, `jal` to local label) | ✅ Yes |
| `jal` to external function | ❌ → relocation entry |
| Absolute address of static data (`la`, `lui`+`addi`) | ❌ → relocation entry |

## 3. Linker
- Input: multiple `.o` + libraries. Output: **executable**.
1. Concatenate text segments, concatenate data segments.
2. Resolve references using **symbol tables** of all files.
3. Patch every entry in the **relocation tables** with real addresses.
- **Static linking**: library code copied into the executable (big, self-contained).
- **Dynamic linking** (`.so` / `.dll`): resolved at load/run time → smaller binaries, shared memory, but version issues ("DLL hell").

## 4. Loader
- Part of the OS (`exec`). Steps:
1. Read header, create address space (text + data + stack).
2. Copy instructions and data into memory.
3. Put args (`argc`, `argv`) on the stack.
4. Init registers (most to 0, `sp` to stack top).
5. Jump to start routine → calls `main` → on return calls `exit`.
- xv6 version: `exec()` in [[LEC03 - OS Organization and System Calls]] / [[LEC06 - Isolation and System Call Entry Exit]].

## 5. Example Walkthrough
```c
// hello.c
#include <stdio.h>
int main() { printf("Hello %d\n", 42); return 0; }
```
- Compiler: `la a0, str` / `li a1, 42` / `call printf` (pseudo).
- Assembler: `la` → `auipc`+`addi` (relocation: str address), `call printf` → `auipc`+`jalr` (relocation: external symbol).
- Linker: places `str` in data, finds `printf` in libc, patches both.
- Loader: maps it, starts at `_start`.

> 💡 Firmware angle: no loader — a **linker script** (`.ld`) fixes where text/data/bss go in flash/SRAM, and boot code copies `.data` from flash to RAM and zeroes `.bss` before `main`.
