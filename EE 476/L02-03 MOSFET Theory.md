# MOSFET Theory (Shockley Model, Non-Idealities, Capacitances)

## 1. Why a P-Type Substrate?
1. Why not pure silicon? → the body needs conductivity to be biased.
2. Why not n-type substrate + p-well?
   - **Historical**: NMOS is faster (electron mobility > hole mobility), so NMOS-only logic came first, on p-type substrates.
   - **Technical 1**: biasing a large body to **GND** is better than to VDD.
   - **Technical 2**: the **native** MOSFET (NMOS directly in the substrate) performs better, and NMOS dominates performance.

## 2. Transistor Symbols
| | Source = | Body tied to | Turns on when |
|---|---|---|---|
| **NMOS** | **lower**-voltage terminal | **GND** | Vgs > Vth |
| **PMOS** | **higher**-voltage terminal | **VDD** | Vsg > \|Vth\| |

![EE476_L02_mos_symbols|650](Picture/EE476_L02_mos_symbols.png)
- Drain and source are physically equivalent → you can only infer them from connections/voltages. Body is often omitted.
- Source–body and drain–body P-N junctions are **always reverse-biased** (true for PMOS too: n-well at VDD is the highest voltage).
- Don't confuse MOS symbols with BJT (NPN/PNP) symbols.

## 3. NMOS Structure & Gate Operation
![EE476_L02_nmos_structure|750](Picture/EE476_L02_nmos_structure.png)
- **L** (length) = gate dimension along the current; **W** (width) = perpendicular.

How the gate voltage changes the surface (p-type body at GND):

![EE476_L02_gate_operation|800](Picture/EE476_L02_gate_operation.png)

| Gate voltage | State | What happens |
|---|---|---|
| Vg < 0 | **Accumulation** | Holes attracted to the surface |
| 0 < Vg < Vth | **Depletion** | Holes pushed away, depletion region forms |
| Vg > Vth | **Inversion** | Electrons form an n-type channel → S and D connected |
- For I–V analysis assume **Vs = Vb = GND** and ask: Ids given Vg, Vs, Vd?

## 4. The Shockley Model (Long Channel)
**Assumptions**
- **Long channel**: channel length ≫ source-body / drain-body depletion regions.
- Linear voltage drop from drain to source along the surface.
- Carrier speed ∝ electric field (`v = μE`).
- Ignore all leakage (gate, junction, …).

**Derivation (linear region)**
```
Q_channel = Cg (Vgc − Vt)
Vgc = (Vgs + Vgd)/2 = Vgs − Vds/2
Cg  = κox·ε0·W·L / tox = Cox·W·L,      Cox = εox / tox
v = μE,  E = dVx/dx = Vds / L
t = L / v = L² / (μ·Vds)                     ← time for all charge to reach the drain
Ids = Q / t = μ·Cox·(W/L)·(Vgs − Vt − Vds/2)·Vds
```
Define **gate overdrive** `Vgt = Vgs − Vth` and **β = μ·Cox·W/L**.

**What happens when Vds > Vgt?** The linear formula would bend back down (red dashed) — but physically the current **saturates** at its peak: `Vdsat = Vgt`, `Ids = ½βVgt²`.

### Shockley+ (Shockley + CLM) — memorize
| Region | Condition | Ids |
|---|---|---|
| **Cutoff** | Vgt < 0 | 0 |
| **Linear / Triode** | Vgt > Vds > 0 | `β (Vgt − Vds/2) Vds` |
| **Saturation** | Vds > Vgt > 0 | `½ β Vgt² (1 + λVds)` |

![EE476_L02_iv_curves|750](Picture/EE476_L02_iv_curves.png)
- **W ↑ → β ↑ → Ids ↑**

## 5. What Changes and When?
(Final version, after the L3 errata)

| Parameter | Process-specific? | Transistor-specific? | Changes with Vgs/Vds? |
|---|---|---|---|
| ε0 | No | | |
| μ | **Yes** (slide corrected No → Yes) | No | No¹ |
| κox | Yes | No | |
| tox | Yes | No | |
| Cox | Yes | No | |
| L | Limited options | No | |
| W | | **Yes** | No |
| β | | **Yes** | No |
| Vth | | **Yes** | No² |
| Vgt | | | Yes |
| Vds | | | Yes |
- "Process-specific" = differs between processes (45nm vs 180nm). "Transistor-specific" = differs between transistors on the same chip.
1. Mobility really depends on carrier type, doping, temperature, Vgs, Vds — ignored in Shockley.
2. Vth is affected by Vs (**body effect**) and Vd (**DIBL**).

> 💡 The designer's main knob is **W** (L is usually the minimum) → everything later is written as "multiples of W_min".

## 6. PMOS
- **All voltages and currents are reversed.** Easiest: calculate with absolute values (Vsg, Vsd, |Vth|) and reuse the NMOS equations.
- On when `Vgs < −|Vth,p|`; current flows **source → drain** (Ids < 0); by definition Vs > Vd.

## 7. Intuitions (Notes I)
**NMOS** — source closer to GND, drain closer to VDD
- Vds > 0: raising Vgs (raising Vg) beyond Vth **always** increases Ids.
- Vgs > Vth: raising Vds (raising Vd) increases Ids **until saturation**.

| Fixed Vgs, sweep Vds | Fixed Vds, sweep Vgs |
|---|---|
| Vgs < Vth → cutoff, no current **regardless of Vds** | Vgs < Vth → cutoff |
| Vds < Vgt → linear: rises, but at a **decreasing rate** | Vth < Vgs < Vds + Vth → **saturation**: grows **quadratically**, regardless of Vds |
| Vds ≥ Vgt → saturation: fixed current | Vgs > Vds + Vth → **linear**: grows **linearly** with Vgs |

![EE476_L02_ids_vgs|600](Picture/EE476_L02_ids_vgs.png)

**PMOS** — source closer to VDD, drain closer to GND
- Vsd > 0: raising Vsg (**lowering Vg**) beyond |Vth| always increases Isd.
- Vsg > |Vth|: raising Vsd (**lowering Vd**) increases Isd until saturation.

## 8. Exercise: CMOS Inverter with Shockley
κox = 4, ε0 = 9×10⁻¹⁴ F/cm, tox = 360 Å, L = 50 nm, Vdd = 1.2 V, μn = 500, Wn = 50 nm, μp = 250, Wp = 100 nm, Vtn = Vtp = 0.2 V. Find Vout at steady state.

![EE476_L03_exercise_inverter|500](Picture/EE476_L03_exercise_inverter.png)

| Vin | NMOS | PMOS | Vout |
|---|---|---|---|
| 0 | cutoff | linear with I = 0 → Vsd = 0 | **1.2 V** |
| 1.2 V | linear with I = 0 → Vds = 0 | cutoff | **0 V** |
| 0.6 V | saturation | saturation | **Inversion point** (Vdd/2): ideal model gives infinite gain → Vout not unique (anywhere 0.4–0.8 V); CLM resolves it (L06) |

## 9. Channel Length Modulation (CLM)
- Once `Vds > Vgs − Vth`, a depletion region forms in the channel near the drain (**pinch-off**). The voltage drop across it is steep and blasts carriers across.
- Shockley assumes that depletion region is **narrow** (ΔL ≪ L, long channel) and **fixed-width** (L independent of Vds).
- Reality: it widens as Vds ↑ → first-order `ΔL/L = λVds` (ΔL ≪ L still holds).
```
Idsat = ½ μCox (W/L_eff) Vgt²,   L_eff = L − ΔL = L(1 − ΔL/L)
      ≈ ½ β Vgt² (1 + λVds)          because 1/(1−x) ≈ 1 + x for x ≈ 0
```
![EE476_L03_clm|800](Picture/EE476_L03_clm.png)
- ⚠️ This λ is **not** the λ (half feature size) used for layout rules.

## 10. Non-Ideal I–V Characteristics (W&H 2.4) — qualitative only
| Effect | Cause | Result |
|---|---|---|
| **Velocity saturation** | Carrier speed increases **sub-linearly** at high **lateral** field | Ids lower than Shockley at **high Vds** |
| **Mobility degradation** | Carriers scatter at high **vertical** field | Ids lower than Shockley at **high Vgs** |
| **Body effect** | V_SB > 0 | **Vth ↑** |
| **DIBL** (drain-induced barrier lowering) | High Vds | **Vth ↓**; can be lumped into CLM at high Vgs; biggest impact = more subthreshold leakage at Vgs < Vth |
| **Short-channel effect** | Shorter L | **Vth ↓** |
| **Subthreshold leakage** | Ids ≠ 0 when Vgs < Vth | Grows **exponentially** with Vgs |
| **Gate leakage** | Quantum tunneling through the gate capacitor | Gate current |
| **Junction leakage** | Reverse-biased S/D–body diodes | Current from drain & source into the body |

![EE476_L03_nonideal|800](Picture/EE476_L03_nonideal.png)
- Velocity saturation & mobility degradation = **lower Ids than Shockley**.

## 11. Gate & Parasitic Capacitances
![EE476_L03_capacitances|600](Picture/EE476_L03_capacitances.png)

| Capacitor | Source | Scales with | Wanted? |
|---|---|---|---|
| **Cgc** (gate–channel) | Gate oxide, `Cgc = Cox·W·L` | **WL** | Desired **in a range**: too high = more charge = slower & more energy; too low = bad gate control = slower |
| **Overlap** (Cgs, Cgd) | Self-aligned S/D diffuse under the gate during fab | W | Parasitic: `Cgs = Cgsol·W + …` |
| **Contact** (Cgs, Cgd) | Gate to the metal contacts of S/D | W | Parasitic: `Cgs = Cgsol·W + αW` |
| **Junction** (Csb, Cdb) | Reverse-biased P-N junction = leaky cap | W (area + perimeter) | Parasitic |
- **Total gate capacitance** `Cg = Cgc + Cgs + Cgd`: Cgc ∝ WL is the primary factor; Cgs, Cgd ∝ W are secondary.
- Secondary effect: Cgc is **minimum at Vgb ≈ Vth** — below Vth, raising Vgb widens the depletion region (thicker effective insulator); above Vth the inversion layer forms and the insulator becomes thin again.
- Effective gate capacitance changes with the FET's state during a transition (Miller-type effects: the drain moving opposite to the gate makes Cgd look bigger).

**Junction capacitance**
- **Area term**: below drain/source. **Perimeter term**: around drain/source.
- Reducing it:
  - Smaller S/D — but too small reduces S/D conductivity.
  - **Halo doping**: p+ around the n+ S/D → widens the depletion region, reduces junction cap (causes other problems in advanced nodes).
  - **SOI** (silicon-on-insulator): buried insulator removes the area junction cap — expensive, superseded by FinFET etc.
