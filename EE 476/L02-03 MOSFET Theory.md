# MOSFET Theory (Shockley Model, Non-Idealities, Capacitances)

## Big Picture
- **Shockley model** = the ideal I–V equations: cutoff / linear / saturation. Add **CLM (λ)** → "Shockley+" model used for the whole course.
- Non-ideal effects (velocity saturation, body effect, DIBL, leakage…) — only need to know **qualitatively** what each affects.
- Capacitances: **gate cap ∝ W** (mostly WL), **junction cap ∝ W** → these set delay & power later.

---

## 1. Why a P-Type Substrate?
1. Not pure Si → body needs conductivity to be biased.
2. Not n-substrate + p-well:
   - Historical: NMOS is faster (electrons > holes mobility) → NMOS-only logic came first on p-substrate.
   - Biasing a big body to **GND** is better than to VDD.
   - The **native** device (NMOS in substrate) performs better, and NMOS dominates performance.

## 2. Symbols & Conventions
| | Source is the… | Body tied to | On when |
|---|---|---|---|
| **NMOS** | **lower** voltage terminal | **GND** | Vgs > Vth |
| **PMOS** | **higher** voltage terminal | **VDD** | Vsg > \|Vth\| |
- S/D are physically symmetric → you infer them from the connection/voltages.
- Body is often omitted in symbols. S-B and D-B junctions are **always reverse-biased** (no DC current into body).
- Don't confuse with BJT symbols.

## 3. The Shockley Model (Long Channel)
**Assumptions**: long channel (L ≫ depletion widths), linear voltage drop along channel, carrier velocity ∝ field (`v = μE`), no leakage.

**Derivation (linear region)**
```
Q_channel = Cg (Vgc − Vt),   Vgc = (Vgs + Vgd)/2 = Vgs − Vds/2
Cg = Cox·W·L,                Cox = ε_ox / t_ox = κ_ox ε0 / t_ox
v = μE = μ Vds / L    →  transit time t = L / v = L² / (μ Vds)
Ids = Q / t = μ Cox (W/L) (Vgs − Vt − Vds/2) Vds
```
Define **gate overdrive** `Vgt = Vgs − Vth` and **β = μ Cox W/L**.

### Shockley+ (with CLM) — memorize this
| Region | Condition | Ids |
|---|---|---|
| **Cutoff** | Vgt < 0 | 0 |
| **Linear / Triode** | Vgt > Vds > 0 | `β (Vgt − Vds/2) Vds` |
| **Saturation** | Vds > Vgt > 0 | `½ β Vgt² (1 + λVds)` |
- Boundary: **Vdsat = Vgt**. Saturation current is (ideally) independent of Vds.
- **W ↑ → β ↑ → Ids ↑**

## 4. What Changes and When?
| Parameter | Process-specific? | Transistor-specific? | Changes with Vgs/Vds? |
|---|---|---|---|
| ε0 | No | No | No |
| μ | Yes | No¹ | No¹ |
| κ_ox, t_ox, Cox | Yes | No | No |
| L | Yes | Limited options | No |
| W | Yes | **Yes** | No |
| β | Yes | **Yes** | No |
| Vth | Yes | No² | No² |
| Vgt, Vds | — | — | **Yes** |
1. Mobility really depends on carrier type, doping, temperature, Vgs, Vds — ignored in Shockley.
2. Vth really depends on Vs (**body effect**) and Vd (**DIBL**).

> 💡 Designers' main knob is **W** (L is usually minimum). That's why everything later is written as "multiples of W_min".

## 5. PMOS
- All voltages & currents reversed. Easiest: **use absolute values** (Vsg, Vsd, |Vth|) and the same equations.
- On when `Vgs < −|Vth,p|`; current flows **source → drain**.

## 6. Intuitions (Notes I)
**NMOS** — source near GND, drain near VDD
- Vds > 0: raising Vgs beyond Vth **always** increases Ids.
- Vgs > Vth: raising Vds increases Ids **until saturation**.

| Fixed Vgs, sweep Vds | Fixed Vds, sweep Vgs |
|---|---|
| Vgs < Vth → cutoff, 0 regardless of Vds | Vgs < Vth → cutoff |
| Vds < Vgt → linear: rises, but slower and slower | Vth < Vgs < Vds + Vth → **saturation**: grows **quadratically** |
| Vds ≥ Vgt → saturation: flat | Vgs > Vds + Vth → **linear**: grows **linearly** |

**PMOS** — source near VDD, drain near GND
- Vsd > 0: **lowering Vg** increases Isd. Vsg > |Vth|: **lowering Vd** increases Isd until saturation.

## 7. Exercise: CMOS Inverter with Shockley
Given Vdd = 1.2 V, Vtn = Vtp = 0.2 V, L = 50 nm, μn = 500, Wn = 50 nm, μp = 250, Wp = 100 nm.
- `βn ∝ μn·Wn = 500·50`, `βp ∝ μp·Wp = 250·100` → **βn = βp → balanced inverter**.

| Vin | NMOS | PMOS | Vout |
|---|---|---|---|
| 0 | cutoff | linear (I = 0 → Vsd = 0) | **1.2 V** |
| 1.2 V | linear (I = 0 → Vds = 0) | cutoff | **0 V** |
| 0.6 V | sat | sat | **Inversion point** (Vdd/2). Ideal model gives infinite gain → Vout not uniquely defined (anywhere 0.4–0.8 V); CLM resolves it |

## 8. Channel Length Modulation (CLM)
- In saturation the channel **pinches off** near the drain; Shockley assumes that depletion region is narrow and fixed.
- Reality: it widens as Vds ↑ → effective length shrinks: `ΔL/L = λVds` (still ΔL ≪ L).
```
Idsat = ½ μCox (W/L_eff) Vgt²,  L_eff = L(1 − ΔL/L)
      ≈ ½ β Vgt² (1 + λVds)        (1/(1−x) ≈ 1+x)
```
- ⚠️ This λ is **not** the λ (half feature size) used in layout rules.

## 9. Non-Ideal I–V Effects (qualitative)
| Effect | Cause | Result |
|---|---|---|
| **Velocity saturation** | Carrier speed sub-linear at high **lateral** field | Ids lower than Shockley at **high Vds** |
| **Mobility degradation** | Carriers scatter at high **vertical** field | Ids lower than Shockley at **high Vgs** |
| **Body effect** | V_SB > 0 | **Vth ↑** |
| **DIBL** | High Vds lowers the barrier | **Vth ↓** → mainly ↑ subthreshold leakage; at high Vgs can be lumped into CLM |
| **Short-channel effect** | Shorter L | **Vth ↓** |
| **Subthreshold leakage** | Vgs < Vth but Ids ≠ 0 | Grows **exponentially** with Vgs |
| **Gate leakage** | Quantum tunneling through thin oxide | Gate current |
| **Junction leakage** | Reverse-biased S/D–body diodes | Current into body |

## 10. Capacitances
```
          Cgs   Cgd
       ┌───┤ G ├───┐
       S     │     D
      Csb   Cgb   Cdb
             B
```
| Capacitor | Source | Scales with | Wanted? |
|---|---|---|---|
| **Cgc (gate–channel)** | Gate oxide, `Cox·W·L` | **WL** | Yes, but in a range (too high = slow & energy; too low = weak gate control) |
| **Overlap** (Cgs, Cgd) | Self-aligned S/D diffuse under the gate | W | Parasitic |
| **Contact** (Cgs, Cgd) | Metal contacts near gate | W | Parasitic |
| **Junction** (Csb, Cdb) | Reverse-biased P-N junction (leaky cap) | W (area + perimeter) | Parasitic |
- **Total gate cap** `Cg = Cgc + Cgs + Cgd`: Cgc ∝ WL is primary; overlap/contact ∝ W is secondary.
- Secondary: Cgc is **minimum at Vgb ≈ Vth** (depletion widens effective insulator, then inversion layer forms and shrinks it again).
- Effective gate capacitance changes with the transistor's state during a transition (Miller-like effects).

**Reducing junction capacitance**
- Smaller S/D (but less conductive).
- **Halo doping**: p+ around n+ S/D — widens depletion, ↓ junction cap (problems at advanced nodes).
- **SOI** (silicon-on-insulator): buried oxide removes area junction cap — expensive, superseded by FinFET.
