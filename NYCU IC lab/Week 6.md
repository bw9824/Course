# Macros, SRAM, Memory Compiler

> **Source:** 2023 Fall Lecture 05 *Introduction to Macros and SRAM* (TA Mu-Yun Weng) + *Memory Compiler* GUI slides. Exercise: [[Lab/Week 6_Lab 05|Lab05 Matrix Convolution / Max Pooling / Transposed Convolution]].

## 1. IP Cores (Macros)
| | Soft macro | Firm macro | Hard macro |
|---|---|---|---|
| Format | Synthesizable RTL | Netlist | Layout (LEF, GDSII) |
| Pros | Portable, editable | Optimized for one process; no re-synthesis | Proven timing/area in that process |
| Cons | PPA unpredictable; IP leaks easily | Tied to one process | In APR you can move / rotate / flip it, but never touch the inside |
| IClab example | Your Lab06 soft IP | — | **SRAM** from the memory compiler |

- Why memory macros: a 1920 × 1080 screen at 24 bits/pixel = **~50 M flip-flops** if stored in registers → huge, power-hungry chip.

## 2. Memory Hierarchy
![NYCU_ICLAB_W6_hierarchy|550](HW/Picture/NYCU_ICLAB_W6_hierarchy.png)

| | Register | SRAM |
|---|---|---|
| Cell | Flip-flop (~20+ transistors) | 6T bit-cell |
| Area per bit | Large | **Small** |
| Speed | Fast | Slower (clk→Q of the macro is long) |
| Access | Any number of bits every cycle | **One address per cycle** per port |

## 3. Single-Port SRAM Behavior
| Pin | Meaning |
|---|---|
| `CK` | Clock (synchronous) |
| `CS` | Chip select, active high |
| `WEB` | Write-enable bar: **0 = write, 1 = read** |
| `OE` | Output enable (tri-state Q) |
| `A` | Address, ⌈log₂ words⌉ bits |
| `DI` / `DO` | Data in / out, one word wide |

![NYCU_ICLAB_W6_sram|850](HW/Picture/NYCU_ICLAB_W6_sram.png)

- Inputs are sampled at ↑CK. A read puts data on Q **after** that edge, so read data is usable one cycle after you send the address.
- Turn on `CS` at least one cycle before the first access (clock skew).
- **Dual-port** SRAM: same behavior, two independent ports (more area).
- Example: 600 words × 8 bits → `DI[7:0]`, `DO[7:0]`, `A[9:0]`.

## 4. Design Tips
- **Register the SRAM output** before any logic, and preferably register its inputs too. In behavioral sim the memory looks instant, but in gate-sim / APR its clock-to-Q is long and becomes the critical path.
- Load that output register only when the data is valid (enable), so X from unread addresses never enters the datapath.
- Use the memory model's `` `timescale ``.
- Don't rename the module inside the generated `.v`: the `.lib` / `.db` timing belongs to that exact module name.
- Learn the macro's behavior (read latency, write-through or not) before designing around it.

## 5. Memory Compiler Flow (Faraday `memaker`)
| Step | Action |
|---|---|
| 1 | `cd Lab05/Exercise/Memory/ftclib_200901.2.1/`, edit `memaker.env` (`setenv FTC <your abs path>`), `source memaker.env`, `cd EXE/` |
| 2 | `memaker` → single / dual port |
| 3 | Instance name, **number of words**, **number of bits**, **mux width** (1/2/4/8/16 to 1), output load 0.05 pF |
| 4 | Generate all views |
| 5 | `lc_shell` → `read_lib NAME_WC.lib` → `write_lib NAME_WC -output NAME_WC.db` |
| 6 | Put `.v` + `.db` in `04_MEM`, add `.db` to `link_library` / `target_library` in `02_SYN/.synopsys_dc.setup`, add `.v` to `filelist.f` |

- Mux width changes the macro's aspect ratio (tall/narrow vs short/wide); it matters for APR floorplanning later.
- Width mismatch on any macro port → the macro isn't synthesized and its area shows 0 in the report. Lab05 counts that as a synthesis **fail**.

## 6. Picking the SRAM Shape (from past students)
- Fix the SRAM plan **before** writing RTL: word width, depth, number of macros. Changing it later usually means a rewrite.
- One large SRAM is smaller than several small ones of the same total size (e.g. 1 × 192×32 < 3 × 64×32; 1 × 1024×64 < 8 × 128×64).
- **Wider words** = more data per access = fewer cycles. Reading 32 bits (4 pixels) per access instead of 8 bits is the single biggest latency win in image labs, at the cost of more complex control.
- Plan every cycle's SRAM read/write in a spreadsheet first, then write the RTL.
