# Concurrency: An Introduction

> Context: Part 1 virtualized the CPU into **processes** and memory into **address spaces**. Part 2 adds a new abstraction inside one process: the **thread**. A multi-threaded program has several points of execution (several PCs) that **share the same address space**. Sharing data brings **race conditions** → the OS and hardware must provide **synchronization primitives**.

## 1. Threads vs Processes
| | Per thread (private) | Shared by all threads |
|---|---|---|
| State | **PC**, **registers**, **stack** (thread-local storage) | Code, heap, globals, open files (one address space) |
| Saved in | **TCB** (Thread Control Block) | — |
- Switching threads = a **context switch** (save/restore registers), but **no address-space switch** — the page table stays the same.

![OSTEP_CH26_thread_address_space|700](Picture/OSTEP_CH26_thread_address_space.png)

## 2. Why Use Threads?
| Reason | Meaning |
|---|---|
| **Parallelism** | Split work across CPUs (e.g., add two big arrays) → **parallelization** |
| **Avoid blocking on slow I/O** | One thread waits for I/O while others compute (overlap inside one program, like multiprogramming) |
- vs. multiple processes: threads **share data** naturally; processes are better for logically separate tasks.

## 3. An Example: Thread Creation (Fig 26.2)
```c
#include <stdio.h>
#include <assert.h>
#include <pthread.h>
#include "common.h"
#include "common_threads.h"

void *mythread(void *arg) {
    printf("%s\n", (char *) arg);
    return NULL;
}

int main(int argc, char *argv[]) {
    pthread_t p1, p2;
    int rc;
    printf("main: begin\n");
    Pthread_create(&p1, NULL, mythread, "A");
    Pthread_create(&p2, NULL, mythread, "B");
    // join waits for the threads to finish
    Pthread_join(p1, NULL);
    Pthread_join(p2, NULL);
    printf("main: end\n");
    return 0;
}
```
- Possible orders (Figs 26.3–26.5): A then B; A printed before T2 is even created; or **B before A**. The **scheduler** decides → hard to reason about.

## 4. Why It Gets Worse: Shared Data (Fig 26.6)
```c
static volatile int counter = 0;

// mythread() simply adds 1 to counter repeatedly, in a loop
void *mythread(void *arg) {
    printf("%s: begin\n", (char *) arg);
    int i;
    for (i = 0; i < 1e7; i++) {
        counter = counter + 1;
    }
    printf("%s: done\n", (char *) arg);
    return NULL;
}
// main: create two threads running mythread, join both, print counter
```
- Expected **20,000,000**; got **19,345,221**, then **19,221,041** — different every run.

> 💡 **Know and use your tools**: `objdump -d` (see the assembly), `gdb` (debugger), `valgrind` (memory profiler).

## 5. The Heart of the Problem: Uncontrolled Scheduling
```asm
mov 0x8049a1c, %eax     ; load counter into eax
add $0x1, %eax          ; increment
mov %eax, 0x8049a1c     ; store back
```
![OSTEP_CH26_race|700](Picture/OSTEP_CH26_race.png)

| OS | Thread 1 | Thread 2 | PC | eax | counter |
|---|---|---|---|---|---|
| | before critical section | | 100 | 0 | 50 |
| | `mov 8049a1c, %eax` | | 105 | 50 | 50 |
| | `add $0x1, %eax` | | 108 | 51 | 50 |
| interrupt: save T1, restore T2 | | | 100 | 0 | 50 |
| | | `mov 8049a1c, %eax` | 105 | 50 | 50 |
| | | `add $0x1, %eax` | 108 | 51 | 50 |
| | | `mov %eax, 8049a1c` | 113 | 51 | 51 |
| interrupt: save T2, restore T1 | | | 108 | 51 | 51 |
| | `mov %eax, 8049a1c` | | 113 | 51 | **51** |
- Two increments, counter only +1. (`mov` is 5 bytes, `add` is 3 bytes → PCs 100, 105, 108, 113.)

## 6. Key Concurrency Terms
| Term | Meaning |
|---|---|
| **Critical section** | Code that accesses a shared resource (variable / data structure) |
| **Race condition** (data race) | Multiple threads enter the critical section at roughly the same time; the result depends on timing |
| **Indeterminate** program | One or more race conditions → output varies run to run |
| **Mutual exclusion** | Guarantees only one thread is in the critical section at a time |

## 7. The Wish for Atomicity
- Ideal: one instruction `memory-add 0x8049a1c, $0x1` that is **atomic** — runs **all or nothing**, no in-between state visible.
- Not practical for every operation (e.g., updating a whole B-tree) → instead build **synchronization primitives** from a few **hardware** instructions plus **OS** support (CH28+).

> 💡 **Use atomic operations**: the "all or nothing" idea is everywhere — file systems (**journaling**, **copy-on-write**, CH42–43) and databases (**transactions**).

## 8. One More Problem: Waiting for Another
- Besides shared access, threads must sometimes **wait** for each other (e.g., a thread waits for I/O to finish before continuing) → **condition variables** (CH30).

## 9. Why in OS Class?
- **The OS was the first concurrent program**: interrupts can arrive at any time, and kernel structures (process list, page tables, file-system bitmaps and inodes) are shared → all need careful synchronization.
