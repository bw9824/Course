# Midterm Practice — Fall 2025 EEP 535 Midterm (done as the Week 7 ICTE)

> Context: the Thursday ICTE before the midterm was last year's exam. It covers the whole first half: Boolean algebra (Weeks 1–3), standard blocks (Week 6), FSM / ASM / ASMD (Weeks 4, 7) and flip-flop timing (Week 5). Exam rules: 100 pts, in class, open book/notes, **no electronics (no calculator)**, show your work.

## Problem 1 — Boolean simplification
**Q:** Simplify `F = (A' + B)(B + A' + C')(A + B' + C)(B' + A)` using (a) Boolean laws and (b) truth table + K-map.

**Ans (a) laws:**
```
F = [(A'+B)(A'+B+C')] · [(A+B')(A+B'+C)]      regroup (commutative)
  = (A'+B)(A+B')                               absorption X(X+Y) = X, twice
  = A'A + A'B' + AB + BB'                      distribute
  = A'B' + AB                                  XX' = 0
```
→ **F = A'B' + AB = (A ⊕ B)'** (XNOR, C does not matter)

**Ans (b) truth table + K-map:**

| A B C | F |
|---|---|
| 0 0 0 | 1 |
| 0 0 1 | 1 |
| 0 1 0 | 0 |
| 0 1 1 | 0 |
| 1 0 0 | 0 |
| 1 0 1 | 0 |
| 1 1 0 | 1 |
| 1 1 1 | 1 |

| A \ BC | 00 | 01 | 11 | 10 |
|---|---|---|---|---|
| 0 | **1** | **1** | 0 | 0 |
| 1 | 0 | 0 | **1** | **1** |
- Group 1 (A = 0, B = 0) → `A'B'`; group 2 (A = 1, B = 1) → `AB` → same answer.

## Problem 2 — Code converter with mux / decoder / encoder only
**Q:** 2-bit input → 3-bit output: 00 → 001, 01 → 011, 10 → 110, 11 → 101. Only muxes, decoders and encoders (enable provided).

**Ans:** Output equations (X1 X0 = input, Y2 Y1 Y0 = output): `Y2 = X1`, `Y1 = X1 ⊕ X0`, `Y0 = X1' + X0`.
- Answer sheet naming: the **first** input digit is called X0 and the first output digit Y0 → `Y0 = X0` (plain wire), `Y1 = X0'X1 + X0X1'`, `Y2 = (X0X1')' = X0' + X1`; Y1 and Y2 each use one 4:1 mux (select = X0 X1, EN = 1). Same circuit, only the bit names differ.
- **Solution 1 (decoder + encoder):** a 2:4 decoder makes one line per input code; wire each line to the 8:3 encoder input whose number is the wanted output: D0 → E1, D1 → E3, D2 → E6, D3 → E5; unused encoder inputs = 0.
- **Solution 2 (muxes):** one 4:1 mux per output bit, select = X1 X0, data = that output column: Y2 = 0,0,1,1 · Y1 = 0,1,1,0 · Y0 = 1,1,0,1 (Y2 can also be a plain wire from X1).

![EEP535_Midterm25_p2|700](Picture/EEP535_Midterm25_p2.png)

## Problem 3 — 8:1 mux from enabled 4:1 muxes
**Q:** Build an 8-to-1 mux from **enabled** 4-to-1 muxes (EN = 0 → output 0) and basic gates.

**Ans:** MUX A gets I0–I3 with **EN = S2'**, MUX B gets I4–I7 with **EN = S2**; both use S1 S0 as select; **Y = A OR B**. The disabled mux outputs 0 and `0 + x = x`, so the OR passes the enabled one. Parts: 2 enabled 4:1 muxes, 1 NOT, 1 OR.

![EEP535_Midterm25_p3|700](Picture/EEP535_Midterm25_p3.png)

## Problem 4 — State diagram → ASM chart
**Q:** Inputs x, y (in that order), output z; `*` = don't care. Draw the equivalent ASM chart.

![EEP535_Midterm25_p4_q|380](Picture/EEP535_Midterm25_p4_q.png)

**Ans:** This is a **Mealy** machine (z is on the arrows), so z must go in **conditional (oval) boxes**, not in state boxes.
- S0: decision x → 0: S0, 1: S1.
- S1: decision on x then y (equivalent to `x ⊕ y`): x ≠ y → oval **z = 1** → S2; x = y → S1.
- S2: decision y → 0: S0, 1: S3 (z = 0 on both).
- S3: decision `x·y` → 1: oval **z = 1** → S3; else → S1.
- ⚠️ Common mistake: putting `z` inside the S2/S3 rectangles makes it a Moore output — S2 would output 1 on every exit, but its arrows all have `/0`.
- The answer sheet (blue) wrote `z` in the S2 and S3 boxes. That is the Moore-style version: z = 1 shows up one clock **later** (while sitting in S2) instead of on the S1 → S2 arrow. For an exactly equivalent chart, keep z in ovals as above.

![EEP535_Midterm25_p4|650](Picture/EEP535_Midterm25_p4.png)

## ASMD Chart — Sum of squares
**Q:** Complete the ASMD chart (states S_idle, S_square, S_sum, S_done only) for a circuit computing `1² + 2² + … + N²`. Inputs reset, start, num (changing num during the computation must not matter); outputs ready (idle), done (1 cycle), sum. Datapath: registers, single-cycle multiplier, comparator, up/down counter.

**Ans:**
- Registers: **N** (num latched at start), **i** (counter), **sq** (i × i), **sum**.
- S_idle: `ready = 1`; decision start → oval: `N ← num, i ← 1, sum ← 0` → S_square.
- S_square: `sq ← i × i`.
- S_sum: `sum ← sum + sq`, `i ← i + 1`; decision `i == N` → 1: S_done, 0: S_square. (The decision sees the **old** i — RTL updates on the exit edge — so N = 3 gives 1 + 4 + 9 = 14.)
- S_done: `done = 1` → S_idle.
- Control signals: `ld_N`, `init` (S_idle·start), `ld_sq` (S_square), `add`, `inc_i` (S_sum); status `eq = (i == N)`.
- Alternative: count down (`i ← num`, `i ← i − 1`, stop at `i == 1`) — no N register needed.

![EEP535_Midterm25_asmd|650](Picture/EEP535_Midterm25_asmd.png)

## Problem 5 — Combination lock 1-0-1-1
**Q:** Buttons bR (reset), b0, b1; outputs L (1 = locked) and G (green LED, high one cycle on the correct code). Wrong input → DEAD state, only reset escapes. Draw a Moore or Mealy state diagram (bR arrows not needed, `*` = always).

**Ans (Moore, labels = b1 b0):**
- LOCKED → (10) GOT_1 → (01) GOT_10 → (10) GOT_101 → (10) **OPEN** (L = 0, G = 1) → (*) **UNLOCKED** (L = 0, G = 0).
- `00` (no press) → stay; any wrong press or `11` → **DEAD** (L = 1), DEAD → DEAD on `*`.
- OPEN exists only so G is high for exactly one cycle. Assume the buttons are edge-detected (one press = one-cycle pulse).
- Mealy alternative: put `G = 1` on the GOT_101 → UNLOCKED arrow and drop OPEN.

![EEP535_Midterm25_p5|700](Picture/EEP535_Midterm25_p5.png)

## Problem 6 — Timing
**Q:** All gates 1.0 ns, Tsetup = 0.5 ns, Clk→Q = 0.25 ns, Thold = 0.75 ns. (a) Smallest legal clock period? (b) Largest legal Thold?

![EEP535_Midterm25_p6_q|650](Picture/EEP535_Midterm25_p6_q.png)

**Ans:** List every FF → FF path and count gates.
- (a) Longest path: left FF → OR → AND → OR → AND → OR → right FF = **5 gates**.
  `Tclk ≥ Tclk→Q + Tlogic,max + Tsetup = 0.25 + 5(1.0) + 0.5 =` **5.75 ns**
- (b) Shortest path: top FF Q → AND → back to its own D = **1 gate**.
  `Thold ≤ Tclk→Q + Tlogic,min = 0.25 + 1.0 =` **1.25 ns** (the given 0.75 ns is fine). Hold does not depend on the clock period.
