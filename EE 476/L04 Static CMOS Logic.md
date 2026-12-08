# Static CMOS Logic Gates

## Big Picture
- Pass-transistor logic (PTL) loses **Vth** per stage → fix with **transmission gates** or **CMOS**.
- **Static CMOS gate** = PMOS pull-up network (PUN) + NMOS pull-down network (PDN), complementary, one and only one on.
- Design rule: **PDN: AND = series, OR = parallel** → output is automatically **inverted**. PUN is the dual.
- Static CMOS naturally makes **inverting** functions (NAND, NOR, AOI/OAI). Non-inverting → add an inverter.
- Latches need **feedback** to hold state; flip-flop = two latches.

---

## 1. Logic Gate Basics
- Encode 0/1 as **voltage** (GND / VDD), not current → no static power.
- Targets: inverter `Z = A'`, ND3 `Z = (ABC)'`, complex e.g. carry `C4 = G4 + P4G3 + P4P3G2 + P4P3P2G1 + P4P3P2P1G0`.

## 2. Pass Transistor Logic (PTL)
NMOS pass transistor, input on drain, output on source:
```
Vout = z (floating)               if VG < Vth
Vout = min(VG − Vth, Vin)         if VG > Vth
```
- VG,max = Vin,max = VDD → **Vout,max = VDD − Vth** (weak 1).
- PMOS is the mirror: passes strong 1, weak 0 (GND + |Vth|).
- **z** = floating / high impedance.

**PTL MUX**: `Y = S'A + SB`
- MUX is universal: `A' = MUX(A, 1, 0)`, `AB = MUX(A, 0, B)`…
- But an NMOS-only PTL MUX is **not** universal: it needs **S'** as an input.

**Problem: degradation stacks**
```
VX,max = VDD − Vth
VY,max = VDD − 2Vth      ← chained PTL keeps losing
```
- Doesn't scale → follow with a **full-swing inverter** (real-world 4:1 MUX does this).

## 3. Fix #1: Transmission Gate (TG)
- **NMOS ∥ PMOS** with complementary gates (S, S') → strong 0 **and** strong 1.
- TG MUX2: two TGs, selects A or B.
- Still needs complementary select signals.

## 4. Fix #2: CMOS
PTL inverter `A' = MUX(A, 1, 0)` needs A' to make A' (!) and passes only a weak 1 → just use a PMOS for the 1:
- No complementary inputs needed.
- Strong 0 and strong 1.
- No static current (capacitive load, ignoring leakage).
- **Inverter**: PMOS pulls output to VDD, NMOS pulls to GND; exactly one is "on" (not cutoff) at steady state. Both can conduct **during** a transition.

## 5. Static CMOS Gate Design — Type I
1. Rewrite F so that:
   - **PDN**: F' = AND/OR of **plain** inputs.
   - **PUN**: F = AND/OR of **inverted** inputs.
2. Build one network: **AND → series, OR → parallel**.
   - PDN automatically **inverts the output** (it pulls to 0 when its function is true).
   - PUN automatically **inverts the inputs** (PMOS on when input = 0).
3. Build the complementary network: **series ↔ parallel** (DeMorgan).
4. Connect `VDD – PUN – out – PDN – GND` and tie common inputs.

**Example** `F = (AB + C)'`
```
PDN (F' = AB + C):  (A series B) parallel C
PUN (F = A'C' + B'C' = (A' + B')C'):  (A parallel B) series C
```
| Exercise | PDN | PUN |
|---|---|---|
| `Z = (AB)'` (NAND2) | A, B in series | A, B in parallel |
| `Z = (AB + CD)'` (AOI22) | (A–B) ∥ (C–D) | (A∥B) – (C∥D) |

## 6. Type I + Inverter
- `Z = AB` (non-inverting) can't be written as PUN/PDN form.
- PMOS in PDN / NMOS in PUN? **No** — output not full swing (VZ,min > 0, VZ,max < VDD).
- → Build NAND, then a CMOS **inverter**: AND = NAND + INV.

## 7. Type II: Tri-State Inverter & CMOS MUX
- **Tri-state inverter**: `Y = S·A' + S'·z` — not a static CMOS gate (output floats when disabled).
- Two tri-state inverters (one enabled by S, other by S') → **CMOS MUX** (inverting).

**4:1 MUX options** `Y = S1'S0'I0 + S1'S0 I1 + S1S0' I2 + S1S0 I3`
| Style | Note |
|---|---|
| Tri-state CMOS MUX | Full swing, more transistors |
| Transmission-gate MUX | Compact, needs S and S' |
| PTL + CMOS inverter | Smallest, restore level at output |

## 8. Other Styles
- e.g. **Mirror full adder** (covered in L12):
  - `Co = AB + ACi + BCi = (A + B)Ci + AB`
  - `S = ABCi + Co'(A + B + Ci)`

## 9. Bubble Propagation (DeMorgan)
```
(X')' = X
(AB)' = A' + B'      NAND = OR with inverted inputs
(A + B)' = A'B'      NOR  = AND with inverted inputs
```
- Push a bubble through a gate: AND ↔ OR. Two bubbles on one wire cancel.
- e.g. `A(B + CD)` ↔ `(A' + B'(C' + D'))'`

> 💡 **Static CMOS gates are best when producing inverted outputs.** Structure logic as alternating NAND–NAND / NOR–NOR (or AOI/OAI) instead of AND–OR.

## 10. Latch
`Q = E·D + E'·Q` — level-triggered, holds when disabled.
| Variant | Equation |
|---|---|
| Positive latch | `Q = E·D + E'·Q` |
| Negative latch | `Q = E'·D + E·Q` |
| Inverted output | `Q' = E·D' + E'·Q'` |

**Version 0: TG + output cap** — works "kinda": charge on the output cap holds state, but **leaks** away over time.

**Fix #1: add feedback loop** (cross-coupled inverters)
- Problem: when writing a new value, the TG and the feedback inverter **fight** → must size drive strengths carefully, and short-circuit current wastes power.

**Fix #2: use a MUX** — select D when enabled, select fed-back Q when disabled → no fighting.

## 11. Flip-Flop
- **Edge-triggered**: master latch (negative) + slave latch (positive) sharing clk → **rising-edge DFF**. Swap for falling-edge.
- Many FF designs exist (more in L11).
