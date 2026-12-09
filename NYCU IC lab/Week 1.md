# Introduction, Course Rules, Environment

> **Source:** 2023 Fall lecture 00 (Prof. Chen-Yi Lee + TA Lin-Hung Lai), syllabus and course-rule handouts.
> ICLAB = *Integrated Circuit Design Laboratory*, NYCU Institute of Electronics (EEIE30041). Process: **UMC 0.18 µm (U18)**, plus the TSRI **ADFP** FinFET kit for a bonus lab.

## 1. What the Course Is For
- Teach senior / graduate EE students to design VLSI chips with **industry CAD tools**, using a **top-down, cell-based design flow**.
- Prerequisites: Intro to VLSI, Logic Design, Digital System Design, (optional) Computer Organization.
- By the end you can take a spec → RTL → synthesized netlist → placed-and-routed layout (GDSII), and verify each step.

| Part | Topics |
|---|---|
| **Front-end** | Design methodology, behavioral / architecture / logic design, simulation, synthesis, performance indices, testability |
| **Back-end** | Floorplanning, placement, routing, back-annotation, timing closure, manufacturability |
| **Design issues** | Modern IC flow, low-power / low-voltage design, power integrity (IR drop, package model, decoupling) |

## 2. Judging a Digital IC: PPA
- **P**erformance (speed, throughput), **P**ower (battery life), **A**rea (cost: more dies per wafer).
- You can't maximize all three; each application picks a balance.

| Application | Priority |
|---|---|
| IoT, bio-chips | Low **power** |
| HPC, servers | High **performance** |
| Cost-sensitive parts | Small **area** |
| Laptop, phone | **Balanced** |

![NYCU_ICLAB_W1_ppa|550](HW/Picture/NYCU_ICLAB_W1_ppa.png)

- In the labs, PPA becomes a **figure of merit (FOM)** such as `Area`, `Area × Latency` or `Area × Latency × Cycle time`, and your 30 % performance score is your **rank** on that FOM.

## 3. Course Map
![NYCU_ICLAB_W1_course_map|800](HW/Picture/NYCU_ICLAB_W1_course_map.png)

| Lab | Objective | Weight | Difficulty |
|---|---|---|---|
| Lab01 | Combinational circuit | 4 % | ★ |
| Lab02 | Sequential circuit | 5 % | ★★ |
| Lab03 | Protocol & pattern (testbench) | 5 % | ★★ |
| Lab04 | AI chip (floating-point ops) | 5 % | ★★★ |
| Lab05 | Image processing (memory) | 5 % | ★★★★ |
| Lab06 | Network IP design (soft IP) | 5 % | ★ |
| Lab07 | FIFO design (CDC) | 5 % | ★★ |
| Lab08 | Clock / power gating | 5 % | ★★ |
| Lab09 | OOP design (SystemVerilog) | 5 % | ★★★ |
| Lab10 | Checker (SV verification) | 5 % | ★★ |
| Lab11 | ABVIP (formal) | 3 % | ★ |
| Lab12 | Physical design (APR) | 5 % | ★★★ |
| Lab13 | IR-drop analysis | 3 % | ★ |
| MP | Algorithm-based ASIC | 10 % | ★★★★★ |
| OT | Implementation (online test) | 8 % | ★★ |
| FP | General-purpose IC (CPU) | 10 % | ★★★★ |
| ME / FE | Midterm / final exam (lecture content) | 6 % + 6 % | ★★ |
| ADFP | FinFET design (bonus) | 5 % | ★★★ |

## 4. 2023 Fall Schedule
| Week | Lecture | Lab / event |
|---|---|---|
| 1 | 00 Introduction + environment | — |
| 2 | 01 Cell-based design + Verilog combinational | Lab01 |
| 3 | 02 FSM + Verilog sequential | Lab02 |
| 4 | 03 Verification & simulation + testbench | Lab03 |
| 5 | 04 Sequential II (STA + pipeline) + DesignWare | Lab04 |
| 6 | 05 Memory & coding style (memory compiler) | Lab05 |
| 7 | 06 Synthesis (Design Compiler + IP design) | Lab06, **MP announced** |
| 8 | Study days; **Midterm exam + Online test** (Sat.) | OT |
| 9 | 07 Timing: CDC + synthesis STA | Lab07 |
| 10 | 08 Power: low-power design | Lab08, **MP due** |
| 11 | 09 SystemVerilog I (design) | Lab09 |
| 12 | 10 SystemVerilog II (verification) | Lab10 |
| 13 | 11 SystemVerilog (formal verification) | Lab11 |
| 14 | 12 APR I: RTL → GDSII | Lab12 |
| 15 | 13 APR II: IR-drop analysis | Lab13, **FP announced** |
| 16 | Final exam | — |
| 18 | ADFP lab / lecture | **FP due** |

## 5. Grading and Demo Rules
| Item | Weight |
|---|---|
| Weekly lab exercises | 60 % |
| Midterm project | 10 % |
| Online test | 8 % |
| Final project | 10 % |
| Midterm / final exam | 6 % / 6 % |
| Bonus (ADFP) | 5 % |

**Each lab = Functionality 70 % + Performance 30 %**
- **1st demo**: upload by **Monday 12:00** → pass = full 70.
- **2nd demo**: upload by **Wednesday 12:00** → pass = 70 × **0.7**.
- Only a design that passes can enter the performance ranking (FOM of area / timing / power, defined per lab).
- The TA pattern is released on the evening of the 1st demo. One chance per demo; no fixing afterwards unless the pattern itself was wrong.
- Best-code sharing: present your code in class → +1 to the semester grade (max 2 times).
- Emergency leave: ask before the 1st demo → submit by next Monday, scored as 50 (once per semester).
- **Plagiarism check** with similarity software against past years' code: 1st time → 0 for that lab (both sides); 2nd time → 0 for the semester.

**Code review / Distinguished Students**
- Monday code-review session for Lab01–Lab06 and MP. Top performers in Lab01–Lab03 are invited as **DS**: they help in code review and get 100 on the OT.

## 6. Honor Code (signed at the start)
- Share **ideas**, not code or reports.
- TAs may ask you to explain any code you submit.
- Declare any help you received.
- Knowledge over grades; course materials change every semester, so old materials don't predict this semester's labs.

## 7. Environment
- Work on the **EEHPC** Linux servers (`ee21`–`ee30`, SSH port 415, campus IP or VPN).
- Limits: 30 GB home quota, ≤ 8 CPUs per job, ≤ 100 GB memory, no job longer than 2 weeks.
- Process access needs a **TSRI** membership and NDA (U18 / ADFP).
- Problem-solving order: Google → ChatGPT → Facebook group → code review. TAs explain the slides and spec; they don't debug your code.

**Every exercise has the same folder layout, which is the cell-based design flow:**

![NYCU_ICLAB_W1_flow_folders|800](HW/Picture/NYCU_ICLAB_W1_flow_folders.png)

| Folder | Tool | Purpose |
|---|---|---|
| `00_TESTBED` | — | `TESTBED.v` (connects DUT and PATTERN), `PATTERN.v`, test data |
| `01_RTL` | VCS + Verdi | RTL simulation (`./01_run_vcs_rtl`) |
| `02_SYN` | Design Compiler | Synthesis (`./01_run_dc_shell`), reports, netlist, SDF |
| `03_GATE` | VCS | Gate-level simulation with SDF delays |
| `04_MEM` | Memory compiler | SRAM `.v / .db / .lib / .lef` |
| `05_APR` | Innovus | Floorplan → place → CTS → route |
| `06_POST` | VCS | Post-layout simulation |
| `09_SUBMIT` | — | Pack files for the demo |

> 💡 **UW EE 525 mapping:** this is the same flow as the Hammer flow in `ee477-hammer-cad` (`make sram` → `make syn` → `make par` → `make drc` / `make lvs`). Both flows place and route with Cadence Innovus.
