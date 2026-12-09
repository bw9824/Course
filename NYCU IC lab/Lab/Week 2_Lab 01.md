# Week 2 – Lab 01: Supper MOSFET Calculator (SMC)

> **Context.** First exercise after Lecture 01 (cell-based flow, combinational Verilog). The whole design is **one combinational block**: no clock, no registers. Score = **area** only, so the lab is about **sharing hardware** and **avoiding dividers/multipliers**.
> Sources: 2023 Fall Lab01 exercise spec; HsuChiChen's 2023 Fall notes (rank 39/149, area 39,467 µm², best code 30,496 µm²).

---

## 1. The assignment

### 1.1 Rules
| Item | Requirement |
|---|---|
| Top module / file | `SMC` / `SMC.v` |
| Circuit type | Pure combinational |
| Synthesis | Area is valid only if `SMC.timing` slack is **MET**; **no latch** (search "Latch" in `02_SYN/syn.log`) |
| Forbidden names | Any name containing `error`, `Congratulations`, `latch`, `FAIL` |
| Grading | Function 70 % + area rank 30 %; 2nd demo × 0.7 |
| Commands | `01_RTL: ./01_run_vcs_rtl` · `02_SYN: ./01_run_dc_shell` · `03_GATE: ./01_run_vcs_gate` · `09_SUBMIT: ./00_tar ./01_submit ./02_check` |

### 1.2 I/O
| Signal | Width | Meaning |
|---|---|---|
| `W_n, V_GS_n, V_DS_n` (n = 0…5) | 3 each | Unsigned 1–7 |
| `mode` | 2 | `mode[0]`: 1 = current I_D, 0 = transconductance g_m · `mode[1]`: 1 = larger, 0 = smaller |
| `out_n` | 8 | Result |

## 2. The math

**MOS model** (NMOS, `Kn = 1/3`, `Vth = 1`, no body effect / channel-length modulation; every division rounds **down**):

| Region | Condition | I_D | g_m |
|---|---|---|---|
| Triode | `VGS − 1 > VDS` | `⌊W·[2(VGS−1)·VDS − VDS²] / 3⌋` | `⌊2·W·VDS / 3⌋` |
| Saturation | `VGS − 1 ≤ VDS` | `⌊W·(VGS−1)² / 3⌋` | `⌊2·W·(VGS−1) / 3⌋` |
- Cut-off and deep triode never happen (VGS, VDS are 1–7).

**Then:** sort the 6 values descending into `n0 ≥ … ≥ n5`, and

| mode | Output |
|---|---|
| `11` larger current | `⌊(3·n0 + 4·n1 + 5·n2) / 12⌋` |
| `01` smaller current | `⌊(3·n3 + 4·n4 + 5·n5) / 12⌋` |
| `10` larger g_m | `⌊(n0 + n1 + n2) / 3⌋` |
| `00` smaller g_m | `⌊(n3 + n4 + n5) / 3⌋` |

**Worked examples**
- W = 7, VGS = 3, VDS = 1 → triode (2 > 1): I_D = ⌊7·(4−1)/3⌋ = **7**, g_m = ⌊14/3⌋ = **4**.
- W = 7, VGS = 3, VDS = 5 → saturation: I_D = ⌊28/3⌋ = **9**, g_m = ⌊28/3⌋ = **9**.
- mode 11, n = {33, 27, 25, 6, 5, 0} → (99 + 108 + 125) / 12 = 27.67 → **27**.
- mode 00, n = {27, 11, 10, 5, 3, 1} → (5 + 3 + 1) / 3 = **3**.

## 3. Architecture

![NYCU_ICLAB_Lab01_arch|800](../HW/Picture/NYCU_ICLAB_Lab01_arch.png)

**Step 1: rewrite the four formulas so they share one multiplier.** With `Vov = VGS − 1`:

| | operand1 | operand2 | x (= 3 × result) |
|---|---|---|---|
| Triode I_D | VDS | 2·Vov − VDS | W · op1 · op2 |
| Sat I_D | Vov | Vov | W · op1 · op2 |
| Triode g_m | VDS | — | W · 2 · op1 |
| Sat g_m | Vov | — | W · 2 · op1 |

```verilog
assign Vov = V_GS - 3'd1;
always @(*) begin
  if (Vov > V_DS) begin op1 = V_DS; op2 = 2*Vov - V_DS; end   // triode
  else            begin op1 = Vov;  op2 = Vov;          end   // saturation
end
assign prod = mode[0] ? op1 * op2 : 2 * op1;   // one multiplier, shared by both regions
assign x    = W * prod;                        // W moved to the end
```

**Step 2: sort 6 values** with a sorting network (12 compare-and-swap units, depth 5; verified with the 0-1 principle).

![NYCU_ICLAB_Lab01_sortnet|650](../HW/Picture/NYCU_ICLAB_Lab01_sortnet.png)

**Step 3: select, divide, average.** Pick `n0..n2` or `n3..n5` with a mux, divide **only those three** by 3, then do the weighted / plain average.

> ⚠️ **Rounding trap.** `⌊x/3⌋` is monotonic, so sorting the raw `x` and dividing the 3 chosen values afterwards is **exact** (3 dividers instead of 6). But merging that ÷3 into the final ÷12 (one ÷36) is **not** exact: a brute-force check over all reachable values found 16,512 of 79,079 current cases and 457 of 2,925 g_m cases that round differently. Always check an "algebraic" optimization against a golden model.

## 4. Optimization log (HsuChiChen, 2023 Fall)
| Version | Change | Effect |
|---|---|---|
| v1 | Straightforward | Correct, area ≈ 70,000 µm² |
| v2 | Plain constant division (`/3`, `/12`) | DC optimizes constants itself; hand shifts not needed |
| v6–v7 | Move `× W` to the end; merge the multiplications | Fewer multipliers |
| v8 | Move ÷3 after sorting (on the 3 chosen values) | 6 → 3 dividers |
| v9–v10 | Lookup tables for small mult / div | Final 39,467 µm². Swapping in the best code's LUT-based calculator later gave 32,841 µm² |

**Lessons**
- Area cost: **divider ≫ multiplier ≫ adder**. Remove or share them first.
- Read `02_SYN/syn.log` to confirm DC built what you meant (e.g. one multiplier, not two).
- Keep the RTL simple so DC can optimize; tiny reorderings can shift area by ~1–2k µm², but that's noise, not insight.
- Don't over-invest in Lab01: almost everyone lands at 30k–40k µm². Save energy for Lab04 and Lab05.

## 5. Golden model (Python)
```python
def smc(mode, sets):                       # sets = [(W, VGS, VDS)] * 6
    vals = []
    for W, vgs, vds in sets:
        ov = vgs - 1
        if mode & 1:   x = W*vds*(2*ov - vds) if ov > vds else W*ov*ov    # 3·I_D
        else:          x = 2*W*vds            if ov > vds else 2*W*ov     # 3·g_m
        vals.append(x // 3)
    n = sorted(vals, reverse=True)
    a, b, c = (n[0:3] if mode & 2 else n[3:6])
    return (3*a + 4*b + 5*c) // 12 if mode & 1 else (a + b + c) // 3
```
- Input file format the PATTERN reads: `PATTERN_NUM`, then per pattern `mode` and six lines `W VGS VDS`; output file: one `out_n` per pattern.

## 6. Lab01 in other semesters
| Semester | Title | Core skill |
|---|---|---|
| 2021 Spring / 2023 Fall | Supper MOSFET Calculator | Shared multipliers, sorting network |
| 2022 Spring / 2024 Spring | Code Calculator | LUTs for `mod 10`, constant tricks |
| 2023 Spring | Chinese Course | Combinational decision logic |
| 2024 Fall | Snack Shopping Calculator | Small sort (enumerate comparisons), `parallel_case` |
| 2025 Fall | DRC-check accelerator | Grid conversion, popcount tree in one cycle |

## 7. Takeaways
- Single-cycle combinational → score = area → **share operators** (mux the operands, not the results).
- Move common factors (`× W`, `÷ 3`) to the point where the fewest copies exist.
- Use sorting networks for small fixed-size sorts.
- Prove every arithmetic rewrite with a golden model before trusting it.
