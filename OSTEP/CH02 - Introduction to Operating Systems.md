# Introduction to Operating Systems

> Context: A running program just **fetches → decodes → executes** instructions (von Neumann model). The OS is the software that makes it easy to run many programs, share memory and use devices, correctly and efficiently. The whole book is built on three "easy pieces": **Virtualization**, **Concurrency**, **Persistence**.

![OSTEP_CH02_os_overview|700](Picture/OSTEP_CH02_os_overview.png)

## 1. What the OS Does
| Role | Meaning |
|---|---|
| **Virtual machine** | Turns a physical resource (CPU, memory, disk) into a more general, easier-to-use **virtual** form → **virtualization** |
| **Standard library** | Exposes a few hundred **system calls** that apps call (run programs, access memory/devices) |
| **Resource manager** | Decides who gets the CPU, memory and disk, and when |
- Crux: **how to virtualize resources?** (mechanisms + policies, and what hardware support is needed).

## 2. Virtualizing the CPU
```c
// cpu.c (Fig 2.1): spin ~1 s, print the argument, forever
int main(int argc, char *argv[]) {
    char *str = argv[1];
    while (1) { Spin(1); printf("%s\n", str); }
}
```
```
prompt> ./cpu A & ./cpu B & ./cpu C & ./cpu D &     (Fig 2.2: A B D C A B D C ...)
```
- One CPU, but all four appear to run at once → illusion of **many virtual CPUs**.
- Raises **policy** questions: if two programs want to run at the same time, which one runs? → scheduling (CH07–CH10).

## 3. Virtualizing Memory
```c
// mem.c (Fig 2.3)
int *p = malloc(sizeof(int));
printf("(%d) address pointed to by p: %p\n", getpid(), p);   // 0x200000
*p = 0;
while (1) { Spin(1); *p = *p + 1; printf("(%d) p: %d\n", getpid(), *p); }
```
- Run twice (Fig 2.4): both print the **same address 0x200000**, yet each updates its value **independently**.
- Each process has its own **private virtual address space**; the OS maps it onto shared physical memory.

![OSTEP_CH02_virtual_memory_demo|600](Picture/OSTEP_CH02_virtual_memory_demo.png)

> 💡 To reproduce the identical addresses, turn off **address-space randomization** (ASLR).

## 4. Concurrency
```c
// threads.c (Fig 2.5)
volatile int counter = 0;
int loops;
void *worker(void *arg) { for (int i = 0; i < loops; i++) counter++; return NULL; }
// main: loops = atoi(argv[1]); create 2 threads running worker, join both, print counter
```
| `loops` | Expected | Got |
|---|---|---|
| 1000 | 2000 | 2000 ✓ |
| 100000 | 200000 | **143012**, then **137298** ✗ |
- `counter++` = **three instructions** (load → increment → store), **not atomic** → interleavings lose updates.
- Crux: **how to build correct concurrent programs?** (CH26–CH33).

## 5. Persistence
```c
// io.c (Fig 2.6)
int fd = open("/tmp/file", O_WRONLY | O_CREAT | O_TRUNC, S_IRWXU);
assert(fd > -1);
int rc = write(fd, "hello world\n", 13);
assert(rc == 13);
close(fd);
```
- DRAM is **volatile** → need storage **hardware** (HDD, SSD) + **software** (the **file system**).
- The disk is **not** virtualized per program: files are meant to be **shared** between programs.
- The FS must decide where data goes on disk, track it (metadata), batch writes for performance, and survive **crashes** (journaling, copy-on-write → CH42–CH43).

## 6. Design Goals
| Goal | Meaning |
|---|---|
| **Abstractions** | Make the system convenient (assembly → C → OS abstractions) |
| **Performance** | Minimize OS overhead (extra time, extra space) |
| **Protection / isolation** | Apps can't harm each other or the OS |
| **Reliability** | The OS must keep running |
| Others | Energy efficiency, security, mobility |

## 7. A Little History
| Era | Key idea |
|---|---|
| Early systems: just libraries | OS = common functions; **batch** jobs run by a human operator |
| Beyond libraries: protection | **System call** (Atlas): **trap** into the kernel → hardware raises privilege (**user mode → kernel mode**); **return-from-trap** goes back |
| Multiprogramming (minicomputers) | Switch jobs while one waits for I/O → better CPU utilization; needs memory protection + careful concurrency. **UNIX** (Thompson & Ritchie, Bell Labs) |
| Modern era (PCs) | Early DOS / Mac OS had **no memory protection**; Mac OS X (UNIX-based), Windows NT and **Linux** brought the good ideas back |

> 💡 **The importance of UNIX**: small programs connected by **pipes**, a shell, and source shared freely. **Linux** (Torvalds) reused GNU tools and started the open-source era.

> 💡 Theme for the whole book: separate **mechanism** (how: traps, context switch) from **policy** (which: scheduling decisions).
