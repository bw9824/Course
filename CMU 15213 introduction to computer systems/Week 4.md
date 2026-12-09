# Linking; Design and Debugging; Bootcamp 3 (GCC & Build Automation)

> Context: So far every program was one `.c` file. Real programs are built from many object files and libraries; the **linker** glues them together (Linking lecture, CS:APP ch. 7). The **Design and Debugging** lecture is about working method: how to find bugs scientifically and write code others (and future you) can read — style counts in every 15-213 lab. Bootcamp 3 covers `gcc` flags and `make`. **Attack Lab (L3)** goes out Sep 15; Bomb Lab is due Sep 15.

## 1. Why Linkers?
| Reason | Explanation |
|---|---|
| **Modularity** | program = many small source files; libraries of common functions (`libc`, `libm`) |
| **Efficiency (time)** | change one file → recompile only it, then relink |
| **Efficiency (space)** | libraries: only the functions you use end up in the executable (static) or in memory (shared) |

![CSAPP_W4_static_linking|800](HW/Picture/CSAPP_W4_static_linking.png)

## 2. Object Files
| Type | Produced by | Example |
|---|---|---|
| **Relocatable** (`.o`) | assembler | `main.o` — can be combined with others |
| **Executable** (`a.out`) | linker | can be copied into memory and run |
| **Shared** (`.so`, Windows `.dll`) | linker with `-shared` | loaded at load-time or run-time |
- All three use **ELF** (Executable and Linkable Format) on Linux.

![CSAPP_W4_elf|650](HW/Picture/CSAPP_W4_elf.png)

## 3. Symbols and Symbol Resolution
| Symbol kind | Example | In `.symtab`? |
|---|---|---|
| **Global** (defined here, usable elsewhere) | non-`static` functions and globals | yes |
| **External** (used here, defined elsewhere) | `extern int buf[];`, calling `printf` | yes (UNDEF) |
| **Local** (only this module) | `static` functions / globals | yes (but local) |
| Local **non-static** C variables | `int i;` inside a function | **no** — they live on the stack |

```c
int sum(int *a, int n);           // external reference → resolved by linker
int array[2] = {1, 2};            // global, initialized → .data
int main(int argc, char **argv) {
    int val = sum(array, 2);      // val: stack, not a symbol
    return val;
}
```
- Inspect with `readelf -s main.o` or `nm main.o` (`T` text, `D` data, `B` bss, `U` undefined, `t/d/b` local).

### 3.1 Local static variables
```c
int f() { static int x = 0; return x; }    // symbol x.1721
int g() { static int x = 1; return x; }    // symbol x.1724 (unique names)
```

### 3.2 Strong vs weak symbols — duplicate definitions
- **Strong**: functions and **initialized** globals. **Weak**: **uninitialized** globals (or `__attribute__((weak))`).

| Rule | Result |
|---|---|
| 1. Multiple strong symbols with the same name | **link error** |
| 2. One strong + weak ones | pick the strong |
| 3. Only weak ones | pick an arbitrary one (`gcc -fno-common` → error, the GCC ≥ 10 default) |

> ⚠️ Nightmare case: `int x = 7; int y = 5;` in p1.c and `double x;` in p2.c. A write to `x` (8 bytes) in p2 overwrites **y** as well. No error, just wrong values far away.
- Advice: avoid globals; use `static` when you can; initialize what you define; use `extern` for references; put `extern` declarations in **one header** included everywhere.

## 4. Relocation
1. Merge same-type sections (all `.text` together, all `.data` together).
2. Assign run-time addresses to every section and symbol.
3. Patch each reference using **relocation entries**:
```
0000000000000000 <main>:
   4: be 02 00 00 00        mov  $0x2,%esi
   9: bf 00 00 00 00        mov  $0x0,%edi       # %edi = &array
                     a: R_X86_64_32 array        # relocation entry
   e: e8 00 00 00 00        callq 13 <main+0x13> # sum()
                     f: R_X86_64_PC32 sum-0x4    # PC-relative
```
- After linking (`objdump -d prog`): `mov $0x601018,%edi` and `callq 4004e8 <sum>`. For PC-relative: `target = ADDR(sum) − (ADDR(ref) + 4)`, because `%rip` already points to the next instruction.

### 4.1 Loading
- `execve` → loader maps the **read-only code segment** (`.init .text .rodata`) and **read/write data segment** (`.data .bss`) into memory, sets up heap/stack, jumps to `_start` → `__libc_start_main` → `main`.

## 5. Libraries
### 5.1 Static libraries (`.a` archives)
```
gcc -c addvec.c multvec.c
ar rs libvector.a addvec.o multvec.o
gcc -static -o prog main.o ./libvector.a      # only addvec.o is copied in
```
**Linker algorithm** (left to right on the command line): keep a set of unresolved references; an archive member is pulled in only if it defines something currently unresolved.

> ⚠️ **Order matters**: libraries go **after** the objects that use them. `gcc -L. libtest.o -lmine` works; `gcc -L. -lmine libtest.o` fails with "undefined reference" because when `libmine.a` was scanned nothing needed it yet.

### 5.2 Shared libraries
- Problems with static: duplicated code in every executable and in memory; a libc bug fix needs relinking everything.
![CSAPP_W4_dynamic_linking|850](HW/Picture/CSAPP_W4_dynamic_linking.png)
- **PIC** (position-independent code, `-fpic`): uses the **GOT** (global offset table) for data and the **PLT** (procedure linkage table) for calls, with **lazy binding** (first call goes through the dynamic linker, later calls jump directly).
- `ldd prog` lists shared-lib dependencies.

### 5.3 Run-time linking
```c
#include <dlfcn.h>
void *handle = dlopen("./libvector.so", RTLD_LAZY);
void (*addvec)(int *, int *, int *, int) = dlsym(handle, "addvec");
addvec(x, y, z, 2);
dlclose(handle);
```
Uses: plug-ins, high-performance web servers, updating a library without restarting.

## 6. Library Interpositioning
Intercept calls to a library function (e.g. count `malloc`/`free` calls, find leaks):

| When | How |
|---|---|
| Compile time | `#define malloc(size) mymalloc(size)` via `-I.` with your own `malloc.h` |
| Link time | `gcc -Wl,--wrap,malloc` → calls go to `__wrap_malloc`, real one is `__real_malloc` |
| Load / run time | `LD_PRELOAD="./mymalloc.so" ./prog`, inside use `dlsym(RTLD_NEXT, "malloc")` |
- Malloc Lab's checker and tools like Valgrind use the same idea.

## 7. Debugging
**Terms**: a **defect** (bug in the code) → causes an **infection/error** (wrong program state) → may cause a visible **failure**. Debugging = work backwards from failure to defect.

![CSAPP_W4_scientific_debugging|650](HW/Picture/CSAPP_W4_scientific_debugging.png)

| Practice | Why |
|---|---|
| Reproduce first; shrink the input | a small failing case is half the fix |
| Write down hypotheses and results | avoids repeating experiments |
| Check assumptions with `assert` / invariant checkers (`mm_checkheap` in Malloc Lab) | catch the infection early, near the defect |
| Explain the code out loud ("rubber duck") | mental model ≠ actual code |
| Compile with `-Wall -Wextra -Werror`, run sanitizers | let tools find defects for you |

**Tools**
| Tool | Finds |
|---|---|
| `gdb` (`watch var`, `bt`, conditional breakpoints `break f if x==3`) | where state goes wrong |
| `valgrind --leak-check=full` | leaks, invalid read/write, use of uninitialized |
| `-fsanitize=address` (ASan) | out-of-bounds, use-after-free (fast, compiled in) |
| `-fsanitize=undefined` (UBSan) | signed overflow, bad shifts |
| `-fsanitize=thread` (TSan) | data races (Proxy/SFS labs) |
| Static analyzers (clang-tidy) | unused values, unreachable code, leaks, null pointers, interface misuse |

## 8. Design and Code Style
- **Manage complexity**: small functions with one job; hide data behind an interface (`queue_t` in L0); avoid copy-paste (one fix, one place).
- **Naming**: descriptive for wide scope (`free_list_head`), short for small scope (`i`); constants as `#define`/`enum`, no magic numbers (`0x1f` → `ALLOC_MASK`).
- **Comments**: explain *why* and invariants, not what the code literally does. Each function: purpose, args, return, preconditions.
- **Error handling**: check every system call return (`if (fork() < 0) unix_error("fork")`). CS:APP's `csapp.c` wrappers (`Fork`, `Malloc`) do this.
- 15-213 style grading: consistent formatting (`clang-format`), no globals unless needed, modular code, header comments.

## 9. Bootcamp 3: GCC and Make
| Flag | Meaning |
|---|---|
| `-Wall -Wextra -Werror` | warnings, treat as errors |
| `-g` / `-Og` / `-O2` | debug info / debug-friendly opt / full opt |
| `-std=c99`, `-D DEBUG` | language standard, define macro |
| `-I dir`, `-L dir`, `-lname` | include path, lib path, link `libname` |
| `-c`, `-S`, `-E`, `-o out` | stop at .o / .s / .i, output name |

```make
CC = gcc
CFLAGS = -Wall -Werror -Og -g
OBJS = main.o queue.o

prog: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^      # $@ = target, $^ = all deps

%.o: %.c queue.h
	$(CC) $(CFLAGS) -c $<         # $< = first dep

clean:
	rm -f prog *.o
.PHONY: clean
```
- `make` rebuilds a target only when a dependency is **newer** (timestamps) → incremental builds.
