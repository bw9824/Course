# Delay I: Definitions, RC Model, Elmore Delay, Transistor Sizing

## 1. Definitions
![EE476_L07_delay_def|800](Picture/EE476_L07_delay_def.png)

| Term | Definition |
|---|---|
| **t_pd** (propagation delay) | From the input passing ½Vdd to the output passing ½Vdd |
| **t_pdr / t_pdf** | Rise delay (output 0 → 1) / fall delay (output 1 → 0) |
| **t_r / t_f** | Rise/fall time: time for the **output** to pass between **0.2Vdd and 0.8Vdd** |
| **t_cd** (contamination delay) | **Minimum** delay (fastest input → output change) — §8 |

## 2. Effective Resistance
- Initially Vout = Vdd; set Vin = Vdd (ideal step input). Transient: Vout ↓ until 0.
  - `dVout/dt = dQout/dt / C = −In(t)/C`; NMOS goes saturation → linear.
  - Mathematically solvable with Shockley, but messy.
- Find an **equivalent R with the same t_pd**:

![EE476_L07_eff_res|800](Picture/EE476_L07_eff_res.png)
- RC step response: `t(Vout = ½Vdd) = RC·ln2`. **Convention: omit ln2** → `t_pd = R_eff · C`.

**Unit resistance**
- At fixed Vgt and any given Vds, `Ids ∝ β ∝ W` ⇒ **R_eff ∝ 1/W**.
- Define `R0 = R_eff,nmos(W = W_min)` as the "unit resistance":
```
Rn = (W_min / Wn) · R0
Rp = (W_min / Wp) · (μn / μp) · R0       ← PMOS is μn/μp times weaker
```

## 3. Parasitic Capacitors — "What's the total capacitance on the red wire?"
![EE476_L07_cap_components|800](Picture/EE476_L07_cap_components.png)

| Component | Made of |
|---|---|
| **C_out** | Self-load of the driving gate: its drain junction caps Cdj (+ Cgd) |
| **C_wire** | Aggregate load of the interconnect |
| **C_load** | Aggregate load of the downstream gates: their Cgs, Cgd, Cgb |
- **Intermediate capacitors** may need to be charged/discharged too: e.g. in a 2-stack, `Cx = Cdj + Csj` must be discharged when Vout drops.

| Capacitance | Scaling |
|---|---|
| Gate: `Cgb = Cox·W·L ∝ W`; `Cgs = Cgs,overlap + Cgs,contact-coupling`, each ∝ W (same for Cgd) | **Cg = Cgb + Cgs + Cgd ∝ W** |
| Junction: area term ∝ W (fixed junction length; improved by diffusion sharing); perimeter = 2× junction length + 1× width = Cjp0 + kW | **Cdj ≈ Csj ∝ W** |

## 4. Interconnect (Wire)
- Resistance `R = ρl / (W·t)`; per metal layer ρ and thickness t are fixed ⇒ **R ∝ l/W**.
  - Wider wire = lower R, but lower routing density (spacing DRC).
  - Conventionally `R_wire ≪ R_transistor`, so delay was dominated by gates — **not true anymore!** Vias add resistance too.
- Capacitance: **coupling** (same layer & adjacent layers → crosstalk), **fringing** field; intuition **C ∝ W·l**.
  - Most important for the **clock network**: route on top metal (lowest R); interleave VDD – GND – clock …

## 5. Transistor Sizing Intuition & Annotation
- `Wp = Np·W_min`, `Wn = Nn·W_min`, `μn/μp = r`:
```
t_pdr = (r / Np)·R0·C        t_pdf = (1 / Nn)·R0·C
want t_pdr = t_pdf  ⇒  Np = r·Nn
```
- Annotate the **width multiplier** next to each transistor, e.g. Wp = 2W_min, Wn = 3W_min.

## 6. Gate as an RC Network
**Assumptions**
- "Unit capacitor" **C** = gate cap of a W_min transistor (incl. overlap & contact). Width k·W_min ⇒ **gate cap kC**, **junction cap kC** on each S/D (**Cj = Cg**).
- Diffusion sharing: ignore the savings from sharing; **merged diffusion = one diffusion** (counted once).
- μn/μp = 2.

**Steps**: add gate and junction caps → remove shorted caps, combine parallel caps (whether a cap goes to VDD or GND doesn't matter; Miller effect ignored for full-swing digital) → apply effective resistances → analyze falling (PDN) and rising (PUN) separately.

**Example: NAND3**, P = 2, N = 3 (each path = unit R)

![EE476_L07_nand3_rc|850](Picture/EE476_L07_nand3_rc.png)
- Output: 3 PMOS drains × 2C + top NMOS drain 3C = **9C**. Internal nodes: merged diffusion counted once = **3C** each. Each input sees 2C + 3C = **5C** (→ logical effort 5/3, L08).

## 7. Elmore Delay
```
t_pd = Σ_{j=1..n} ( Σ_{i=1..j} R_i ) · C_j        (each cap × total resistance from the source to it)
```
![EE476_L07_elmore|850](Picture/EE476_L07_elmore.png)
- **With branches**: capacitance is **lumped at the branch point**, ignoring the resistance on the branch.

**NAND3**
- Falling worst case: `(R/3)(3C) + (2R/3)(3C) + R(9C) = 12RC`
- Rising worst case (one PMOS charges output + both internal PDN caps): **15RC** (course value)
  - ⚠️ The slides first said **18RC** and were corrected to 15RC (charging both intermediate PDN caps). 18RC is what you get if the R/3 NMOS resistances are counted on the way to the internal nodes (`9 + 4 + 5`). The same correction changed 13RC → 12RC in §9. Use the course's values, but ask if unsure which convention the exam wants.

## 8. Input Ordering (NAND3: A next to Y … C next to GND)
| Transition | Delay | Why |
|---|---|---|
| t_LH, A = B = 1, **C** 1→0 | **15RC** | One PMOS charges the output **and** both intermediate PDN caps |
| t_LH, B = C = 1, **A** 1→0 | **9RC** | One PMOS on, intermediate nodes not charged (A off isolates them) |
| t_HL, A = B = 1, **C** 0→1 | **12RC** | Discharge through all 3 NMOS incl. internal nodes |
| t_HL, B = C = 1, **A** 0→1 | **9RC** | Internal nodes already discharged |

> 💡 Put the **latest-arriving** (critical) input on the transistor **closest to the output**.

## 9. Contamination vs. Propagation Delay
All single-input toggles for NAND3 (initial ABC / Y):

| Initial | Toggle A | Toggle B | Toggle C |
|---|---|---|---|
| 011 / 1 | t_HL = **9RC** | — | — |
| 101 / 1 | — | t_HL = 11RC | — |
| 110 / 1 | — | — | t_HL = 12RC |
| 111 / 0 | t_LH = **9RC** | t_LH = 12RC (was 13RC) | t_LH = **15RC** (was 18RC) |
- Other initial states (000/1, 001/1, 010/1, 100/1): no output change.
- **t_cd = t_min = 9RC**, **t_pd = t_max = 15RC**.
- Both are critical in **timing analyses** of sequential elements (clock network, flip-flops): t_pd → setup, t_cd → hold (L11).

## 10. FO4 Delay
- **Fan-out of 4**: an inverter driving four instances of itself. FO4 of a min-width inverter is often used to **evaluate a technology process** (e.g. 180nm).

![EE476_L07_fo4|650](Picture/EE476_L07_fo4.png)
```
unit inverter (P=2, N=1): input cap 3C, self-load 3C
t_pd,FO4 = R(3C + 4·3C) = 15RC
R0 = 10 kΩ, C = 0.1 fF  →  t_pd,FO4 = 15 ps
```

## 11. Transistor Sizing Basics
Goal: make **each rise/fall path's effective resistance = unit resistance**.
- Optimize for the **worst case**: a **single** input transition causes the output transition.
- Keep μn/μp in mind — course uses **2**.

**Method**
1. **N transistors in series** → each `W = N·W_min` (×2 more for PMOS).
2. **Transistors in parallel** → same width as if there were one single transistor.
3. **Recursively**: a parallel group in a series group, a series group in a parallel group.

![EE476_L07_sizing|850](Picture/EE476_L07_sizing.png)

| Gate | PUN | PDN |
|---|---|---|
| Inverter | 2 | 1 |
| NAND2 | 2, 2 (parallel) | 2, 2 (series) |
| NOR3 | 6, 6, 6 (series) | 1, 1, 1 (parallel) |
| `F = ((A + B)C)'` | A–B series: 4, 4 ∥ C: 2 | A ∥ B: 2, 2 – C: 2 |

## 12. Special Case: Internal Node Voltage
- Gate `F = ((A + B)C)'`: Cx = node between the series PMOS A and B.
- When VA = VB = VC = Vdd ⇒ VF = 0, both A and B PMOS are off, so **Vx is unknown** with Shockley or Shockley+.
- **Course rule — worst case**: assume Cx is **charged before the output falls**, and **fully discharged before the output rises**.
- Considering secondary effects: when Vgs < Vth, leakage current ∝ Vds^α, so given long enough time `Vx ≈ ½(VF + Vdd)`. But Vsg,A = 0 while Vsg,B = Vx − Vdd < 0, and leakage also depends on the subthreshold gate voltage — not to mention the body effect on Vth.
