# Week 3 – Lab 02: Calculation on the Coordinates (CC)

> **Context.** First sequential exercise (Lecture 02: FSM, sequential coding). Inputs stream in over 4 cycles; you compute one of three geometry results and stream the answer out. Score = **Area × Execution cycles**, so you trade hardware for latency.
> Sources: 2023 Fall Lab02 exercise spec + TA Q&A summary; HsuChiChen's notes (rank 17/134, latency 1 cycle, area 105,220 µm²; best code area 71,051 µm²).

---

## 1. The assignment

### 1.1 Rules
| Item | Requirement |
|---|---|
| Top module / file | `CC` / `CC.v` |
| Reset | **Asynchronous active-low** `rst_n` |
| Clock | 12 ns (fixed) |
| Latency | ≤ 100 cycles, from `in_valid` ↓ to `out_valid` ↑ |
| Next pattern | 2–5 cycles after `out_valid` ↓ |
| Must hold | No latch; timing MET; no timing violation in gate-sim; `out_valid` never overlaps `in_valid` |
| Grading | Function 70 % + **Area × Execution cycle** 30 % |

### 1.2 I/O
| Signal | Dir | Width | Meaning |
|---|---|---|---|
| `mode` | in | 2 | 0 trapezoid · 1 circle/line · 2 area (valid on the 1st in_valid cycle) |
| `in_valid` | in | 1 | High for 4 cycles (4 points) |
| `xi, yi` | in | 8 + 8 | Coordinates, **2's complement** |
| `out_valid` | out | 1 | High while outputs are valid |
| `xo, yo` | out | 8 + 8 | Mode 0: coordinates · Mode 1: `{0, relation}` · Mode 2: `{area[15:8], area[7:0]}` |
- When `in_valid` is low, the pattern drives every other input to **X**, so never read inputs outside `in_valid`.

## 2. Mode 0: trapezoid rendering
Input order: `(xul, yu), (xur, yu), (xdl, yd), (xdr, yd)`. Top and bottom edges are always horizontal (no rotation).

![NYCU_ICLAB_Lab02_trapezoid|800](../HW/Picture/NYCU_ICLAB_Lab02_trapezoid.png)

**Which squares count (TA Q&A)**
- A square is represented by its **bottom-left** point.
- Output it if its bottom-left point is **on or inside** the trapezoid, **or** its bottom-right point is **strictly inside**.
- A point lying exactly on an edge does **not** make the bottom-right count.
- Order: left → right, then bottom → top; one coordinate per cycle.

**Equivalent row rule** (checked against all 13 rows of the spec example): for each row `y = yd … yu`, output `x = ⌊x_left(y)⌋ … ⌊x_right(y)⌋`, where x_left / x_right come from linear interpolation of the two slanted edges.

> ⚠️ Coordinates are signed. Use a real floor (round toward −∞), not Verilog's `/`, which truncates toward 0 for negative numbers.

## 3. Mode 1: circle and line
- Points A, B define an **infinite line** (not a segment). C = centre, D = a point on the circle.
- Inputs are limited to 6 bits here (to keep synthesis time short).

![NYCU_ICLAB_Lab02_modes12|800](../HW/Picture/NYCU_ICLAB_Lab02_modes12.png)

```
a = b2 − a2,  b = a1 − b1,  c = −(a·a1 + b·a2)          // line: a·x + b·y + c = 0
r² = (d1 − c1)² + (d2 − c2)²
L  = (a·c1 + b·c2 + c)²        R = r² · (a² + b²)
L > R → (00,00) none    L == R → (00,02) tangent    L < R → (00,01) intersect
```
- Squaring both sides removes the `sqrt` and the division from the distance formula.

## 4. Mode 2: quadrilateral area
- Shoelace formula over A → B → C → D: `Area = ⌊|Σ(xᵢ·yᵢ₊₁ − xᵢ₊₁·yᵢ)| / 2⌋`; output 16 bits as `{xo, yo}`.

## 5. Design approach
| Decision | Option A | Option B |
|---|---|---|
| Latency | Compute everything right after `in_valid` ↓ (1 cycle, big area) | Reuse 1–2 multipliers over several cycles (small area, more cycles) |
| Mode 0 output | Per point: interpolate with a divider (big) | Incremental stepping per row (adders only) |
| Mode 1 / 2 | Separate multipliers per mode | **Share** multipliers across modes (mux operands) |

- The FOM is `Area × cycles`. Mode 0 produces many output cycles anyway, so for modes 1 and 2 a short latency matters only if the area cost is small.
- HsuChiChen's version: 1-cycle latency. Steps that cut area: share dividers in mode 0 (4 → 2), share multipliers across modes (12 → 10).

## 6. Lab02 in other semesters
| Semester | Title |
|---|---|
| 2021 Spring | String Match Engine |
| 2022 Spring | Digit Matching Machine |
| 2023 Spring | 12-Queen (1de pass rate 73.6 %) |
| 2024 Spring | Enigma Machine |
| 2024 Fall | Three-Inning Baseball Game |
| 2025 Fall | ISP (streaming; small buffers, shift-and-add instead of multiply) |

## 7. Takeaways
- Read the spec's corner-case Q&A (boundary points, signed values, X inputs) before coding.
- Turn geometry into integer comparisons: square both sides, cross-multiply, never `sqrt` or divide if you can avoid it.
- Merge states and reuse arithmetic units across modes; keep the FSM small.
- Gate-sim must also pass: reset everything, and don't read inputs when `in_valid` is low.
