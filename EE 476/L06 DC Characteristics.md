# DC Characteristics (Transfer Function, Noise Margin, Hold Resistance)

## 1. CMOS Gate Analyses (roadmap)
| Aspect | Metrics | Lecture |
|---|---|---|
| **Static (DC)** | Noise margin, hold resistance | L06 |
| Dynamic | Cross-over current, drive strength, switching delay | L07–08 |
| Power | Static (leakage), switching, glitch & short-circuit power | L09 |
| Sizing | Transistor sizing | L07–08 |
- The CMOS inverter is used as the example.

## 2. Inverter DC Transfer Function — Setup
- Scan Vin, plot **steady-state** Vout.
- Assumptions: **balanced** (βp = βn = β, Vth,p = Vth,n = Vth), **ideal** Shockley (no CLM).
- Static analysis with a capacitive load: at DC the **exact load value doesn't matter**.
- Method: find PMOS/NMOS region transitions as Vin changes, then solve **Ip = In**.
```
Vsg,p = Vdd − Vin       Vgs,n = Vin
Vsd,p = Vdd − Vout      Vds,n = Vout
```
- Mark out the locus of operation in the (Vin, Vout) plane:
  - NMOS cutoff: Vin < Vth. NMOS linear: Vout < Vin − Vth. NMOS saturation: Vout > Vin − Vth.
  - PMOS cutoff: Vin > Vdd − Vth. PMOS linear: Vout > Vin + Vth. PMOS saturation: Vout < Vin + Vth.

## 3. Operating Regions
![EE476_L06_vtc_regions|800](Picture/EE476_L06_vtc_regions.png)

| Region | NMOS | PMOS | Vin range → Vout |
|---|---|---|---|
| 1 | Cutoff | Linear | 0 < Vin < Vth: In = 0 → Ip = 0 → Vsd,p = 0 → **Vout = Vdd** |
| 3 | Saturation | Linear | Vin ↑ > Vth: In = ½β(Vin − Vth)² ↑ → Ip = In ↑ → Vsd,p ↑ → **Vout ↓** |
| 4 | Saturation | Saturation | `½β(Vdd − Vin − Vth)² = ½β(Vin − Vth)²` → **Vin = ½Vdd**; **infinite negative gain** (not in reality, more later) |
| 5 | Linear | Saturation | Vin ↑ < Vdd − Vth: Ip = ½β(Vdd − Vin − Vth)² ↓ → In ↓ → Vds,n ↓ → **Vout ↓↓** |
| 7 | Linear | Cutoff | Vin > Vdd − Vth: Ip = 0 → In = 0 → Vds,n = 0 → **Vout = 0** |
- Regions 2 (cutoff/saturation) and 6 (saturation/cutoff) are crossed out: they never occur on the VTC.

**Alternative perspective (load lines)**: overlay NMOS In–Vout and PMOS Ip–Vout curves; for each Vin the **crossing point of the same-Vin curves** is the operating Vout.

![EE476_L06_loadline|750](Picture/EE476_L06_loadline.png)

**Inversion point** `Vinv`: where Vin = Vout. **Vinv = Vdd/2** for a balanced, ideal inverter.

## 4. Non-Balanced / Non-Ideal Transfer Function
| What changes | Effect |
|---|---|
| **Lower Vth** | Regions 1 and 7 shrink: the transition starts earlier and ends later |
| **CLM** | Region 4: `½β(Vdd−Vin−Vth)²(1+λ(Vdd−Vout)) = ½β(Vin−Vth)²(1+λVout)` → Vin ↑ ⇒ Vout ↓ smoothly → **finite gain** |
| **βn > βp** | `½βp(Vdd−Vin−Vth)² = ½βn(Vin−Vth)²` ⇒ Vdd − Vin > Vin ⇒ **Vinv < ½Vdd** — the "**beta ratio effect**" |

![EE476_L06_beta_ratio|700](Picture/EE476_L06_beta_ratio.png)

> 💡 Stronger pull-down shifts the VTC **left** (switches at a lower Vin); stronger pull-up shifts it **right**.

## 5. Input Values' Impact on the Transfer Function (incl. Notes II Corrections)
NAND2: PMOS A ∥ B; NMOS **A on top (next to F)**, **B at the bottom (next to GND)**, internal node **Vx**. Hint: compare PUN vs PDN strength (stronger = higher effective β).

![EE476_L06_nand2_nor2|850](Picture/EE476_L06_nand2_nor2.png)

| Case | PUN | PDN | Effect vs. baseline (VA = VB = Vin) |
|---|---|---|---|
| VB = Vdd, sweep A | MpB in cutoff → Ip,B = 0 → **weaker PUN** | Vgs,nB = Vdd → **stronger PDN** | ≈ βp ↓, βn ↑ → curve shifts left |
| VA = Vdd, sweep B | Same weaker PUN | MnA fully on, **next to the output** | Numerical solution: **strongest PDN** |
- ⚠️ The original slide claimed "VA = Vdd gives a weaker PDN than VB = Vdd" — marked **INCORRECT** in Notes II.

**Worked solution** (Vdd = 1.2 V, Vth = 0.2 V, equal β) — method: solve for Vinv
- **(a) VA = Vinv, VB = Vdd**: MpA sat, MpB cutoff, MnA sat, MnB assumed linear.
  - `IpA = ½β(1 − Vinv)²`, `InA = ½β(Vinv − Vx − 0.2)²`, `InB = β(1 − 0.5Vx)Vx`
  - IpA = InA ⇒ Vx = 2Vinv − 1.2 (the other root is invalid)
  - IpA = InB ⇒ **Vinv ≈ 0.635 V**, Vx ≈ 0.069 V, I ≈ 0.0668β → confirm MnB linear ✓
- **(b) VB = Vinv, VA = Vdd**: MpA cutoff, MpB sat, MnA linear, MnB first assumed linear → the solution (Vinv ≈ 0.601, Vx ≈ 0.435) shows **MnB is in saturation** ✗ → redo with MnB saturated:
  - `IpB = ½β(1 − Vinv)² = InB = ½β(Vinv − 0.2)²` ⇒ **Vinv = 0.6 V**
  - IpB = InA ⇒ Vx ≈ 0.434 V → confirm MnA linear, MnB saturation ✓

| Gate | Case | Vinv |
|---|---|---|
| NAND2 | (a) VA = Vin, VB = Vdd | 0.635 V |
| NAND2 | (b) VB = Vin, VA = Vdd | **0.600 V** (stronger PDN → lower Vinv) |
| NOR2 (PS3 Q1) | (a) VA = Vin, VB = 0 | **0.600 V** (stronger PUN → higher Vinv) |
| NOR2 (PS3 Q1) | (b) VB = Vin, VA = 0 | 0.565 V |
- PS3 Q1 is a NOR2 with PMOS **A next to VDD** and **B next to the output**. Confirmed with SPICE.

> 💡 **Summary**: turning the transistor **closer to the output "more on"** leads to a stronger PDN/PUN.
> ⚠️ Always **verify the assumed region** after solving — case (b) shows a wrong guess gives a wrong answer.

## 6. DC Intuition: Why Solve Ip = In? (Notes I)
- Output node current `I = Ip − In` charges/discharges the load capacitor.
- **Ip > In** → charging, Vout ↑ → Vsd,p ↓ ⇒ Ip ↓; Vds,n ↑ ⇒ In ↑ (until Vds,n ≥ Vgs,n − Vth) → gap shrinks.
- **Ip < In** → discharging, Vout ↓ → opposite.
- **Negative feedback → a stable equilibrium exists** where Ip = In.

## 7. Noise Margin
- **Unity-gradient points**: `dVout/dVin = −1` → (VIL, VOH) and (VIH, VOL).
```
NM_L = NM0 = VIL − VOL
NM_H = NM1 = VOH − VIH
```
- ⚠️ The slide writes `NM1 = VIH − VOH`; that is negative — the margin is **VOH − VIH** (consistent with the level diagram on the slide).

![EE476_L06_noise_margin|850](Picture/EE476_L06_noise_margin.png)

**Why it matters: signal repeatability** — don't **amplify** noise!

![EE476_L06_noise_chain|750](Picture/EE476_L06_noise_chain.png)
- Outside [VIL, VIH] the gain magnitude is **< 1**: a noisy V0 = 1 gives V1 ≈ 0, then V2 = 1 with V2 > V0 → `|δVout| < |δVin|` → **better signal** each stage.
- Between VIL and VIH (the **indeterminate region**) |gain| > 1.

## 8. Hold Resistance
```
Iout = Ip − In  (= 0 at steady state)
R_hold = (dIout / dVout)^(−1),   dVout → 0,  Vin held unchanged
```
- How strongly a gate holds its output value when something pushes it.
- Useful for **crosstalk and glitch** analyses.

![EE476_L06_crosstalk|800](Picture/EE476_L06_crosstalk.png)
- Example: inverters driving long parallel metal routing → parasitic capacitance (and resistance) between the wires.
- **Crosstalk**: an **aggressor** voltage change causes a glitch on the **victim** through capacitive coupling. R_hold of the victim's driver helps analyze/quantize the **peak glitch**.
