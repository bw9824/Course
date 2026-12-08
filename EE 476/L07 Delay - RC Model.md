# Delay I: Definitions, RC Model, Elmore Delay, Transistor Sizing

## Big Picture
- Replace each ON transistor with an **effective resistance** `R ∝ 1/W` and every node with a **capacitance** `C ∝ W` → gate = **RC network**.
- Delay of an RC tree = **Elmore delay** `Σ (R from source to node) × C(node)`.
- **Propagation delay t_pd** = worst case (max); **contamination delay t_cd** = best case (min). Input ordering changes both.
- Sizing rule: make the **worst-case path resistance = unit resistance R** (series N → width ×N; PMOS ×2 for mobility).
- Course convention: **μn/μp = 2**, **Cj = Cg**, one unit cap **C** per W_min.

---

## 1. Definitions
| Term | Definition |
|---|---|
| **t_pd** (propagation delay) | Input crosses ½Vdd → output crosses ½Vdd |
| **t_pdr / t_pdf** | Rise delay (out 0→1) / fall delay (out 1→0) |
| **t_r / t_f** | Rise/fall time: output between **0.2Vdd and 0.8Vdd** |
| **t_cd** (contamination delay) | **Minimum** delay (fastest input→output change) |

## 2. Effective Resistance
- Step input on an inverter: `dVout/dt = −In(t)/C`; NMOS goes saturation → linear. Solvable with Shockley but messy.
- Instead find an equivalent R with the same t_pd. RC step response reaches ½Vdd at `RC·ln2`; **convention: drop ln2**:
```
t_pd = R_eff · C
```
**Unit resistance**
- At fixed Vgt, Ids ∝ β ∝ W ⇒ **R_eff ∝ 1/W**.
- Define `R0` = R_eff of a **min-width NMOS**:
```
Rn = R0 · (W_min / Wn)
Rp = R0 · (W_min / Wp) · (μn / μp)        ← PMOS is μn/μp times weaker
```

## 3. Capacitances on a Node
Total cap on a wire (driver output → next gates):
| Part | Made of |
|---|---|
| **C_out** (self-load) | Driver's drain junction caps Cdj + Cgd |
| **C_wire** | Interconnect |
| **C_load** | Gate caps (Cgs, Cgd, Cgb) of all downstream gates |
- **Intermediate nodes** inside a stack (e.g. between series NMOS) have `Cx = Cdj + Csj` and **may also need charging/discharging**.

| Cap | Scaling |
|---|---|
| Gate `Cg = Cgb + Cgs + Cgd` | Cgb = Cox·W·L, overlap & contact ∝ W → **Cg ∝ W** |
| Junction `Cdj ≈ Csj` | Area ∝ W (fixed diffusion length); perimeter = 2·length + width = Cjp0 + kW → **∝ W** |

## 4. Interconnect
- Resistance: `R = ρ·l / (W·t)`; per metal layer ρ and t fixed → **R ∝ l/W**. Wider = lower R but fewer wires (spacing DRC). Vias add R too.
- Classic assumption R_wire ≪ R_transistor — **no longer true** in advanced nodes!
- Capacitance: **C ∝ W·l** + **coupling** (same layer and adjacent layers → crosstalk) + **fringing**.
- Clock nets: route on **top metal** (lowest R) and **interleave VDD–GND–clk** to shield.

## 5. Gate as an RC Network
Assumptions
- Unit cap **C** = gate cap of a W_min transistor (incl. overlap & contact). A transistor of width k·W_min has **gate cap kC** and **junction cap kC** on each S/D (Cj = Cg).
- Ignore diffusion-sharing savings; merged diffusion = one node.
- μn/μp = 2.

Steps
1. Add gate & junction caps to every node.
2. Remove caps that are shorted (both ends on VDD/GND); merge parallel caps — it doesn't matter whether a cap goes to VDD or GND (Miller effect ignored for full-swing digital).
3. Replace ON transistors with effective R.
4. Analyze **falling (PDN)** and **rising (PUN)** separately.

**Example: NAND3**, PMOS 2, NMOS 3 (each path = R)
```
Falling (PDN):                 Rising (PUN, one PMOS on):
Y ─ 9C                         VDD ─R─ Y ─ 9C
│ R/3                                  │ R/3   (through ON NMOS)
x2 ─ 3C                                x2 ─ 3C
│ R/3                                  │ R/3
x1 ─ 3C                                x1 ─ 3C
│ R/3
GND
```
- Output cap: 3 PMOS drains × 2C + top NMOS drain 3C = **9C**.
- Internal nodes: drain + source of neighboring NMOS are **merged diffusion → counted once = 3C**.
- Each input sees gate cap 2C + 3C = **5C** (→ logical effort 5/3, see L08).

## 6. Elmore Delay
```
t_pd = Σ_j ( Σ_{i ≤ j} R_i ) · C_j       (sum over nodes, R = resistance from source to that node)
```
- Chain: `t_pd = R1C1 + (R1 + R2)C2`
- **With branches**: lump the whole off-path branch cap at the **branch point** (ignore its resistance):
```
t_A→B = R1C1 + (R1+R2)(C2 + C5 + C6 + C7) + (R1+R2+R3)C3 + (R1+R2+R3+R4)C4
```
**NAND3**
- Falling worst case: `(R/3)(3C) + (2R/3)(3C) + R(9C) = 12RC`
- Rising worst case (all internal caps charged too): `R(9C + 3C + 3C) = 15RC` (corrected slide value)
  - ⚠️ If you also count the R/3 NMOS resistances on the way to the internal nodes, Elmore gives `9 + 4 + 5 = 18RC` — the **original** slide value that was struck out. The corrected slides (and the 13RC → 12RC fix below) charge internal nodes with **R only**. Confirm which convention the exam expects.

## 7. Input Ordering (NAND3, A top … C bottom)
| Transition | Delay | Why |
|---|---|---|
| t_LH, A=B=1, **C** 1→0 | **15RC** (slides corrected from 18RC) | One PMOS must charge output **and** both internal PDN nodes |
| t_LH, B=C=1, **A** 1→0 | **9RC** | Top NMOS off → internal nodes isolated, only output |
| t_HL, A=B=1, **C** 0→1 | **12RC** | Discharge through all 3 NMOS incl. internal nodes |
| t_HL, B=C=1, **A** 0→1 | **9RC** | Internal nodes already discharged |

> 💡 Put the **latest-arriving** (critical) input on the transistor **closest to the output**.

## 8. Contamination vs. Propagation Delay
Enumerating all single-input toggles for NAND3 (initial ABC / Y):

| Initial | Toggle A | Toggle B | Toggle C |
|---|---|---|---|
| 011 / 1 | t_HL = **9RC** | — | — |
| 101 / 1 | — | t_HL = 11RC | — |
| 110 / 1 | — | — | t_HL = 12RC |
| 111 / 0 | t_LH = **9RC** | t_LH = 12RC (was 13RC) | t_LH = **15RC** (was 18RC) |
- Other initial states: no output change.
- **t_cd = t_min = 9RC**, **t_pd = t_max = 15RC**.
- Both matter: t_pd limits clock speed (setup), t_cd can break hold timing (L11).

## 9. FO4 Delay
- Inverter driving **4 copies of itself** (fan-out of 4). FO4 of a min inverter is a standard **process performance metric**.
- Unit inverter (P=2, N=1): input cap 3C, self-load 3C.
```
t_FO4 = R · (3C self + 4·3C load) = 15RC
R0 = 10 kΩ, C = 0.1 fF  →  t_FO4 = 15 ps
```

## 10. Transistor Sizing
**Intuition** (Wp = Np·W_min, Wn = Nn·W_min, μn/μp = r):
```
t_pdr = R0·C · r/Np        t_pdf = R0·C · 1/Nn
equal rise/fall ⇒ Np = r·Nn
```
**Rules** — goal: each worst-case pull-up/pull-down path resistance = unit R
1. **N transistors in series** → each `W = N·W_min` (×2 more for PMOS).
2. **Parallel** transistors → same width as a single transistor (worst case = only one is on).
3. Apply recursively for series-in-parallel / parallel-in-series.
- Optimize for the **worst case**: a single input transition causing an output transition.
- Annotate the width multiplier next to each transistor.

| Gate | PUN | PDN |
|---|---|---|
| Inverter | 2 | 1 |
| NAND2 | 2, 2 (parallel) | 2, 2 (series) |
| NOR3 | 6, 6, 6 (series) | 1, 1, 1 (parallel) |
| `F = ((A + B)C)'` | (A–B series) 4, 4 ∥ C 2 | (A ∥ B) 2, 2 – C 2 |

## 11. Special Case: Internal Node Voltage
- In a stack with all inputs = Vdd and F = 0, the internal node Vx is not determined by Shockley(+).
- **Course rule: worst case** — assume Cx is **charged** before output falls and **fully discharged** before output rises.
- (Reality: subthreshold leakage, body effect etc. settle it somewhere in between.)
