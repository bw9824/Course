# U09 - Synchronous Digital Systems and State

## Big Picture
- Hardware = **combinational logic (CL)** + **state elements**, coordinated by a **clock**.
- Synchronous design: all state updates happen at the clock edge → easy to reason about.
- Flip-flop internals / SystemVerilog: [[Course/UW EEP 535A Digital Systems Design With Field Programmable Gate Arrays/Week 4]] (EEP 535A).

---

## 1. Transistors → Gates
- **CMOS**: nMOS (on when gate = 1, pulls down to GND) + pMOS (on when gate = 0, pulls up to VDD).
- Inverter = 1 pMOS + 1 nMOS. NAND/NOR are the natural CMOS gates (AND = NAND + inverter).
- Static power ≈ 0 when idle; dynamic power ∝ **C·V²·f** → why clocks stopped scaling (power wall).

## 2. Two Kinds of Circuits
| | Combinational Logic | Sequential (state) |
|---|---|---|
| Output depends on | current inputs only | inputs **and** stored state |
| Examples | adder, mux, ALU, decoder | register, register file, memory, FSM |
| Has clock? | No | Yes |

## 3. Why Registers?
- Example: **accumulator** `S = S + X_i`. Pure CL can't do this (output feeds back to input → race).
- Put a **register** in the loop: at each rising edge, `S ← S + X`.
```
X_i ──►[ + ]──► D [Reg] Q ──┬──► S
         ▲                  │
         └──────────────────┘
```
- Reset signal sets S = 0 at start.

## 4. Flip-Flop Timing
```
           ┌────┐    ┌────┐
 clk  ─────┘    └────┘    └───
        |setup|hold|
 D    ══X═══════════X═══════      D must be stable in [edge − t_setup, edge + t_hold]
 Q    ═══════X══════════════      Q changes t_clk-to-q after the edge
```
| Parameter | Meaning |
|---|---|
| **t_setup** | D stable before edge |
| **t_hold** | D stable after edge |
| **t_clk-to-q** | edge → Q valid |

## 5. Critical Path & Max Clock Frequency
- Between two registers: `Reg ─► CL ─► Reg`
- **Setup constraint** (max frequency):
  **T_clk ≥ t_clk-to-q + t_CL,max + t_setup**
- **Hold constraint** (independent of clock period):
  **t_clk-to-q + t_CL,min ≥ t_hold**
- **Critical path** = longest-delay path between any two state elements → determines f_max.

**Example**: clk-to-q = 3 ns, adder = 6 ns, setup = 2 ns, hold = 1 ns
- T_min = 3 + 6 + 2 = **11 ns** → f_max ≈ **91 MHz**
- Hold: 3 + (shortest path) ≥ 1 ✔

### Fixing Violations
| Violation | Fix |
|---|---|
| Setup (path too slow) | Slow the clock, or **add pipeline registers** to split CL (→ [[U13 - Pipelining and Hazards]]) |
| Hold (path too fast) | Add delay (buffers) on the short path; slowing clock does **not** help |

## 6. Finite State Machines
- FSM = register (state) + CL (next-state + output).
- Mealy vs Moore, state diagrams, Verilog templates → see [[Course/UW EEP 535A Digital Systems Design With Field Programmable Gate Arrays/Week 4]] §10–§15.
- Example: detect three 1s in a row (states: seen 0, 1, 2 consecutive 1s).

## 7. Register File (preview)
- 32 × 32-bit registers, **2 read ports + 1 write port**.
- Reads are **combinational** (address in → data out after delay); writes happen on the clock edge when `RegWEn = 1`.
- `x0` always reads 0.

> 💡 Physical design link: STA (static timing analysis) tools check exactly these setup/hold equations on every path, plus clock skew.
