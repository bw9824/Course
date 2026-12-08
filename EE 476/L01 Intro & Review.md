# Intro to VLSI, Semiconductor & Digital Logic Review

## Big Picture
- **VLSI** = Very Large-Scale Integration — today basically means (mostly digital) chips.
- This course: transistor-level design — **MOSFET theory → CMOS gates → fabrication & layout → DC / delay / power analysis → sequential circuits & arithmetic units**.
- Not covered here: Verilog-based automated design (→ EE 477), packaging, I/O, clock / power distribution networks, dynamic logic.

---

## 1. Why VLSI Now? (Hardware Renaissance)
| Old free lunch is ending | New opportunities |
|---|---|
| Moore's law slowing, **Dennard scaling ended** | Advanced packaging & interconnect (chiplets, 3D) |
| Power wall, ILP wall, memory wall, I/O wall | Emerging memory technologies |
| | AI, edge, autonomous driving, robotics |
- Innovation now happens across the whole stack: device physics → materials → circuits → EDA → microarchitecture → ISA → software → algorithms.
- ICs are used for **sensing, transmitting, storing, processing, actuating**; this course focuses on **processing** (+ a bit of storage).

## 2. Course Logistics
| Item | Weight | Note |
|---|---|---|
| Problem sets (9) | 18 pts | Weekly, due Tue. **AI use prohibited** (0 pts + 2 pt penalty) |
| CAD assignments (4) | 40 pts | Every 2 weeks, due Fri |
| Midterm | 12 pts | Week 7, in class |
| Final project | 15 pts | 2-person team |
| Final exam | 15 pts | Week 12; closed book, 1-page cheat sheet + non-programmable calculator |
- Late: PS −20% per 6 h; CAD −20% per 12 h.
- Lab: EE361 or remote Linux lab, **FreePDK 45nm** (educational PDK = process development kit). Need an EE account.

## 3. MOSFET — Name Decoded
| Term | Meaning |
|---|---|
| **Transistor** | 3-terminal device: the **gate** controls on/off between **source** and **drain** |
| **FET** | Gate voltage creates an **electric field** that changes channel conductivity |
| **MOS** | Metal gate / Oxide insulator / Semiconductor channel (historic name) |
- Gate: metal → polysilicon → metal again (high-K metal gate at ≤ 28nm). FinFET / GAA in advanced nodes.

## 4. Semiconductor Basics
- **Pure Si** (group IV): 4 bonds to neighbors, no free carriers → insulator.
- **Doping** increases conductivity:

| Type | Dopant | Carrier |
|---|---|---|
| **N-type** | Group V (P, As) | Extra **electron** |
| **P-type** | Group III (B, Ga) | **Hole** (missing electron, acts like + charge) |
- Holes move slower → **lower mobility** (μn ≈ 2–3 × μp) → PMOS is weaker than NMOS of same size.
- **P-N junction** = diode. Recombination forms a **depletion region**:
  - Forward bias (P higher) → depletion shrinks → conducts.
  - Reverse bias (N higher) → depletion widens → blocks (until breakdown).

## 5. First Glance at a MOSFET
```
        Source   Gate   Drain
          |    ┌──────┐   |
          |    │ poly │   |
       ───┴────┴─SiO2─┴───┴───
        [ n+ ]  channel  [ n+ ]
              p-type body (bulk)
```

| Terminal           | Description                                                  |
| ------------------ | ------------------------------------------------------------ |
| **Gate**           | Conductor (metal / poly). Gate–oxide–channel = **capacitor** |
| **Source / Drain** | Heavily doped, **physically identical** — named by voltage   |
| **Body**           | Lightly doped substrate, tied to GND (NMOS) / VDD (PMOS)     |
- **NMOS**: p-body at GND, n+ S/D. `Vgate > Vbody` pulls **electrons** into the channel → conducts.
- **PMOS**: everything opposite (n-well at VDD, p+ S/D, holes).

## 6. Digital Logic Review
**Binary & 2's complement** (W bits)
- MSB weight = **−2^(W−1)**. e.g. `1011₂ = −8 + 0 + 2 + 1 = −5`
- Negate: **flip all bits, +1**. `−(1011) = 0100 + 1 = 0101 = 5`
- **Sign-extend**: fill new bits with MSB. `1011 → 1111_1011` (still −5)
- Why 2's complement? Same adder works for signed/unsigned: `1111 + 0001 = 0000` (−1 + 1 = 0).

**Boolean**
- SOP / POS canonical forms; **DeMorgan**: `(AB)' = A' + B'`, `(A + B)' = A'B'`
- **Shannon expansion**: `f(A,B,C) = A·f(1,B,C) + A'·f(0,B,C)` → the basis of a **MUX**.
- Half adder: `S = A ⊕ B`, `C = AB`. Full adder: `S = A ⊕ B ⊕ Cin`, `Cout = AB + ACin + BCin`.

**Sequential**
| Element | Behavior |
|---|---|
| **Latch** | Q follows D while enable is high (**level-triggered**) |
| **D flip-flop** | Q ← D at the **rising clock edge** (**edge-triggered**); = negative latch + positive latch |
- DFFs build shift registers, counters, FSMs.

## 7. Switch Model
| | Turns ON when | Passes well | Passes poorly |
|---|---|---|---|
| **NMOS** | gate = 1 (VDD) | **strong 0** | weak 1 (VDD − Vth) |
| **PMOS** | gate = 0 (GND) | **strong 1** | weak 0 (GND + \|Vth\|) |
- → NMOS only **pulls down** well, PMOS only **pulls up** well. VDD drawn on top, GND on bottom.

## 8. CMOS Logic
```
        VDD
         │
     [ PUN ]  ← PMOS pull-up network
 in ─────┤
         ├──── out
     [ PDN ]  ← NMOS pull-down network
         │
        GND
```
- Inputs only drive **gates** → no current from input to output.
- Output is either pulled to VDD (PUN) or GND (PDN) → **strong 0 and strong 1**.
- **Exactly one** network is on at steady state → no VDD→GND current.
- Examples: inverter `Z = A'`, NAND `Z = (AB)'`, compound gate `Z = (AB + CD)'`.

> 💡 "Voltage consumes no energy, current does." Static CMOS draws (ideally) zero current at steady state — that's why it won.

## 9. Inverter: Schematic → Layout → Cross-Section
- Layout layers: n-well, diffusion (n+/p+), poly, contact, metal.
- Cross-section: `p+ (substrate tap) | n+ n+ (NMOS) | n-well: p+ p+ (PMOS) | n+ (well tap)` on a p-substrate.
- **Substrate tap** ties body to GND; **well tap** ties n-well to VDD (details in L05).
