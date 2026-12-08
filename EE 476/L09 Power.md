# Power

## 1. RC Energy
- A capacitor **stores** energy but does not consume it.
```
Q = CV,   dE = V·dQ   (energy increased by the amount held by the added charge)
E = ∫dE = ∫V dQ = ∫V·d(CV) = C∫V dV = ½CV²
```

## 2. Model 1: One Gate, Step Inputs, No Leakage
Start with a first-order model and refine. Intuition: **conservation of energy — follow the charges**.
- Only source of energy input: the voltage supply (Vdd). At the end of the day all energy drawn is dissipated as **heat** (transistors are resistive!).
- Energy drawn from a constant-voltage supply = charge × voltage: `E = Vdd·Q`.

![EE476_L09_charge_flow|850](Picture/EE476_L09_charge_flow.png)
- Output 0 → 1: PUN on, PDN off, charges the load `Q = C·Vdd` → energy drawn **C·Vdd²**. Not to be confused with dissipated energy: ½CVdd² stored in the cap, ½CVdd² dissipated as heat by the **PUN**.
- Output 1 → 0: PUN off, PDN on, discharges the load. **No energy drawn** from the supply; the stored ½CVdd² is dissipated by the **PDN**.

| | Grounded rise | Grounded fall | Vdd-biased rise | Vdd-biased fall |
|---|---|---|---|---|
| Energy drawn from supply | CVdd² | 0 | **CVdd²** | 0 |
| Dissipated by PUN | ½CVdd² | 0 | ½CVdd² | 0 |
| Dissipated by PDN | 0 | ½CVdd² | 0 | ½CVdd² |
| **Total dissipated** | **½CVdd²** | **½CVdd²** | **½CVdd²** | **½CVdd²** |
- "Vdd-biased" = load capacitor tied to Vdd instead of GND — same result (follow the charge!).

**Activity factor**
- Dissipation `E = ½CVdd²` per transition. Digital circuits are clocked at frequency **f**.
- **s** = average number of **transitions per clock cycle**. The clock has s = 2; other signals typically 0 < s < 1.
- Textbook: **α = s/2** = average number of rise-and-fall pairs per cycle.
```
P_switching = ½·s·C·Vdd²·f = α·C·Vdd²·f        ← dynamic switching power
```

## 3. Model 2: Glitches (not one gate anymore)
- Glitches due to unequal **arrival times**: `s = s_logic + s_glitch`.

![EE476_L09_glitch|800](Picture/EE476_L09_glitch.png)
```
P_dynamic = P_switching + P_glitch = ½(s_switching + s_glitch)·C·Vdd²·f
```

## 4. Model 3: Short-Circuit Current (no step inputs)
- Even if the first gate gets a step input, its output is not a step, so the following gates get non-step inputs (Vin = 0 → Vdd over time).
- There are short periods when **both the PUN and the PDN are on** → current flows straight Vdd → GND.
- a.k.a. **crossover current**, **crowbar current**.

![EE476_L09_short_circuit|800](Picture/EE476_L09_short_circuit.png)
```
P_dynamic = ½(s_switching + s_glitch)·C·Vdd²·f + P_short-circuit
```

## 5. Model 4: Static Power (with leakage)
- **Gate leakage**, **junction leakage**, **subthreshold leakage**.
- Used to be secondary in older processes, but **critical** in today's.
- `W ↑, Vdd ↑, or Vth ↓  ⇒  I_leak ↑`

## 6. Total Power
```
One gate:     P = P_switching + P_glitch + P_short-circuit + P_static
                = ½·s_logic·C·Vdd²·f + ½·s_glitch·C·Vdd²·f + P_short-circuit + P_static
Whole circuit: P = Σ_i P_i = ½·Vdd²·f·Σ_i (s_logic,i + s_glitch,i)·C_i + Σ_i P_short-circuit,i + Σ_i P_static,i
```
- First-order intuition: **P ∝ Vdd²·f**. Note f_max itself is set by gate delay, which depends on Vdd too.

## 7. Power vs. Energy
Different metrics. Both can be important — sometimes a trade-off.
| Metric | Matters in |
|---|---|
| **Energy** | Datacenter operational cost, sustainability; battery life |
| **Power** | Thermally constrained scenarios: bio-implants, personal devices (temperature matters!); cooling limits (air vs. liquid) |

## 8. Switching Probability & Activity Factor
- P = probability a signal is 1, P̄ = 1 − P.

| Gate | P_Y |
|---|---|
| AND2 | PA·PB |
| AND3 | PA·PB·PC |
| OR2 | 1 − P̄A·P̄B |
| NAND2 | 1 − PA·PB |
| NOR2 | P̄A·P̄B |
| XOR2 | PA·P̄B + P̄A·PB |

**Assumptions** (not very accurate, but OK for intuition): signal transitions are independent of each other, and independent cycle-to-cycle.
```
s = P(0→1) + P(1→0) = P̄P + PP̄ = 2PP̄
α = P·P̄
```
- Start with inputs at P = 0.5, compute P of each signal, then s or α of each gate.

**Exercise**

![EE476_L09_activity|850](Picture/EE476_L09_activity.png)

| (a) Signal | P | α | | (b) Signal | P | α |
|---|---|---|---|---|---|---|
| n1 = NAND(A,B) | 3/4 | 3/16 | | n3 = NAND(A,B) | 3/4 | 3/16 |
| n2 = NAND(C,D) | 3/4 | 3/16 | | n4 = INV(n3) | 1/4 | 3/16 |
| Y = NOR(n1,n2) | 1/16 | 15/256 | | n5 = NAND(n4,C) | 7/8 | 7/64 |
| | | | | n6 = INV(n5) | 1/8 | 7/64 |
| | | | | n7 = NAND(n6,D) | 15/16 | 15/256 |
| | | | | Z = INV(n7) | 1/16 | 15/256 |
- Combine with gate sizing and load capacitors: `P_switching = Vdd²·f·Σ_i α_i·C_i`.

## 9. Low-Power & Energy-Efficient Design
`P = ½s_logic·C·Vdd²·f + ½s_glitch·C·Vdd²·f + P_short-circuit + P_static`

| # | Reduce | How | Trade-off |
|---|---|---|---|
| 1 | **s_logic** | Logic optimization, e.g. `Y = MUX(S, A + B, A + B') ⇒ A + MUX(S, B, B')`; **clock gating** (stop clock switching in a sub clock network: clock buffers, flip-flops); higher level: pipelining, parallel processing, sleep/hibernation | Design effort |
| 2 | **s_glitch** | Logic optimization to reduce glitches | |
| 3 | **C** | Technology advances (Cox ↓, but β = μCox·W/L ↓ → weaker drive → slower); reduce parasitic & wiring cap; sizing W ↓ ⇒ C ↓ but drive strength ↓ | **Performance–power** |
| 4 | **Vdd** | Lower supply; **DVFS** (dynamic voltage-frequency scaling); approximate computing | τ ∝ Vdd/(Vdd − Vth)^α ↑ → slower |
| 5 | **f** | DVFS; **throttling** (forced to run slower when overheated) | Performance–power |
| 6 | **P_short-circuit** | Better gate & logic design; control **max transition** (reduce t_rise/t_fall) by proper sizing | Big gates = high C, more switching/glitch power; small gates = long t_rise/t_fall |
| 7 | **P_static** | Increase Vth (gates turn less "on" and are slower); **mixed high-Vt/low-Vt**: high-Vt gates on non-critical paths | Performance–power |

**Clock gating example**
```systemverilog
// Before: flop clocked every cycle, mux recirculates Q
always_ff @(posedge clk) Q <= en ? D : Q;

// After: no clock toggling when en = 0
assign gated_clk = en & clk;   // real designs use a latch-based ICG cell to avoid glitches
always_ff @(posedge gated_clk) Q <= D;
```

> 💡 Vdd is the strongest knob (quadratic). That's why DVFS is everywhere: drop Vdd **and** f together when full performance isn't needed.
