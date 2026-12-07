# UC Berkeley CS61C — Great Ideas in Computer Architecture (Machine Structures)

## Big Picture
- Berkeley's undergrad intro to computer architecture; prerequisite for **CS152**.
- Course site: cs61c.org (slides, labs, project specs). Lecture videos from past semesters are on YouTube.
- Path through the stack: **C → RISC-V assembly → machine code → logic gates → datapath → caches/VM → parallelism**.
- Notes are grouped by **unit (U)**, not by exact lecture number (lecture numbering changes every semester).

---

## 1. Six Great Ideas
| # | Idea | Where it shows up |
|---|---|---|
| 1 | **Abstraction** (layers of representation / interpretation) | C → asm → machine code → gates |
| 2 | **Moore's Law** (now slowing) | Why we went multicore |
| 3 | **Principle of Locality** / memory hierarchy | Caches, TLB, VM |
| 4 | **Parallelism** (pipeline, SIMD, threads, requests) | U13, U17–U19 |
| 5 | **Performance measurement & improvement** | Iron Law, AMAT, Amdahl |
| 6 | **Dependability via redundancy** | ECC, RAID (U20) |

## 2. Units
| Unit | Topic | Priority for me |
|---|---|---|
| [[U01 - Number Representation]] | Binary, two's complement, bias | Skim |
| [[U02 - C Basics Pointers Arrays]] | C, pointers, arrays, strings | Skim (firmware background) |
| [[U03 - C Memory Management]] | Stack / heap / static, malloc | Skim |
| [[U04 - Floating Point]] | IEEE 754 | Review |
| [[U05 - RISC-V Intro and Instructions]] | ISA, registers, arithmetic, load/store, branches | Review |
| [[U06 - RISC-V Procedures and Calling Convention]] | jal/jalr, stack frames, caller/callee saved | Review |
| [[U07 - RISC-V Instruction Formats]] | R/I/S/B/U/J encodings | ⭐ Important |
| [[U08 - CALL Compiler Assembler Linker Loader]] | Object files, relocation, linking | Review |
| [[U09 - Synchronous Digital Systems and State]] | Transistors, registers, timing | ⭐ Important |
| [[U10 - Combinational Logic and Building Blocks]] | Boolean algebra, mux, ALU, adders | ⭐ Important |
| [[U11 - Single-Cycle Datapath]] | Building the RV32I datapath | ⭐⭐ Core |
| [[U12 - Control Logic]] | Control signals, ROM vs logic | ⭐⭐ Core |
| [[U13 - Pipelining and Hazards]] | 5-stage pipeline, forwarding, stalls | ⭐⭐ Core |
| [[U14 - Caches I Direct-Mapped]] | T/I/O, direct-mapped, write policies | ⭐⭐ Core |
| [[U15 - Caches II Associativity and Performance]] | Set-assoc, AMAT, 3Cs, multilevel | ⭐⭐ Core |
| [[U16 - Virtual Memory]] | Page tables, TLB, page faults | ⭐ (cf. OSTEP) |
| [[U17 - Data-Level Parallelism SIMD]] | Flynn, SIMD intrinsics, loop unrolling | ⭐ (cf. EEP 524) |
| [[U18 - Thread-Level Parallelism OpenMP]] | Amdahl, OpenMP, races, locks | ⭐ (cf. EEP 524) |
| [[U19 - Cache Coherence]] | MOESI, false sharing | ⭐ Important |
| [[U20 - IO and Dependability]] | MMIO, polling/interrupts/DMA, ECC, RAID | Review (SSD link) |

## 3. Projects (self-study plan)
| Project | Content | Notes |
|---|---|---|
| Proj 1 | C program (e.g., snake game / data structure) | Pointers, memory |
| Proj 2 | RISC-V assembly (e.g., classifier / matrix ops) | Calling convention |
| **Proj 3** | **Build a RISC-V CPU in Logisim** (2-stage pipeline) | ⭐ Most valuable for digital design resume |
| Proj 4 | Parallel / performance (SIMD + OpenMP) | Ties to EEP 524 |

> 💡 Autograders are only for enrolled students → write my own tests. For Proj 3, write test programs in RISC-V and compare register state against **Venus** (RISC-V simulator).

## 4. Cross-References
- OS view of VM: [[CH18 - Introduction to Paging]], [[CH19 - Translation Lookaside Buffers]], [[CH20 - Advanced Page Tables]]
- RISC-V calling convention in a kernel: [[LEC05 - Calling Conventions and Stack Frames RISC-V]]
- Page tables in xv6: [[LEC04 - Page Tables]]
- Latches / FFs / FSMs in SystemVerilog: [[Course/UW EEP 535A Digital Systems Design With Field Programmable Gate Arrays/Week 4]] (EEP 535A)
- SSDs and RAID: [[CH38 - RAID]], [[CH44 - Flash-based SSDs]]
- Machine-level view (x86): `CMU 15213 introduction to computer systems.md`
