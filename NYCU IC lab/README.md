# NYCU IClab (Integrated Circuit Design Laboratory) — Self-Study Notes

> **Course:** NYCU EE *Integrated Circuit Design Laboratory* (IClab), cell-based digital IC design with UMC 0.18 µm, VCS/Verdi, Design Compiler, PrimeTime, Memory Compiler, JasperGold, Innovus.
> **Main source:** 2023 Fall lectures, lab specs, and exams as published unencrypted in [HsuChiChen/nycu-iclab-2023-fall](https://github.com/HsuChiChen/nycu-iclab-2023-fall), plus tips from other students' public repos and notes (links below).
> **Format:** same layout as the UW EEP 535A notes: `Week N.md` (lecture) · `Lab/Week N_Lab XX.md` (weekly lab) · `HW/` (practice, projects, online test) · `HW/Picture/` (hand-drawn figures). No course PDFs are copied; every figure is redrawn.

---

## 1. Course map

![NYCU_ICLAB_W1_course_map|900](HW/Picture/NYCU_ICLAB_W1_course_map.png)

| Week | Lecture | Lab / HW |
|---|---|---|
| 1 | [[Week 1\|Introduction, rules, environment]] | — |
| 2 | [[Week 2\|Cell-based flow, Verilog, combinational circuits]] | [[Lab/Week 2_Lab 01\|Lab01 Supper MOSFET Calculator]] |
| 3 | [[Week 3\|Sequential circuits, FSM, synthesis]] | [[Lab/Week 3_Lab 02\|Lab02 Coordinates]] · [[HW/Week 3_Lab02 Practice\|Practice: CNC]] |
| 4 | [[Week 4\|Verification, PATTERN, testbench]] | [[Lab/Week 4_Lab 03\|Lab03 AXI-SPI DataBridge]] |
| 5 | [[Week 5\|Setup/hold, pipelining, DesignWare]] | [[Lab/Week 5_Lab 04\|Lab04 Siamese Neural Network]] |
| 6 | [[Week 6\|Macros, SRAM, Memory Compiler]] | [[Lab/Week 6_Lab 05\|Lab05 Convolution + SRAM]] |
| 7 | [[Week 7\|Design Compiler synthesis, soft IP]] | [[Lab/Week 7_Lab 06\|Lab06 Huffman Code]] · [[HW/Week 7_Midterm Project\|Midterm Project: Maze Router]] |
| 8 | [[Week 8\|Midterm review]] | [[HW/Week 8_Online Test\|Online Test: Train Departure]] |
| 9 | [[Week 9\|STA + clock-domain crossing]] | [[Lab/Week 9_Lab 07\|Lab07 PRNG across 3 clock domains]] |
| 10 | [[Week 10\|Low power, clock gating, SEC]] | [[Lab/Week 10_Lab 08\|Lab08 Low-power SNN]] |
| 11 | [[Week 11\|SystemVerilog design]] | [[Lab/Week 11_Lab 09\|Lab09 Tea House]] |
| 12 | [[Week 12\|SystemVerilog verification, SuperLint]] | [[Lab/Week 12_Lab 10\|Lab10 Coverage & Assertion]] |
| 13 | [[Week 13\|Formal verification (JasperGold)]] | [[Lab/Week 13_Lab 11\|Lab11 Formal bug hunt (bonus)]] |
| 14 | [[Week 14\|APR I (Innovus)]] | [[Lab/Week 14_Lab 12\|Lab12 APR of Lab05]] |
| 15 | [[Week 15\|APR II: power, IR drop]] | [[Lab/Week 15_Lab 13\|Lab13 IR drop]] · [[HW/Week 15_Final Project\|Final Project: 16-bit CPU]] |

## 2. How the course works
| Item | Detail |
|---|---|
| Lab cycle | Released Wednesday; **1st demo** next Monday noon (100 %), **2nd demo** Wednesday noon (×0.7); a late 3rd demo gives a small pass score |
| Lab score | Usually **70 % function + 30 % performance rank** (linear from 1st to last) |
| Performance formulas | Area · Area × Latency · Area × Latency × Cycle · Power² × Area × Latency … (each lab differs) |
| Other parts | Online test (3 h on-site), midterm and final projects, two written exams, bonus |
| Folder flow per lab | `00_TESTBED` → `01_RTL` → `02_SYN` → `03_GATE` → `04_MEM` → `05_APR` → `06_POST` → `09_SUBMIT` |

![NYCU_ICLAB_W1_flow_folders|800](HW/Picture/NYCU_ICLAB_W1_flow_folders.png)

## 3. Labs in other semesters
| Lab slot | 2023 Fall (these notes) | Topic that stays the same every year |
|---|---|---|
| Lab01 | Supper MOSFET Calculator | Pure combinational, area only |
| Lab02 | Calculation on the Coordinates | FSM + hardware sharing |
| Lab03 | AXI-SPI DataBridge (PATTERN) | Write your own testbench |
| Lab04 | Siamese NN (IEEE-754 DesignWare) | Floating point + pipelining |
| Lab05 | Convolution / transposed conv | SRAM from Memory Compiler |
| Lab06 | Huffman code + soft IP | `generate` / parameterized IP |
| MP | Maze Router (AXI4 DRAM + SRAM) | DRAM over AXI4 |
| Lab07 | PRNG across clock domains | CDC (handshake + async FIFO) |
| Lab08 | Low-power SNN | Clock gating + SEC |
| Lab09–11 | Tea House design / verification / formal | SystemVerilog series |
| Lab12–13 | APR I / II | Innovus + IR drop |
| FP | 16-bit CPU | CPU + cache + APR |

## 4. Resources
### Student repos
| Semester | Repo | Best for |
|---|---|---|
| 2024 Fall ★ | [BoooC/NYCU_ICLAB_2024_FALL](https://github.com/BoooC/NYCU_ICLAB_2024_FALL) | Per-lab tips and performance numbers; `Design_Tips/`; a PATTERN template |
| 2024 Fall | [kevin861222/NYCU-ICLAB-2024-Autumn](https://github.com/kevin861222/NYCU-ICLAB-2024-Autumn) | Final Project design notes |
| 2024 Spring ★ | [kevin861222/NYCU-ICLAB-2024-Spring](https://github.com/kevin861222/NYCU-ICLAB-2024-Spring) | Complete course guide; gate-sim violation fixes |
| 2024 Spring ★ | [therealczr15/NYCU_ICLAB_2024S](https://github.com/therealczr15/NYCU_ICLAB_2024S) | Code / spec / pattern per lab; MP best-code slides |
| 2023 Fall ★ | [HsuChiChen/nycu-iclab-2023-fall](https://github.com/HsuChiChen/nycu-iclab-2023-fall) | **Unencrypted 2023 Fall material** (source of these notes); per-lab version history |
| 2023 Fall | [supojui/NYCU-ICLAB-2023-FALL](https://github.com/supojui/NYCU-ICLAB-2023-FALL) | Study strategy, lab rules |
| 2023 Fall | [NCTUTHEBEST/ICLAB_2023_FALL](https://github.com/NCTUTHEBEST/ICLAB_2023_FALL) | Difficulty rating per lab |
| 2023 Spring ★ | [hankshyu/ICLab-2023](https://github.com/hankshyu/ICLab-2023) | Best course introduction; past exams |
| 2023 Spring | [ericlee310quark/Spring_2023_NYCU_ICLAB](https://github.com/ericlee310quark/Spring_2023_NYCU_ICLAB) | Practice + exercise per week; scripts |
| 2022 Spring | [SkylerYCW/NCTU_2022_Spring_ICLab](https://github.com/SkylerYCW/NCTU_2022_Spring_ICLab), [Justin5567/ICLab](https://github.com/Justin5567/ICLab) | Older topics |
| 2021 Spring ★ | [mirkat1206/2021_Spring_NCTU_ICLAB](https://github.com/mirkat1206/2021_Spring_NCTU_ICLAB) | Medium article per lab |
| Tool | [ChunChih3310/Ultra-Synthesis-Automation-and-Gate-Level-Integration](https://github.com/ChunChih3310/Ultra-Synthesis-Automation-and-Gate-Level-Integration) | Sweep cycle time automatically (synthesis + gate sim) |
- Most other repos' PDFs are password-protected; `clone_repos.ps1` clones the recommended repos (`-All` for every one, `-Target` to keep them out of OneDrive).

### Written notes
- HackMD, IC Lab 2025 lecture notes (Lec01–13, Chinese): <https://hackmd.io/@Jaychao2099/ic>
- Medium, mirkat's per-lab notes (2021 Spring): <https://medium.com/mirkat-x-blog/iclab-%E4%BA%A4%E5%A4%A7%E4%BF%AE%E8%AA%B2%E5%BF%83%E5%BE%97-b60f272c2f32>
- HackMD, first-person IClab diary (2023 Fall): <https://hackmd.io/FbNrIAjwT6OjHxTB4Xd1_Q>
- NTHU has a different "ICLab" (EE4292) with a similar flow: [kerryliukk/NTHU-ICLAB](https://github.com/kerryliukk/NTHU-ICLAB)

## 5. Studying at home without commercial EDA
| Stage | Course tool | Open-source substitute |
|---|---|---|
| RTL sim + waves | VCS + Verdi | Icarus Verilog / Verilator + GTKWave or Surfer |
| Lint | SuperLint | `verilator --lint-only -Wall` |
| Synthesis | Design Compiler | Yosys + SKY130 / IHP liberty |
| STA | PrimeTime | OpenSTA |
| SRAM | Memory Compiler | OpenRAM / PDK SRAM macros |
| APR + IR drop | Innovus | OpenROAD / OpenLane (LibreLane) |
| Formal | JasperGold | SymbiYosys (SVA subset) |
| SV verification | VCS | Verilator 5 (most SV; full covergroups need a commercial simulator) |

**Practice order:** Lab01–02 (warm-up) → Lab03 PATTERN (testbench skills) → Lab04 pipeline → Lab05 SRAM → MP (AXI4) → Lab07 CDC → Lab08 clock gating → APR of Lab05 with OpenROAD → FP CPU.
**Method:** read only the spec, write RTL and a Python golden model, verify, synthesize, record area/timing; compare with past students' numbers (relative improvement only; the PDK differs); read their code last.
**Before the course:** Verilog as muscle memory (HDLBits), basic SystemVerilog, Python for test data, shell + tmux for long runs, Linux; concepts from VLSI, logic design, computer architecture.
