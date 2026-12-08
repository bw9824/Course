# Static CMOS Logic Gates

## 1. Logic Gate Basics
- Goal: implement Boolean logic with MOSFETs.
- Encode 0/1 as **voltage** (GND / VDD), not current → current = power consumption.
- Examples: inverter `Z = A'` (in GND → out VDD), ND3 `Z = (ABC)'`, complex `C4 = G4 + P4G3 + P4P3G2 + P4P3P2G1 + P4P3P2P1G0`.
- Recall: **NMOS passes strong 0 / weak 1; PMOS passes strong 1 / weak 0** (because of Vth).

## 2. Pass Transistor Logic (PTL)
NMOS pass transistor: input on the drain, output on the source.

![EE476_L04_ptl|750](Picture/EE476_L04_ptl.png)
```
Vout = z (floating, high impedance)   if VG < Vth
Vout = min(VG − Vth, Vin)             if VG > Vth
VG,max = Vin,max = VDD  →  Vout,max = VDD − Vth   (weak 1)
```
- PMOS pass transistor is the mirror: strong 1, weak 0 (GND + |Vth|).

**MUX in PTL**: `Y = MUX(S, A, B) = S·A + S'·B` (S = 1 selects A)
- The MUX is a **universal gate**:
  - INV: `A' = MUX(A, 0, 1) = A·0 + A'·1`
  - AND: `AB = MUX(A, B, 0) = A·B + A'·0`
- ⚠️ The **NMOS-PTL MUX is not universal**, because it needs **S'** as one of its inputs.

**PTL problem: degradation accumulates**

![EE476_L04_ptl_mux_chain|800](Picture/EE476_L04_ptl_mux_chain.png)
```
VX,max = VDD − Vth
VY,max = VDD − 2Vth      ← doesn't scale!
```
- Fix: follow PTL with a **full-swing inverter** (the real-world 4:1 MUX does this).

## 3. PTL Fix #1: Transmission Gate (TG)
- **NMOS ∥ PMOS** with complementary gate signals (S, S') → **strong 0 and strong 1**.

![EE476_L04_tgate|750](Picture/EE476_L04_tgate.png)
- TG MUX2 = two TGs with swapped S/S'. Still needs complementary select signals.

## 4. PTL Fix #2: CMOS
- PTL inverter `A' = MUX(A, 0, 1)` has two problems: (1) it needs **A'** to produce A' (!), (2) passes `VY=1 = VDD − Vth`.
- "Why not use a PMOS to pass the strong 1?" → that **is** CMOS:
  - No complementary inputs needed.
  - Outputs both **strong 0 and strong 1**.
  - **No current at steady state** (capacitive load = gates of other MOSFETs; ignoring leakage).
- **CMOS inverter**: PMOS "pulls up" to VDD when enabled, NMOS "pulls down" to GND when enabled; exactly one is on (= not in cutoff) at steady state. Both can conduct **during** a transition.

## 5. Static CMOS Gate Design — Type I
(*Static* because dynamic CMOS logic exists — not covered.)
PUN (PMOS) + PDN (NMOS), complementary: one and only one is on at steady state.

**Method**
1. Rewrite the Boolean function:
   - **PDN**: function using only AND/OR of **regular** inputs, with the **output inverted**.
   - **PUN**: function using only AND/OR of **inverted** inputs.
2. Build PDN or PUN first: **AND → series, OR → parallel**.
   - PDN **automatically inverts the output** (it pulls to 0 when its function is true).
   - PUN **automatically inverts all inputs** (a PMOS is on when its input = 0).
3. Build the complementary network: **series ↔ parallel** (DeMorgan).
4. Connect `VDD – PUN – output – PDN – GND`, then connect the common inputs.

**Example** `F = (AB + C)'`
```
PDN:  F' = AB + C             → (A series B) parallel C
PUN:  F  = (A' + B')·C'        → (A parallel B) series C      (DeMorgan)
```
![EE476_L04_type1_example|750](Picture/EE476_L04_type1_example.png)

**Exercise** — 1. `Z = (AB)'` (NAND2)  2. `Z = (AB + CD)'` (AOI22)

![EE476_L01_cmos_examples|750](Picture/EE476_L01_cmos_examples.png)

| Gate | PDN | PUN |
|---|---|---|
| `Z = (AB)'` | A, B in series | A, B in parallel |
| `Z = (AB + CD)'` | (A–B) ∥ (C–D) | (A∥B) – (C∥D) |

## 6. Type I + Inverter
- `Z = AB` can't be written in PUN/PDN form (it's non-inverting).
- PMOS in the PDN and/or NMOS in the PUN? **No** — output is not full swing: `VZ,min > 0`, `VZ,max < VDD`.
- → Use a CMOS inverter: **AND = NAND + INV**.

## 7. Type II: Tri-State Inverter & CMOS MUX
- **Tri-state inverter** (**not** a static CMOS gate — not always a strong 0/1 at steady state): `Y = S·A' + S'·z`.
- Two tri-state inverters (enabled by S and S') → **CMOS MUX** (inverting): `Y = (S·A + S'·B)'`.

![EE476_L04_tristate_mux|800](Picture/EE476_L04_tristate_mux.png)

**N:1 MUX comparison** — encoded 4:1: `Y = S1S0·I3 + S1S0'·I2 + S1'S0·I1 + S1'S0'·I0`
| Style | Note |
|---|---|
| Tri-state CMOS MUX | Full swing, most transistors (4-high stacks) |
| Transmission-gate MUX | Compact, needs S and S' |
| PTL + CMOS inverter | Smallest; inverter restores the level |

## 8. Other Static CMOS Designs
- e.g. **mirror full adder** (L12): `Co = AB + ACi + BCi`, `S = ABCi + A'B'Ci + A'BCi' + AB'Ci' = Co'(A + B + Ci) + ABCi`.

## 9. Bubble Propagation (DeMorgan)
![EE476_L04_bubble|700](Picture/EE476_L04_bubble.png)
- Push a bubble through a gate: **AND ↔ OR**. Two bubbles on one wire cancel.

**Canonical SOP and POS** — any Boolean expression can be rewritten in SOP or POS form, e.g. `A(B + C'D) + (A + C)'D = AB + AC'D + A'C'D`.
- The same 3-term SOP circuit (as drawn on the slide) in two styles:

![EE476_L04_sop_nand|800](Picture/EE476_L04_sop_nand.png)

> 💡 **Static CMOS gates are best when outputting inverted outputs.** Build SOP as NAND–NAND (and POS as NOR–NOR), not AND–OR.

## 10. Latch
`Q = E·D + E'·Q` — level-triggered, retains state when disabled.
| Variant | Equation |
|---|---|
| Positive latch | `Q = E·D + E'·Q` |
| Negative latch | `Q = E·Q + E'·D` |
| Inverted output | `Q' = E·D' + E'·Q'` |

![EE476_L04_latch|800](Picture/EE476_L04_latch.png)

| Version | Idea | Problem |
|---|---|---|
| v0: TG + output cap | Charge on the output cap keeps the state | **Leaks** and loses state over time |
| Fix #1: feedback loop | Cross-coupled inverters hold Q | TG and the feedback inverter **fight** when flipping the state → must tune drive strengths; short-circuit current = high power |
| Fix #2: MUX | Select D when enabled, select fed-back Q when disabled | No fighting ✔ |

## 11. Flip-Flop
- **Edge-triggered**. Master (negative latch) + slave (positive latch) sharing clk → **rising-edge** DFF; swap for falling-edge.

![EE476_L04_flipflop|800](Picture/EE476_L04_flipflop.png)
- While clk = 0 the master follows D (N = D) and the slave holds; at the rising edge the master freezes and the slave copies N to Q.
- Many flip-flop designs exist (more in L11).
