# DC Characteristics (Transfer Function, Noise Margin, Hold Resistance)

## Big Picture
- CMOS gate analysis has 4 aspects: **static (DC)**, **dynamic (delay)**, **power**, **sizing**. This lecture = DC.
- **DC transfer function (VTC)**: sweep Vin, solve **Ip = In** at steady state, track which region each transistor is in.
- Balanced ideal inverter flips at **Vinv = Vdd/2**. **β-ratio**: stronger NMOS → Vinv moves **down**; stronger PMOS → **up**.
- **Noise margins** come from the unity-gain (slope = −1) points. **Hold resistance** = how hard a gate holds its output (crosstalk).

---

## 1. CMOS Gate Analyses (roadmap)
| Aspect | Metrics | Lecture |
|---|---|---|
| Static (DC) | Noise margin, hold resistance | L06 |
| Dynamic | Cross-over current, drive strength, switching delay | L07–08 |
| Power | Leakage, switching, glitch, short-circuit | L09 |
| Sizing | Transistor / gate sizing | L07–08 |

## 2. Inverter DC Transfer Function — Setup
- Assume **balanced** (βp = βn = β, Vth,p = Vth,n = Vth) and **ideal** Shockley (no CLM).
- Load is capacitive; at DC the cap value doesn't matter.
```
Vsg,p = Vdd − Vin       Vgs,n = Vin
Vsd,p = Vdd − Vout      Vds,n = Vout
```
- Method: find which region each MOS is in as Vin changes, then solve **Ip = In**.

## 3. Operating Regions
| Region | NMOS | PMOS | Vin range / Vout |
|---|---|---|---|
| 1 | Cutoff | Linear | 0 < Vin < Vth → In = 0 → Ip = 0 → Vsd,p = 0 → **Vout = Vdd** |
| 3 | Saturation | Linear | Vin ↑: In = ½β(Vin − Vth)² ↑ → PMOS must carry it → Vsd,p ↑ → **Vout ↓** |
| 4 | Saturation | Saturation | `½β(Vdd − Vin − Vth)² = ½β(Vin − Vth)²` → **Vin = Vdd/2**, **infinite gain** (ideal) |
| 5 | Linear | Saturation | Ip = ½β(Vdd − Vin − Vth)² ↓ → Vds,n ↓ → **Vout ↓↓** |
| 7 | Linear | Cutoff | Vin > Vdd − Vth → Ip = 0 → Vds,n = 0 → **Vout = 0** |
- Regions 2 (cutoff/sat) and 6 (sat/cutoff) don't occur on the VTC.
```
Vout
Vdd ┤━━━━━━━╮               1: N off,  P lin
    │        ╲              3: N sat,  P lin
    │         ┃  4 (vertical at Vdd/2)
    │          ╲            5: N lin,  P sat
  0 ┤           ╰━━━━━━━    7: N lin,  P off
    └──┬────┬────┬────┬── Vin
      Vth  Vdd/2   Vdd−Vth
```

**Alternative view (load-line)**: overlay NMOS In–Vout curves and PMOS Ip–Vout curves for the same Vin; the **crossing point** is the operating Vout.

**Inversion point** `Vinv`: where Vin = Vout. = **Vdd/2** for a balanced ideal inverter.

## 4. Non-Balanced / Non-Ideal VTC
| Change | Effect |
|---|---|
| **Lower Vth** | Transition region starts earlier / ends later (wider) |
| **CLM** | In region 4: `½β(Vdd−Vin−Vth)²(1+λ(Vdd−Vout)) = ½β(Vin−Vth)²(1+λVout)` → finite slope: Vin ↑ ⇒ Vout ↓ smoothly (finite gain) |
| **βn > βp** | `βp(Vdd−Vin−Vth)² = βn(Vin−Vth)²` → need Vdd − Vin > Vin → **Vinv < Vdd/2** ("**β-ratio effect**") |

> 💡 Stronger pull-down shifts the VTC **left** (switches at lower Vin); stronger pull-up shifts it **right**.

## 5. Input Values' Impact on a NAND2 VTC
NAND2: PMOS A ∥ PMOS B; NMOS **A on top (next to output)**, **B at bottom (next to GND)**, internal node **Vx** between them.

| Case | PUN | PDN | Effect |
|---|---|---|---|
| Baseline VA = VB = Vin | Both PMOS on | Both NMOS driven by Vin | — |
| VB = Vdd, sweep A | MpB cutoff → **weaker PUN** | MnB fully on → **stronger PDN** | ≈ βp ↓, βn ↑ → Vinv ↓ |
| VA = Vdd, sweep B | MpA cutoff → same weaker PUN | MnA has Vgs = Vdd − Vx (< Vdd) | Numerically **strongest PDN** |

**Worked solution** (Vdd = 1.2 V, Vth = 0.2 V, equal β) — Notes II corrections
- **(a) VA = Vinv, VB = Vdd**: MpA sat, MpB cutoff, MnA sat, MnB linear.
  - `IpA = ½β(1 − Vinv)²`, `InA = ½β(Vinv − Vx − 0.2)²`, `InB = β(1 − 0.5Vx)Vx`
  - IpA = InA ⇒ Vx = 2Vinv − 1.2 → **Vinv ≈ 0.635 V**, Vx ≈ 0.069 V (MnB linear ✓)
- **(b) VB = Vinv, VA = Vdd**: MpA cutoff, MpB sat, MnA linear. First guess MnB linear → solution gives MnB actually **saturated** ✗ → redo:
  - `IpB = ½β(1 − Vinv)² = InB = ½β(Vinv − 0.2)²` → **Vinv = 0.6 V**, then IpB = InA → Vx ≈ 0.434 V ✓

| Case | Vinv |
|---|---|
| (a) A switches, B = Vdd | 0.635 V |
| (b) B switches, A = Vdd | **0.600 V** (stronger PDN) |
| PS3 Q1: VA = Vin, VB = 0 | 0.6 V |
| PS3 Q1: VB = Vin, VA = 0 | 0.565 V |
- Confirmed with SPICE.

> 💡 **Summary rule**: turning the transistor **closer to the output** "more on" makes that PDN/PUN stronger.
> ⚠️ Always **verify the assumed region** after solving — case (b) shows a wrong guess gives a wrong answer.

## 6. DC Intuition: Why Solve Ip = In?
- Output node current `I = Ip − In` charges/discharges the load cap.
- Ip > In → Vout ↑ → Vsd,p ↓ (Ip ↓) and Vds,n ↑ (In ↑ until sat) → gap shrinks.
- Ip < In → Vout ↓ → opposite.
- **Negative feedback → a stable equilibrium exists** where Ip = In.

## 7. Noise Margin
- Find the **unity-gain points** where `dVout/dVin = −1` → define V_IL, V_IH (inputs) and V_OH, V_OL (outputs).
```
NM_L = NM0 = V_IL − V_OL
NM_H = NM1 = V_OH − V_IH
```
- Purpose: **signal regeneration** in a chain of gates. Outside [V_IL, V_IH] the gain magnitude is < 1, so noise **shrinks** stage by stage (δVout < δVin) → signal gets cleaner.
- Between V_IL and V_IH gain > 1 → that's the forbidden/undefined zone.

## 8. Hold Resistance
```
Iout = Ip − In  (= 0 at steady state)
R_hold = (dIout / dVout)^(−1)   with Vin held fixed, dVout → 0
```
- How strongly a gate resists being pushed off its output value.
- Used for **crosstalk & glitch** analysis: two long parallel wires → coupling cap → when the **aggressor** switches, the **victim** glitches; the victim driver's R_hold sets the peak glitch and recovery.
