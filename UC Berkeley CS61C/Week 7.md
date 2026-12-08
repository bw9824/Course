# Combinational Logic, State, Blocks and the ALU
Lec 17 (Combinational Logic) · Lec 18 (State) · Lec 19 (Blocks and ALU) · Lab 5 (Logisim) · HW 5 · Project 3A (CS61CPU)
Practice: [Disc 7](HW/Week%208_Disc%207.md) · [Disc 8](HW/Week%209_Disc%208.md) · [Lab 5](Lab/Week%209_Lab%205.md) · [Proj 3](HW/Week%2013_Proj%203%20CS61CPU.md)

## 1. Truth Tables → Gates
- Any combinational function = a **truth table**: one row per input combination (2ᴺ rows).
- **Sum of products (SOP)**: for every row with output 1, AND the inputs (complemented where the input is 0), then OR those terms.
- Example — 3-input majority: `y = a'bc + ab'c + abc' + abc` → simplify → **`y = ab + bc + ac`**.
- Gate symbols, K-maps, NAND-NAND: [EEP 535A Week 1](../UW%20EEP%20535A%20Digital%20Systems%20Design%20With%20Field%20Programmable%20Gate%20Arrays/Week%201.md), [EEP 535A Week 3](../UW%20EEP%20535A%20Digital%20Systems%20Design%20With%20Field%20Programmable%20Gate%20Arrays/Week%203.md).

## 2. Boolean Algebra Laws
| Law | AND form | OR form |
|---|---|---|
| Identity | x·1 = x | x + 0 = x |
| Null | x·0 = 0 | x + 1 = 1 |
| Idempotent | x·x = x | x + x = x |
| Complement | x·x' = 0 | x + x' = 1 |
| Commutative / associative | xy = yx | x + y = y + x |
| Distributive | x(y + z) = xy + xz | **x + yz = (x + y)(x + z)** |
| Absorption | x(x + y) = x | x + xy = x |
| **De Morgan** | (xy)' = x' + y' | (x + y)' = x'y' |
- Handy: **x + x'y = x + y**.
- Simplify the majority function: `a'bc + ab'c + abc' + abc` → use `abc` three times (idempotent) → `bc(a'+a) + ac(b'+b) + ab(c'+c)` = **`ab + bc + ac`**.

## 3. State: Why Registers?
![CS61C_W7_accumulator|650](HW/Picture/CS61C_W7_accumulator.png)
- Pure CL can't remember anything. Accumulator `S = S + Xᵢ` with a wire from output back to input → races, no notion of "step".
- Put a **register** in the loop: on each **rising clock edge**, `S ← S + X`. `reset` clears S to 0 at the start.
- **Register** = N flip-flops sharing a clock; on the rising edge **Q takes the value of D**, otherwise Q holds.
- Flip-flop internals (latches, master-slave): [EEP 535A Week 4](../UW%20EEP%20535A%20Digital%20Systems%20Design%20With%20Field%20Programmable%20Gate%20Arrays/Week%204.md).

## 4. Flip-Flop Timing
| Term | Meaning |
|---|---|
| **t_setup** | D must be stable **before** the edge |
| **t_hold** | D must be stable **after** the edge |
| **t_clk-to-q** | edge → Q shows the new value |
- Waveform picture: [EEP 535A Week 5](../UW%20EEP%20535A%20Digital%20Systems%20Design%20With%20Field%20Programmable%20Gate%20Arrays/Week%205.md) §5.

## 5. Max Clock Frequency and Critical Path
![CS61C_W7_reg_cl_reg_timing|850](HW/Picture/CS61C_W7_reg_cl_reg_timing.png)
- Every path is **Reg → CL → Reg**.
- **Setup constraint**: **T_clk ≥ t_clk-to-q + t_CL,max + t_setup** → sets f_max = 1 / T_clk.
- **Hold constraint**: **t_clk-to-q + t_CL,min ≥ t_hold** → independent of the clock period.
- **Critical path** = the longest Reg→Reg delay in the whole circuit.

**Example**: clk-to-q 30 ps, adder 450 ps, setup 20 ps, hold 10 ps
- T_min = 30 + 450 + 20 = **500 ps** → f_max = **2 GHz**.
- Hold: 30 + (shortest CL path ≥ 0) ≥ 10 ✔ (even a direct wire works).

| Violation | Fix |
|---|---|
| Setup (path too slow) | slow the clock, or **pipeline**: insert registers to cut the CL |
| Hold (path too fast) | add delay (buffers) on the short path — slowing the clock does **not** help |

## 6. Pipelining a Circuit
- Example: `out = (A + B) × C` with add = 100 ps, multiply = 200 ps, clk-to-q = 30 ps, setup = 20 ps.
  - One stage: T = 30 + 100 + 200 + 20 = **350 ps**.
  - Add a register after the adder: stages need 30 + 100 + 20 = 150 ps and 30 + 200 + 20 = 250 ps → T = **250 ps** (the slower stage). Higher clock and more **throughput**, but each result now takes 2 × 250 = **500 ps** (latency up).
- Same idea scales up to the 5-stage CPU pipeline ([Week 9](Week%209.md)).

## 7. Finite State Machines
- FSM = **state register** + CL for **next state** and **output**.
- Example: output 1 after seeing **three 1s in a row**.

| State | Meaning | in = 0 | in = 1 |
|---|---|---|---|
| S0 | last input 0 | S0 / 0 | S1 / 0 |
| S1 | one 1 | S0 / 0 | S2 / 0 |
| S2 | two 1s | S0 / 0 | S2 / **1** |
- Mealy (output on arrows) vs Moore (output in states), Verilog templates: [EEP 535A Week 4](../UW%20EEP%20535A%20Digital%20Systems%20Design%20With%20Field%20Programmable%20Gate%20Arrays/Week%204.md), [EEP 535A Week 7](../UW%20EEP%20535A%20Digital%20Systems%20Design%20With%20Field%20Programmable%20Gate%20Arrays/Week%207.md).

## 8. Building Blocks
### 8.1 Multiplexer
- 2:1 mux: **`y = s'·a + s·b`**. N-bit wide = N copies sharing `s`.
- 4:1 mux = two levels of 2:1 muxes, select = 2 bits. Datapath uses muxes **everywhere** (ASel, BSel, WBSel, PCSel).

### 8.2 Adder
- Full adder: **s = a ⊕ b ⊕ cᵢₙ**, **cₒᵤₜ = ab + a·cᵢₙ + b·cᵢₙ** (majority).
- **Ripple-carry adder**: chain N full adders → delay grows **O(N)** (carry chain is the critical path). Faster designs: carry-lookahead, carry-select.

### 8.3 Adder / Subtractor
- a − b = a + b' + 1 → XOR each bᵢ with `SUB` (**XOR = conditional inverter**), and feed `SUB` into cᵢₙ of bit 0.
- Hand-drawn circuit: [EEP 535A Week 5](../UW%20EEP%20535A%20Digital%20Systems%20Design%20With%20Field%20Programmable%20Gate%20Arrays/Week%205.md) §15.

### 8.4 Overflow
| | Detect |
|---|---|
| Unsigned add | carry out of the MSB |
| Signed add | **c_in(MSB) ⊕ c_out(MSB)** |

### 8.5 Other blocks
| Block | Function | Used in the CPU as |
|---|---|---|
| Decoder (n → 2ⁿ) | one-hot select | register-file write enable |
| Comparator | `==`, `<` signed / unsigned | **Branch Comparator** |
| Shifter | shift by k in log₂N mux stages | `sll / srl / sra` |
| Sign / zero extender | wire replication | Imm Gen, `lb` vs `lbu` |

## 9. ALU
![CS61C_W7_alu|750](HW/Picture/CS61C_W7_alu.png)
- Compute every candidate operation **in parallel**, then pick one with a mux driven by **ALUSel** (4 bits in the CS61C CPU).
- Also passes B straight through (needed for `lui`).
- Same structure as the "logical function unit" in [EEP 535A Week 4](../UW%20EEP%20535A%20Digital%20Systems%20Design%20With%20Field%20Programmable%20Gate%20Arrays/Week%204.md) §3.

> 💡 Logisim tip (Lab 5, Project 3): build each block as a **subcircuit** with labeled pins, test it alone with a small harness, then compose. Same discipline as unit-testing modules in SystemVerilog.
