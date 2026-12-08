# Delay II: Vdd, Inverter Chains, Logical Effort & Gate Sizing

## 1. Delay vs. Vdd
```
Idsat ∝ (Vdd − Vth)²,  Ids,linear ∝ (Vdd − Vth)   ⇒  I_avg ∝ (Vdd − Vth)^α,  1 < α < 2
Charge C·Vdd = ∫ I_avg dt ∝ ∫ (Vdd − Vth)^α dt   ⇒   τ ∝ Vdd / (Vdd − Vth)^α
```
![EE476_L08_delay_vdd|650](Picture/EE476_L08_delay_vdd.png)
- Vdd ↑ ⇒ τ ↓, but **sub-linearly**: `τ(2Vdd) > ½τ(Vdd)`.

## 2. Gate Size (a.k.a. Drive Strength) k
- **k** = width multiplier applied to the whole **min-width inverter** — not to be confused with the width of each transistor.
- μn/μp = r. No "unit capacitor" definition here, but **C ∝ W** still holds:
```
R     = R0 / k
C_in  = k·Ci,   Ci = (1 + r)·Cg0      ← min-width inverter's input cap (Cg0 = gate cap of a min-width transistor)
C_out = k·Co,   Co = (1 + r)·Cj0      ← min-width inverter's self-load (Cj0 = junction cap of a min-width transistor)
```
- **Self-load delay** `t0 = R0·Co` is **independent of k** (R ↓ and C ↑ cancel).

## 3. Driving a Large Capacitive Load (Inverter Chain)
- High fan-out nets like **clk** or **rst**, long wires, … : one unit inverter gives `t_pd = R0(Co + C_load)`, huge when C_load ≫ Co.
- Add more inverters to break the load. Assumption: **bubbles can be absorbed downstream** (e.g. replace a downstream XOR with an XNOR), so inverted outputs don't matter.

![EE476_L08_inv_chain|850](Picture/EE476_L08_inv_chain.png)

**Two stages** (unit inverter → size-k inverter → load)
```
t_pd = t1 + t2
t1 = R0(Co + k·Ci)
t2 = (R0/k)(k·Co + C_load)
d t_pd / dk = R0·Ci − R0·C_load/k² = 0   ⇒   k = √(C_load / Ci)
t_pd = 2R0Co + 2R0√(Ci·C_load)
```
- Interesting fact: Ci (first stage's own input cap) is **not** charged/discharged in this timing analysis, but it is important for **sizing**!

**Normalized form**: `t0 = R0·Co` (self-load delay), `γ = Co/Ci` (effective self-load), `f = C_load/Ci` (effective load)
```
t1 = t0 + (k/γ)·t0,   t2 = t0 + (f/(kγ))·t0    ⇒   k_min = f^(1/2)
or:  k·Ci = √(Ci·C_load)  → geometric mean!
```
- Intuition: focus on **relative input capacitance**.

**n stages**
- Wisdom: `k_i = √(k_{i−1}·k_{i+1})` ⇒ `k_i = k^i`, with `k^n = C_load/Ci = f`.
```
Stage i:  t_i = (R0/k^i)(k^i·Co + k^(i+1)·Ci) = (1 + k/γ)·t0
t_pd = Σ_{i=0}^{n−1} t_i = n·(1 + f^(1/n)/γ)·t0
```
- Optimal n? **No closed-form solution** — solve numerically/iteratively.

## 4. Multi-Gate Path Delay
Path: inverter (size 10) → NOR2 (k2) → NAND2 (k3) → inverter (k4) → 20C.
- Final load defined as multiples of the **min-width inverter's gate capacitor ≡ C**; assume μn/μp = 2, so **C = 3Cg0**.
- First order: **self-load delay is independent of sizing** ⇒ ignore self-load when sizing.

![EE476_L08_path|850](Picture/EE476_L08_path.png)
```
t_pd = t_o,inv + (R0/10)·xC + t_o,nor2 + (R0/k2)·yC + t_o,nand2 + (R0/k3)·zC + t_o,inv + (R0/k4)·20C
     = t_self + (x/10 + y/k2 + z/k3 + 20/k4)·R0C
     = t_self + (g1·x/10 + g2·y/x + g3·z/y + g4·20/z)·τ
```
- `τ = R0·C`: **intrinsic delay** of the inverter — sizing-agnostic (not to be confused with self-load delay!).

## 5. Logical Effort g
- **g** = effective gate capacitance on an input compared to the **same-strength inverter** (same output current). First order: only determined by **topology**.
- **Asymmetric gates** have different logical effort on different inputs.

![EE476_L08_logical_effort|850](Picture/EE476_L08_logical_effort.png)

**Example: NOR2 sized k2**: PMOS 4k2 (series ×2, mobility ×2), NMOS k2
```
x·C = (4k2 + k2)·C/3 = (5/3)·k2·C    ⇒   g2 = 5/3,  drive strength k2 = x / g2,  x·C = k2·g2·C
```

| Gate type | 1 input | 2 | 3 | 4 | n |
|---|---|---|---|---|---|
| Inverter | 1 | | | | |
| NAND | | 4/3 | 5/3 | 6/3 | (n+2)/3 |
| NOR | | 5/3 | 7/3 | 9/3 | (2n+1)/3 |
| Tri-state, multiplexer | 2 | 2 | 2 | 2 | 2 |
| XOR, XNOR | | 4, 4 | 6, 12, 6 | 8, 16, 16, 8 | |

## 6. Drive Strength x
- **x**: the gate outputs **x times the current of a unit inverter** ⇔ all transistors upsized x× from the min-width logic gate ⇔ worst-case effective resistance = R0/x.
- Very common in standard-cell libraries: `inv_x1` (unit), stronger `inv_x2, inv_x4, …, inv_x20`; other gates too: `nd2_x1, nd2_x2, …, nd2_x8`.
- Input capacitance of a gate = **x·g·C**.

## 7. Efforts
| Symbol | Name | Meaning |
|---|---|---|
| g | **Logical effort** | Topology cost |
| `h = C_load / C_in` | **Electrical effort** | Fan-out ratio |
| `s = g·h` | **Stage effort** | Stage delay in units of τ |
```
Most general path delay:   t = Σ_i ( t_i,self-load + g_i·h_i·τ )
```

## 8. Gate Sizing: Equal Stage Effort
- Intuition from the inverter chain: **size for equal stage efforts** → solve `g1h1 = g2h2 = g3h3 = g4h4`.
- The product is fixed: `Π g_i h_i = G·H = (1·5/3·4/3·1) · (20/10) = 40/9` ⇒ `s = (40/9)^(1/4) ≈ 1.45`.
- Work backwards from the load:
```
z = 20·g4 / s ≈ 13.8      → k4 = z/g4 ≈ 13.8
y = z·g3 / s  ≈ 12.7      → k3 = y/g3 ≈ 9.5
x = y·g2 / s  ≈ 14.5      → k2 = x/g2 ≈ 8.7
check: h1 = x/10 ≈ 1.45 ✓
```
- ⚠️ The slide gives `k2 ≈ 10.4, k3 ≈ 13.4, k4 ≈ 23.2`. With a 20C load those don't equalize the stage efforts (the first three are ≈ 1.73, the last is 20/23.2 ≈ 0.86). They **are** consistent with a **40C** final load (40/23.2 ≈ 1.73). Worth confirming with the TA.
- In practice you don't have arbitrary-width gates → pick the closest library size and **refine iteratively**.

## 9. Branches
Goal: find drive strengths x2, x3, x4, x5 to minimize total delay.

![EE476_L08_branches|850](Picture/EE476_L08_branches.png)
- **Fan-out > 1** and **multiple input paths** → electrical efforts must account for the **additional loads**; for max (propagation) delay find the **slowest input path**.
1. Logical efforts: `g1 = 1, g2 = 4/3, g3 = 5/3, g4 = 7/3, g5 = 1`.
2. Electrical efforts: `h1 = (g2x2 + g3x3) / (g1x1)` for multiple fan-outs.
3. Arrival times:
```
tA = t_inv + g1h1·τ = t_inv + (g2·x2/x1 + g3·x3/x1)·τ
tB = tA + t_nd2 + g4·(x4/x2)·τ
tC = tA + t_nr2 + g4·(x4/x3)·τ
tD = 0
tE = max(tB, tC) + (g5·x5/x4 + 10/x4)·τ
tF = tE + (12/x5)·τ
```
- Goal: equalize **stage effort**; method: trial and iteration. Similar for minimum (contamination) delay.

## 10. Closing Notes on Delay
| Level | Key intuition |
|---|---|
| Transistor-level sizing | Worst-case path resistance = unit resistance. `R ∝ 1/W, C ∝ W ⇒ t_self-load = constant` |
| Fixed load | `t_load = R·C_load ∝ W⁻¹`, `t_load ∝ Vdd / (Vdd − Vth)^α`, 1 < α < 2 |
| Large load | Inverter chain |
| Gate-level sizing | **Equalize stage effort** |
| Max (propagation) delay | **Optimization goal** — the lower the merrier |
| Min (contamination) delay | **Hard constraint** — kills the chip if not meeting spec! |
- Everything here is **first-order estimation** — a good "starting point" for optimization.
- Real stuff uses EDA tools: parasitic extraction (**PEX**) + **SPICE** for hand-layout circuits; logic synthesis (**SYN**) + automatic place-and-route (**PAR**) + static timing analysis (**STA**) with **standard cell libraries** for larger designs (EE 477/526 & CSE 567).
