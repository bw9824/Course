# The Abstraction: Address Spaces

> Context: Part 1 virtualized the CPU; now **memory**. Early machines gave programs raw physical memory. Multiprogramming and time sharing put many processes in memory at once → need **protection**. The OS's abstraction: the **address space** — the running program's **view of memory**. Crux: how does the OS build a private, possibly large address space for each process on top of one physical memory?

## 1. Evolution
| Era | Memory picture |
|---|---|
| **Early systems** (Fig 13.1) | OS at physical 0–64KB (a library), one running program from 64KB up |
| **Multiprogramming** | Several processes ready; switch on I/O → better **CPU utilization** (machines cost $100Ks–$Ms) |
| **Time sharing** | Interactivity. First try: save a process's whole memory to disk on each switch → **far too slow**. Instead: leave processes **in memory** and switch between them (Fig 13.2) |

![OSTEP_CH13_address_spaces|750](Picture/OSTEP_CH13_address_spaces.png)

- Fig 13.2: 512KB physical memory, OS at 0, processes A, B, C at different places (A at 320KB) → now **protection** matters: a process must not read/write another's memory.

## 2. The Address Space (Fig 13.3)
| Region | Contents | Growth |
|---|---|---|
| **Code** | Instructions | Static (fixed size) → placed at the top (0KB–1KB) |
| **Heap** | `malloc()`'d data (C), `new` objects (C++/Java) | Grows **downward** (toward higher addresses) |
| **Stack** | Local variables, arguments, return values | Grows **upward** from 16KB |
- Heap and stack at **opposite ends** so both can grow. (With threads → several stacks; CH26.)
- The program believes it's loaded at address 0 with 16KB; in reality the OS might place it at physical 320KB → **virtualizing memory**.

## 3. Goals of Virtual Memory
| Goal | Meaning |
|---|---|
| **Transparency** | The program can't tell memory is virtualized — it behaves as if it had its own private physical memory |
| **Efficiency** | Time (programs don't run much slower) and space (little memory for VM structures) → needs hardware help, e.g., **TLBs** |
| **Protection** | Processes can't access others' memory or the OS → **isolation** |

> 💡 **The principle of isolation**: if two entities are isolated, one can fail without affecting the other. Memory isolation is how the OS keeps processes apart; **microkernels** go further and isolate parts of the OS from each other.

## 4. Every Address You See Is Virtual
```c
// va.c
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char *argv[]) {
    printf("location of code : %p\n", main);
    printf("location of heap : %p\n", malloc(100e6));
    int x = 3;
    printf("location of stack: %p\n", &x);
    return x;
}
```
```
location of code : 0x1095afe50
location of heap : 0x1096008c0
location of stack: 0x7fff691aea64
```
- 64-bit Mac: code first, then heap, stack at the far end — **all virtual**. Only the OS (and hardware) know the real physical addresses.

> 💡 Useful tools for exploring memory: `free`, `pmap`, `ps auxw`.
