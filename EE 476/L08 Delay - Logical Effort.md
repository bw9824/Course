# Delay II: Vdd, Inverter Chains, Logical Effort & Gate Sizing

## Big Picture
- Higher Vdd → faster, but **sub-linearly**: `τ ∝ Vdd / (Vdd − Vth)^α`, 1 < α < 2.
- Big load? Insert an **inverter chain** with **geometrically growing** sizes (each stage = geometric mean of neighbors).
- Gate-level delay model: `t = Σ (t_self + g·h·τ)` — **logical effort g**, **electrical effort h**, **stage effort s = gh**.
- Optimal sizing: **make every stage effort equal**.
- Max delay (t_pd) = optimization goal; min delay (t_cd) = **hard constraint** (hold).

---

## 1. Delay vs. Vdd
```
Idsat ∝ (Vdd − Vth)²,  Ids,lin ∝ (Vdd − Vth)   ⇒  I_avg ∝ (Vdd − Vth)^α,  1 < α < 2
C·Vdd = ∫ I_avg dt   ⇒   τ ∝ Vdd / (Vdd − Vth)^α
```
- Vdd ↑ ⇒ τ ↓ but sub-linearly: `τ(2Vdd) > ½ τ(Vdd)`.

## 2. Gate Size (Drive Strength) k
- **k** = width multiplier applied to the whole **min-width inverter** (not one transistor's width). μn/μp = r.
```
R    = R0 / k
C_in = k·Ci,   Ci = (1 + r)·Cg0     ← input cap of unit inverter
C_out= k·Co,   Co = (1 + r)·Cj0     ← self-load of unit inverter
```
- **Self-load delay** `t0 = R0·Co` is **independent of k** (R ↓ and C ↑ cancel).

## 3. Driving a Large Capacitive Load (Inverter Chain)
Unit inverter alone: `t_pd = R0(Co + C_load)`, huge when C_load ≫ Co (clk, reset, long wires).

**Two stages** (unit inv → size-k inv → load); bubbles absorbed downstream (e.g. XOR → XNOR):
```
t1 = R0(Co + kCi)
t2 = (R0/k)(kCo + C_load)
d t_pd / dk = R0Ci − R0C_load/k² = 0   ⇒   k = √(C_load / Ci)
t_pd = 2R0Co + 2R0√(Ci·C_load)
```
- Note: Ci (first stage's own input cap) isn't charged in this delay, but it matters for **sizing**.
- In normalized form: `γ = Co/Ci` (effective self-load), `f = C_load/Ci` (effective load):
  `t1 = t0 + (k/γ)t0`, `t2 = t0 + (f/(kγ))t0` ⇒ `k = f^(1/2)` → **kCi = √(Ci·C_load)** = geometric mean.

**n stages**
- Wisdom: `k_i = √(k_{i−1}·k_{i+1})` ⇒ `k_i = k^i`, with `k^n = f`.
```
t_i  = (R0/k^i)(k^i Co + k^(i+1) Ci) = (1 + k/γ) t0
t_pd = n (1 + f^(1/n) / γ) t0
```
- Optimal n: no closed form → solve numerically. (Textbook rule of thumb: stage effort ≈ 4.)

> 💡 Intuition: what matters is **relative input capacitance** — each stage should drive a load a fixed ratio larger than itself.

## 4. Logical Effort g
Measure loads in units of **C = input cap of the unit inverter** (μn/μp = 2 → C = 3Cg0).
- **g** = input cap of a gate ÷ input cap of an inverter with the **same drive strength** (same output current).
- First-order: depends only on **topology**. Asymmetric gates have different g per input.

**Example: NOR2 sized k**: PMOS 4k (series, ×2 mobility), NMOS k
```
C_in per input = (4k + k)·C/3 = (5/3)k·C   ⇒   g_NOR2 = 5/3
```
| Gate | g (per input) |
|---|---|
| Inverter | 1 |
| NAND2 | 4/3 |
| NAND3 | 5/3 |
| NOR2 | 5/3 |
| NOR3 | 7/3 |
- General: NAND-n = (n+2)/3, NOR-n = (2n+1)/3.

## 5. Drive Strength x
- **x**: gate outputs x × the current of a unit inverter ⇔ all transistors upsized x× from the min-sized gate ⇔ worst-case R = R0/x.
- Standard-cell naming: `inv_x1, inv_x2 … inv_x20`, `nd2_x1 … nd2_x8`.
- Input cap of a gate = **x·g·C**.

## 6. Multi-Gate Path Delay
Path: INV (size 10) → NOR2 → NAND2 → INV → 20C. Input caps xC, yC, zC.
```
           g1 = 1     g2 = 5/3    g3 = 4/3    g4 = 1
           h1 = x/10  h2 = y/x    h3 = z/y    h4 = 20/z
t_pd = t_self + ( x/10 + y/k2 + z/k3 + 20/k4 ) τ
     = t_self + ( g1·x/10 + g2·y/x + g3·z/y + g4·20/z ) τ
```
- **τ = R0·C**: intrinsic delay of the inverter, sizing-agnostic (≠ self-load delay).
- First order: self-load delay is independent of sizing → **ignore** it when sizing.

**Definitions**
| Symbol | Name | Meaning |
|---|---|---|
| g | Logical effort | Topology cost |
| **h = C_load / C_in** | Electrical effort | Fan-out ratio |
| **s = g·h** | Stage effort | Delay of the stage (in τ) |
```
t = Σ_i ( t_i,self-load + g_i·h_i·τ )
```

## 7. Gate Sizing: Equal Stage Effort
- From the inverter chain: **size for g1h1 = g2h2 = g3h3 = g4h4**.
- Product is fixed: `Π(g_i h_i) = G·H = (1·5/3·4/3·1)·(20/10) = 40/9`
- `s = (40/9)^(1/4) ≈ 1.45` → work backwards from the load:
```
z = 20·g4 / s ≈ 13.8      (k4 = z/g4 ≈ 13.8)
y = z·g3 / s  ≈ 12.7      (k3 = y/g3 ≈ 9.5)
x = y·g2 / s  ≈ 14.5      (k2 = x/g2 ≈ 8.7)
check: x/10 ≈ 1.45 ✓
```
- ⚠️ The slide lists `k2 ≈ 10.4, k3 ≈ 13.4, k4 ≈ 23.2`, but those don't give equal stage efforts (e.g. g4·20/z = 20/23.2 ≈ 0.86 vs. x/10 ≈ 1.73). Worth asking the TA.
- No arbitrary widths in a cell library → pick the closest size and **refine iteratively**.

## 8. Branches (Fan-Out > 1, Multiple Paths)
```
INV(1) ─A─┬─ NAND2(x2) ─B─┐
          └─ NOR2 (x3) ─C─┼─ NOR3(x4) ─E─┬─ INV(x5) ─F─ C5 = 12
                     D ───┘              └─ C4 = 10
```
1. Logical efforts: g1 = 1, g2 = 4/3, g3 = 5/3, g4 = 7/3, g5 = 1.
2. Electrical effort must include **all** loads on a branching node: `h1 = (g2x2 + g3x3) / (g1x1)`.
3. Arrival times (max for propagation delay):
```
tA = t_inv + (g2·x2/x1 + g3·x3/x1) τ
tB = tA + t_nd2 + g4·x4/x2 · τ
tC = tA + t_nr2 + g4·x4/x3 · τ
tD = 0
tE = max(tB, tC) + (g5·x5/x4 + 10/x4) τ
tF = tE + 12/x5 · τ
```
- Goal: equalize stage efforts along the **slowest** path; method = trial & iteration. Same idea with **min** for contamination delay.

## 9. Closing Notes on Delay
| Level | Rule |
|---|---|
| Transistor | Worst-case path R = unit R. `R ∝ 1/W, C ∝ W` ⇒ t_self-load = const |
| Fixed load | `t_load = R·C_load ∝ 1/W`, and `∝ Vdd/(Vdd − Vth)^α` |
| Large load | Inverter chain, geometric sizing |
| Gate-level | **Equalize stage effort** |
| Max delay | Optimization goal — the lower the better |
| Min delay | **Hard constraint** — kills the chip if violated |
- All of this is **first-order** estimation — a starting point. Real work: parasitic extraction (PEX) + SPICE for custom layout; synthesis + P&R + **static timing analysis (STA)** with standard cells (EE 477/526, CSE 567).
