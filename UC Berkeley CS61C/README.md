# UC Berkeley CS61C — Great Ideas in Computer Architecture (Machine Structures), Fall 2026
Course site: cs61c.org/fa26 · Course notes: notes.cs61c.org · Notes here are built from the Fa26 schedule and course notes; figures are redrawn by hand (`HW/Picture`).

## 1. Week ↔ Lecture Map
| Note | Lectures | Topics | Priority for me |
|---|---|---|---|
| [Week 1](Week%201.md) | 1–2 | Great ideas, number representation, two's complement, bias | Skim |
| [Week 2](Week%202.md) | 3–5 | C basics, pointers, arrays, strings, memory layout, malloc | Skim |
| [Week 3](Week%203.md) | 6–7 | Bitwise ops, endianness, linked-list ADT, generics, function pointers | Review |
| [Week 4](Week%204.md) | 8–10 | IEEE 754, RISC-V registers / arithmetic, load / store | Review |
| [Week 5](Week%205.md) | 11–13 | Branches, loops, procedures, calling convention, R/I/S formats | ⭐ |
| [Week 6](Week%206.md) | 14–16 | B/U/J formats, CALL, intro to SDS | ⭐ |
| [Week 7](Week%207.md) | 17–19 | Boolean logic, registers, timing, FSM, mux / adder / ALU | ⭐ |
| [Week 8](Week%208.md) | 20–22 | Single-cycle datapath + control | ⭐⭐ core |
| [Week 9](Week%209.md) | 23–25 | 5-stage pipeline, hazards, forwarding, flush | ⭐⭐ core |
| [Week 10](Week%2010.md) | 26–28 | Cache performance (AMAT), DM / FA / set-associative, write policies | ⭐⭐ core |
| [Week 11](Week%2011.md) | 29–31 | 3Cs, cache blocking, Amdahl's law, SIMD intrinsics | ⭐ |
| [Week 12](Week%2012.md) | 32–33 | Threads, OpenMP, data races, locks, AMO / LR-SC | ⭐ (EEP 524 link) |
| [Week 13](Week%2013.md) | 34–36 | Cache coherence, false sharing, virtual memory I | ⭐ |
| [Week 14](Week%2014.md) | 37–40 | Page tables, TLB, full hierarchy, summary | ⭐ (OSTEP link) |
| [Extra - IO and Dependability](Extra%20-%20IO%20and%20Dependability.md) | — | MMIO, polling / interrupts / DMA, ECC, RAID (not in Fa26) | SSD link |

## 2. Labs, Projects, Discussions
Lab notes are in `Lab/`, and discussion worksheets plus projects are in `HW/`. Files are named by due week, same as EEP 535A. The Fa26 **homework is on PrairieLearn (Berkeley login only)**, so the public **discussion worksheets + solutions** serve as the homework practice here.

| Lab | Topic | Project | Topic | Discussion | Topic |
|---|---|---|---|---|---|
| [Lab 0](Lab/Week%202_Lab%200.md) | setup, git | [Proj 1](HW/Week%204_Proj%201%20snek.md) | snek (C) | [Disc 1](HW/Week%202_Disc%201.md) | number rep |
| [Lab 1](Lab/Week%203_Lab%201.md) | C | [Proj 2](HW/Week%207_Proj%202%20CS61Classify.md) | CS61Classify (RISC-V) | [Disc 2](HW/Week%203_Disc%202.md) | C memory, endianness |
| [Lab 2](Lab/Week%204_Lab%202.md) | gdb, Valgrind | [Proj 3](HW/Week%2013_Proj%203%20CS61CPU.md) | **CS61CPU** (Logisim) | [Disc 3](HW/Week%204_Disc%203.md) | FP, generics |
| [Lab 3](Lab/Week%205_Lab%203.md) | RISC-V, Venus | [Proj 4](Lab/Week%2015_Lab%208.md) | 61kaChow (optional) | [Disc 4](HW/Week%205_Disc%204.md) | RISC-V, memory |
| [Lab 4](Lab/Week%207_Lab%204.md) | calling convention | | | [Disc 5](HW/Week%206_Disc%205.md) | calling convention |
| [Lab 5](Lab/Week%209_Lab%205.md) | Logisim | | | [Disc 6](HW/Week%207_Disc%206.md) | formats, CALL |
| [Lab 6](Lab/Week%2011_Lab%206.md) | CPU, pipelining | | | [Disc 7](HW/Week%208_Disc%207.md) | logic, FSM, SDS |
| [Lab 7](Lab/Week%2014_Lab%207.md) | SIMD, OpenMP | | | [Disc 8](HW/Week%209_Disc%208.md) | timing, control |
| [Lab 8](Lab/Week%2015_Lab%208.md) | = Proj 4 | | | [Disc 9](HW/Week%2010_Disc%209.md) | pipeline hazards |
| | | | | [Disc 10](HW/Week%2011_Disc%2010.md) | caches, AMAT |
| | | | | [Disc 11](HW/Week%2012_Disc%2011.md) | SIMD, OpenMP |
| | | | | [Disc 12](HW/Week%2013_Disc%2012.md) | OpenMP, VM |
| | | | | [Disc 13](HW/Week%2014_Disc%2013.md) | page tables, TLB |
- Autograders are for enrolled students → test yourself (Venus for asm; compare register dumps for the CPU).
- Questions are paraphrased (not copied) from the worksheets; answers were rechecked (all instruction encodings recomputed).

## 3. Six Great Ideas
| # | Idea | Weeks |
|---|---|---|
| 1 | Abstraction | 1–8 |
| 2 | Moore's Law | 1, 11 |
| 3 | Principle of locality / memory hierarchy | 10–14 |
| 4 | Parallelism (+ Amdahl's law) | 9, 11–13 |
| 5 | Performance measurement & improvement | 8–11 |
| 6 | Dependability via redundancy | Extra |

## 4. Cross-References
- OSTEP: [OSTEP CH13](../OSTEP/CH13%20-%20Address%20Spaces.md), [OSTEP CH18](../OSTEP/CH18%20-%20Introduction%20to%20Paging.md), [OSTEP CH19](../OSTEP/CH19%20-%20Translation%20Lookaside%20Buffers.md), [OSTEP CH20](../OSTEP/CH20%20-%20Advanced%20Page%20Tables.md), [OSTEP CH26](../OSTEP/CH26%20-%20Concurrency%20and%20Threads.md), [OSTEP CH44](../OSTEP/CH44%20-%20Flash-based%20SSDs.md)
- MIT 6.S081: [6.S081 LEC04](../MIT%206.S081/LEC04%20-%20Page%20Tables.md), [6.S081 LEC05](../MIT%206.S081/LEC05%20-%20Calling%20Conventions%20and%20Stack%20Frames%20RISC-V.md), [6.S081 LEC10](../MIT%206.S081/LEC10%20-%20Multiprocessors%20and%20Locking.md)
- EEP 535A (gates, latches, FSMs, adders in SystemVerilog): [EEP 535A Week 4](../UW%20EEP%20535A%20Digital%20Systems%20Design%20With%20Field%20Programmable%20Gate%20Arrays/Week%204.md), [EEP 535A Week 5](../UW%20EEP%20535A%20Digital%20Systems%20Design%20With%20Field%20Programmable%20Gate%20Arrays/Week%205.md)
- Machine-level x86 view: `CMU 15213 introduction to computer systems.md`
