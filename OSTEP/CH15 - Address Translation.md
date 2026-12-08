# Mechanism: Address Translation

> Context: Like LDE for the CPU (CH06): let the program run directly on the hardware, but have the OS step in at key points. For memory the technique is **hardware-based address translation**: on **every** memory reference (fetch, load, store) the hardware turns a **virtual** address into a **physical** one. The OS sets up the hardware and **manages memory** (which parts are free/used). First mechanism: **base and bounds** (dynamic relocation).

## 1. Assumptions (for now)
- Each address space is placed **contiguously** in physical memory.
- It's **smaller** than physical memory, and all address spaces are the **same size**.

## 2. An Example (Fig 15.1)
```c
void func() {
    int x = 3000;   // thanks, Perry.
    x = x + 3;      // line of code we are interested in
    ...
```
```asm
128: movl 0x0(%ebx), %eax   ; load 0+ebx into eax   (ebx = 15KB, where x lives)
132: addl $0x03, %eax       ; add 3 to eax register
135: movl %eax, 0x0(%ebx)   ; store eax back to mem
```
- Memory accesses: fetch @128, load @15KB, fetch @132, fetch @135, store @15KB.
- The program thinks it lives at 0–16KB; the OS wants it at physical **32KB–48KB**, **transparently** (Fig 15.2).

## 3. Dynamic (Hardware-Based) Relocation
![OSTEP_CH15_base_bounds|750](Picture/OSTEP_CH15_base_bounds.png)
- Two registers per CPU in the **MMU** (memory management unit): **base** and **bounds** (limit).
```
physical address = virtual address + base
if (virtual address >= bounds or < 0) → raise exception
```
- Trace (base = 32KB): fetch @128 → **32896**; load @15KB → **47KB**.
- **Static relocation** (software, old): the **loader** rewrites every address in the binary → no protection, hard to move later.
- Bounds can hold the address-space **size** (check before adding base) or the **end physical address** (check after) — equivalent.

| VA | PA (base = 16KB, bounds = 4KB) |
|---|---|
| 0 | 16KB |
| 1KB | 17KB |
| 3000 | 19384 |
| 4400 | **Fault** (out of bounds) |

> 💡 **Interposition is powerful**: putting a layer (hardware translation) between the program and memory lets the OS change what happens *transparently*.

## 4. Hardware Requirements (Fig 15.3)
| Requirement | Why |
|---|---|
| Privileged (kernel) mode | Stop user processes from privileged operations |
| Base/bounds registers | One pair per CPU, for translation + bounds checks |
| Translate VA + check bounds | Circuitry in the MMU |
| Privileged instructions to update base/bounds | OS sets them before letting a process run |
| Privileged instructions to register exception handlers | OS tells hardware what code to run on an exception |
| Ability to raise exceptions | On illegal access or a privileged instruction in user mode |

## 5. OS Responsibilities (Fig 15.4)
| When | OS action |
|---|---|
| Process creation | Find space in physical memory → the **free list** |
| Process termination | Put its memory back on the free list |
| Context switch | Save/restore base & bounds in the **PCB** (process structure) |
| Exception | Run the handler — usually **terminate** the offending process |
- To **move** a process: deschedule it, copy its memory to the new location, update the saved base register.

## 6. LDE with Dynamic Relocation
| OS @ boot (kernel mode) | Hardware |
|---|---|
| Initialize trap table | Remember addresses of syscall, timer, illegal-memory-access, illegal-instruction handlers |
| Start interrupt timer | Start timer; interrupt after X ms |
| Initialize process table and free list | |

| OS @ run | Hardware | Program (user) |
|---|---|---|
| To start A: allocate entry in proc table, allocate memory, set base/bounds, return-from-trap | Restore A's registers, move to user mode, jump to A's initial PC | |
| | | **Process A runs** — fetches instructions |
| | Translate VA and perform fetch; on load/store: check bounds, translate, access | Executes instructions (no OS involvement!) |
| | **Timer interrupt** → kernel mode, jump to handler | |
| Handle trap: call `switch()`, save regs(A) incl. base/bounds to proc(A), restore regs(B), return-from-trap (into B) | Restore B's registers, user mode, jump to B's PC | |
| | | **Process B runs** — executes a bad load |
| | Load is **out of bounds** → kernel mode, jump to trap handler | |
| Handle trap: decide to **kill B**, deallocate B's memory, free B's entry in the process table | | |

## 7. Problem: Internal Fragmentation
- The free space **between heap and stack** inside the fixed-size slot is allocated but unused → **internal fragmentation**.
- Also can't run a program whose address space is bigger than physical memory.
- → Next: **segmentation** (CH16).
