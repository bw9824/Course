# Power

## Big Picture
- Charging C to Vdd draws **CVdd²** from the supply; half is stored, half burned in the PUN. Discharging burns the stored half in the PDN → **½CVdd² dissipated per transition**.
- Total power = **switching + glitch + short-circuit + static (leakage)**.
- Dynamic power `P = ½ s C Vdd² f` (s = transitions per cycle) = `α C Vdd² f` (α = s/2).
- First-order intuition: **P ∝ Vdd²·f**. Every low-power trick reduces one term — usually trading off performance.

---

## 1. RC Energy
- A capacitor **stores** energy, it doesn't consume it.
```
Q = CV,   dE = V dQ   ⇒   E = ∫ V·C dV = ½ C V²
```

## 2. Model 1: One Gate, Step Inputs, No Leakage
Follow the charges. The only energy source is Vdd; everything ends up as heat.
- Constant-voltage supply: energy drawn = **Vdd·Q**.

| | Rise (0→1) | Fall (1→0) |
|---|---|---|
| Energy drawn from supply | **CVdd²** | 0 |
| Dissipated by PUN | ½CVdd² | 0 |
| Dissipated by PDN | 0 | ½CVdd² |
| **Total dissipated** | **½CVdd²** | **½CVdd²** |
- Caps tied to **Vdd** instead of GND: same result (supply charges them on the fall instead) → `E_dyn = ½ s (C_load1 + C_load2) Vdd²`.

**Activity factor**
- **s** = average number of transitions per clock cycle. Clock: s = 2. Other signals: 0 < s < 1.
- Textbook uses **α = s/2** (average number of rise-and-fall pairs per cycle).
```
P_switching = ½ s C Vdd² f = α C Vdd² f
```

## 3. Model 2: Glitches
- Unequal arrival times make outputs toggle several times before settling (e.g. XOR chain: `0→1→0→1→0`).
```
s = s_logic + s_glitch
P_dynamic = P_switching + P_glitch = ½(s_switching + s_glitch) C Vdd² f
```

## 4. Model 3: Short-Circuit Current
- Real inputs aren't steps; while Vth < Vin < Vdd − |Vth|, **PUN and PDN are both on** → current flows directly Vdd → GND.
- a.k.a. **crossover / crowbar current**.
```
P_dynamic = ½(s_switching + s_glitch) C Vdd² f + P_short-circuit
```

## 5. Model 4: Static (Leakage) Power
- Gate leakage, junction leakage, **subthreshold leakage**.
- Used to be secondary; **critical in modern processes**.
- `W ↑, Vdd ↑, or Vth ↓  ⇒  I_leak ↑`

## 6. Total Power
```
P_gate  = ½ s_logic C Vdd² f + ½ s_glitch C Vdd² f + P_short-circuit + P_static
P_total = ½ Vdd² f Σ_i (s_logic,i + s_glitch,i) C_i + Σ P_sc,i + Σ P_static,i
```
- First-order: **P ∝ Vdd² f** — and f_max itself depends on Vdd (gate delay).

## 7. Power vs. Energy
| Metric | Matters for |
|---|---|
| **Energy** (J per task) | Battery life, datacenter operating cost, sustainability |
| **Power** (W) | Thermal limits: implants, phones (skin temperature), cooling capacity (air vs. liquid) |
- Different metrics, sometimes a trade-off (e.g. run slower at lower power but longer → maybe more leakage energy).

## 8. Switching Probability & Activity Factor
- P = probability a signal is 1, P̄ = 1 − P.
- Assume transitions are **independent** between signals and between cycles (not exact, OK for intuition):
```
s = P(0→1) + P(1→0) = P̄P + PP̄ = 2PP̄
α = P·P̄
```
- Start from inputs with P = 0.5 (α = 0.25) and propagate:

| Gate | P(out = 1) |
|---|---|
| INV | 1 − P_A |
| AND2 | P_A·P_B |
| OR2 | 1 − (1 − P_A)(1 − P_B) |
| NAND2 | 1 − P_A·P_B |
| NOR2 | (1 − P_A)(1 − P_B) |
| XOR2 | P_A(1 − P_B) + (1 − P_A)P_B |
- e.g. NAND2 with random inputs: P = 3/4 → α = 3/16.
- Combine with sizing: `P_switching = Vdd² f Σ α_i C_i`.

## 9. Low-Power & Energy-Efficient Design
| # | Reduce | How | Trade-off |
|---|---|---|---|
| 1 | **s_logic** | Logic restructuring, e.g. `MUX(S, A+B, A+B') → A + MUX(S, B, B')`; **clock gating**; higher-level: pipelining, parallelism, sleep modes | Design effort |
| 2 | **s_glitch** | Balance path delays / logic optimization | |
| 3 | **C** | Technology scaling (Cox ↓ but β ↓); less parasitic & wire cap; smaller W | Slower |
| 4 | **Vdd** | Lower supply, **DVFS**, approximate computing | Slower: τ ∝ Vdd/(Vdd − Vth)^α |
| 5 | **f** | DVFS, **throttling** when overheated | Slower |
| 6 | **P_short-circuit** | Limit max transition time (sharp t_rise/t_fall), proper sizing | Big gates = more C; small gates = slow edges |
| 7 | **P_static** | Higher Vth; **multi-Vt**: high-Vt cells on non-critical paths, low-Vt on critical paths | Slower |

**Clock gating example**
```systemverilog
// Before: flop clocks every cycle, mux recirculates Q
always_ff @(posedge clk) Q <= en ? D : Q;

// After: no clock toggling when en = 0
assign gated_clk = en & clk;   // real designs use a latch-based ICG cell to avoid glitches
always_ff @(posedge gated_clk) Q <= D;
```

> 💡 Vdd is the strongest knob (quadratic) — that's why DVFS is everywhere: drop Vdd **and** f together when full performance isn't needed.
