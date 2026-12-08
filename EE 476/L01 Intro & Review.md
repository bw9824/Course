# Intro to VLSI, Semiconductor & Digital Logic Review

## 1. What This Course Is
- **VLSI** = Very Large-Scale Integration. Historic name; today it basically means (mostly digital) chips.
- ICs **sense, transmit, store, process** information and drive **actuators**. This course: **processing/computing** + a bit of **storage**.
- Flow of the quarter: **MOSFET theory → CMOS gates → fabrication & layout → DC / delay / power → sequential elements & pipelining → arithmetic circuits**.

| In scope | Out of scope |
|---|---|
| MOSFET theory and models | HDL-based automated design (Verilog) → **EE 477** |
| Basic IC fabrication | Packaging, I/O |
| CMOS logic: function, DC (noise margin), delay, power | Clock network, power distribution, level shifters |
| Schematic & mask layout | Dynamic logic |
| Arithmetic units, memories, timing & pipelining | |

## 2. Why VLSI Now? (Hardware Renaissance)
| 60 years of scaling is ending | New opportunities |
|---|---|
| Moore's law about to end, **Dennard scaling ended** | Advanced packaging & interconnect (chiplets, 3D) |
| Power wall, ILP wall, memory wall, I/O wall | Emerging memory technologies |
| | AI, edge, autonomous driving, robotics |
- Innovation across the whole stack: device physics → material/manufacturing → **gate-level circuit design** → **IP circuit design** → EDA → microarchitecture → ISA → software → algorithms.

## 3. Course Logistics
| Item | Points | Note |
|---|---|---|
| Problem sets (9) | 18 | One per week, 2 pts each, due **Tue**. **AI use prohibited** (0 pts + 2 pt penalty) |
| CAD assignments (4) | 40 | One every two weeks, 10 each, due **Fri**. AI discouraged, not penalized |
| Midterm | 12 | 11/03 Mon (week 7), 2:30–4:20pm, CSE2 G01 |
| Final project | 15 | 2-person team |
| Final exam | 15 | 12/09 Tue (week 12), 2:30–4:20pm, CSE2 G01 |
- Exams: closed book, no electronics; **one letter-size cheat sheet** + non-programmable calculator. Bonus points available.
- Late policy: **PS −20% per 6 h** (1 day late = 0); **CAD −20% per 12 h**.
- Lab: EE361 or remote Linux lab, **FreePDK 45nm** (non-fabricable educational **PDK** = process development kit). You **must have an EE account**.

## 4. Semiconductor Basics
- **Pure Si** (group IV): every atom bonds to 4 neighbors → no free carriers → **insulator**.
- **Doping** adds carriers:

| Type | Dopant | Carrier |
|---|---|---|
| **N-type** | Group V (P, As) | Extra **electron** |
| **P-type** | Group III (B, Ga) | **Hole** (missing electron, behaves like a + charge moving the opposite way) |
- Holes move slower → **lower carrier mobility** → PMOS is weaker than an NMOS of the same size (course uses μn/μp = 2).

**P-N junction = diode**
- Electrons and holes recombine at the contact → **depletion region** (no free carriers).
- **Forward bias** (P higher): depletion shrinks → conducts.
- **Reverse bias** (N higher): depletion widens → blocks (until breakdown).

![EE476_L01_pn_junction|800](Picture/EE476_L01_pn_junction.png)

## 5. First Glance at a MOSFET
**MOSFET** = Metal-Oxide-Semiconductor Field-Effect Transistor.
- **Transistor**: 3-terminal device; the **gate** electrically controls on/off between **source** and **drain**.
- **FET**: gate voltage creates an electric field that changes the channel's conductivity.
- **MOS**: metal gate / oxide insulator / semiconductor channel (historic: gate was poly-Si for a while, back to metal with **high-K** at ≤ 28nm; FinFET/GAA below 10nm).

![EE476_L01_mosfet_xsection|700](Picture/EE476_L01_mosfet_xsection.png)

| Terminal | Description |
|---|---|
| **Gate** | Conductor (metal / polysilicon). Gate–oxide–channel forms a **capacitor** |
| **Source / Drain** | Heavily doped, **physically equivalent** — named by voltage, connected to metal wires |
| **Body** (bulk, substrate) | Lightly doped; tied to GND (NMOS) / VDD (PMOS) |
| **Channel** | Body region between source and drain |
- **NMOS**: p-body at GND, n+ S/D. `V_gate > V_body` → electrons drawn into the channel → conducts. Electrons are the majority carriers (holes contribute a little).
- **PMOS**: everything opposite (n-well at VDD, p+ S/D, holes).

## 6. Digital Logic Review
**Binary & 2's complement** (W bits)
- Positional: `1057 = 1·10³ + 0·10² + 5·10¹ + 7·10⁰`, `11 = 1011₂ = 0xB`.
- MSB weight = **−2^(W−1)**: `1011₂ = −8 + 0 + 2 + 1 = −5`.
- Negate: **flip all bits, +1**. `−(1011) = 0100 + 1 = 0101 = 5`.
- **Sign-extend**: fill new bits with the MSB. `1011 → 1111_1011` (still −5).
- Why 2's complement? Same adder works: `1111 + 0001 = 0000` (−1 + 1 = 0).

**Boolean**
| A, B | A & B | A \| B | A ^ B |
|---|---|---|---|
| 0, 0 | 0 | 0 | 0 |
| 0, 1 | 0 | 1 | 1 |
| 1, 0 | 0 | 1 | 1 |
| 1, 1 | 1 | 1 | 0 |
- Canonical forms: **SOP** (sum-of-products) vs **POS** (product-of-sums).
- **DeMorgan**: `(AB)' = A' + B'`, `(A + B)' = A'B'`, `((A + B)C)' = A'B' + C'`.
- **Shannon expansion**: `f(A,B,C) = A·f(1,B,C) + A'·f(0,B,C)` → the basis of a **MUX**.
- Minimization: `A + AB = A(B + 1) = A`.

**Combinational example**: `f(A,B,C) = AB + A'C` = 2:1 MUX in SOP form.

![EE476_L01_mux_sop|550](Picture/EE476_L01_mux_sop.png)

- Half adder: `S = A ⊕ B`, `C = AB`. Full adder: `S = A ⊕ B ⊕ Cin`, `Cout = AB + A·Cin + B·Cin`.

**Sequential**
| Element | Behavior |
|---|---|
| **Clock** | Switches 0/1 at a constant frequency |
| **Latch** | Output = input while **enable** is high (**level-triggered**) |
| **D flip-flop** | Output ← input when the clock goes 0 → 1 (**edge-triggered**); = one negative latch + one positive latch sharing the clock |
- DFFs build shift registers (chain of DFFs), counters (+1 every cycle), FSMs.

## 7. Switch Model
- A MOSFET is a switch: "on" connects drain and source.
- **NMOS** on when gate = 1 (VDD); **PMOS** on when gate = 0 (GND).

![EE476_L01_switch_model|700](Picture/EE476_L01_switch_model.png)

**Switch model PLUS** (because of the threshold voltage)
| | Passes well | Passes poorly |
|---|---|---|
| **NMOS** | **strong 0** | weak (degraded) 1 = VDD − Vth |
| **PMOS** | **strong 1** | weak (degraded) 0 = GND + \|Vth\| |
- → NMOS only **pulls down** effectively, PMOS only **pulls up** effectively. Convention: VDD on top, GND at the bottom.

## 8. CMOS Logic (Complementary MOS)
Two networks between the inputs and the output:
- **PUN** (pull-up network) of PMOS; **PDN** (pull-down network) of NMOS.

![EE476_L01_cmos_pun_pdn|500](Picture/EE476_L01_cmos_pun_pdn.png)

| Feature | Why it matters |
|---|---|
| Inputs connect only to **transistor gates** | No feed-through current from inputs to output |
| PUN pulls to VDD / PDN pulls to GND | Output is a **strong 0 and strong 1** |
| **Only one network** is on | No current between the networks at steady state |

> 💡 "Voltage consumes no energy. Current does!" — static CMOS draws (ideally) zero current at steady state; that's why it won.

![EE476_L01_cmos_examples|800](Picture/EE476_L01_cmos_examples.png)
- Inverter `Z = A'`, NAND `Z = (AB)'`, compound gate `Z = (AB + CD)'` (PDN: (A–B) ∥ (C–D); PUN: (A∥B) – (C∥D)).

## 9. CMOS Inverter: Schematic → Layout → Cross-Section
- Layout layers: n-well, diffusion (n+/p+), poly, contact, metal.
- **Substrate tap** (p+) ties the p-substrate to GND; **well tap** (n+) ties the n-well to VDD (details in L05).

![EE476_L01_inverter_layout|800](Picture/EE476_L01_inverter_layout.png)
