# Week 7 – Lab 06: Huffman Code Operation (HT_TOP + SORT_IP)

> **Context.** Synthesis lab (Lecture 06): you write your **own `syn.tcl`** and a **parameterized soft IP** with `generate`. The soft IP is a single-cycle sorter; the top design uses it to build a Huffman tree and output codes. TAs rate it ★, but the soft IP is tested at 6 widths with no 2nd demo.
> Sources: 2023 Fall Lab06 spec (the header says Spring 2023, same lab). Reference model below written and run for these notes.

---

## 1. The assignment

### 1.1 Grading
| Part | Weight |
|---|---|
| Top design function (RTL + gate) | 50 % |
| Top design performance: **Area × Total latency × Cycle time** | 30 % |
| Soft IP function (IP_WIDTH = 8 / 7 / 6 / 5 / 4 / 3) | 20 % (8 / 5 / 3 / 2 / 1 / 1), **no 2nd demo** |
- Latency = execution latency + 1 (out_valid right after in_valid falls = 1); total = sum over patterns.

### 1.2 Top design `HT_TOP`
| Signal | Width | Meaning |
|---|---|---|
| `in_valid` | 1 | 8 cycles |
| `in_weight` | 3 | Weights of A, B, C, E, I, L, O, V in that order |
| `out_mode` | 1 | 0: output code of "ILOVE", 1: "ICLAB" |
| `out_valid`, `out_code` | 1, 1 | Codes output **1 bit per cycle**, characters back-to-back |

| Constraint | Value |
|---|---|
| Clock | ≤ 20 ns, step 0.1 |
| Latency | ≤ 2000 cycles |
| Area | ≤ 2,000,000 µm² |
| Must | Use your own SORT_IP; **no lookup table**; **no DesignWare** |
| syn.tcl | Your own: **top** wire-load mode, `compile_ultra`, `analyze` + `elaborate`, IO delay 0.5 × CT (0 for clk, rst_n), load 0.05 |

### 1.3 Soft IP `SORT_IP #(IP_WIDTH)`
| Port | Width | Meaning |
|---|---|---|
| `IN_character` | IP_WIDTH × 4 | Character IDs (demo: `{N−1, …, 1, 0}`) |
| `IN_weight` | IP_WIDTH × 5 | Weights |
| `OUT_character` | IP_WIDTH × 4 | Characters sorted from largest to smallest |
- One cycle at 20 ns; must be built with **`generate`**; no lookup table.

## 2. Huffman rules (this lab's exact version)
1. Sort by weight, **descending**. Ties: `A > B > C > E > I > L > O > V > old subtree > new subtree`.
2. Merge the **two smallest**: the bigger one becomes the **left** child, the smaller the **right**.
3. The merged node is the **newest subtree** (lowest tie priority).
4. Repeat until one tree is left. Left edge = `0`, right edge = `1`.

**Worked example** (A3 B7 C6 E5 I3 L7 O1 V7), generated with the Python model below:

![NYCU_ICLAB_Lab06_huffman|850](../HW/Picture/NYCU_ICLAB_Lab06_huffman.png)

| Char | A | B | C | E | I | L | O | V |
|---|---|---|---|---|---|---|---|---|
| Code | 111 | 000 | 010 | 011 | 1100 | 001 | 1101 | 10 |
- mode 0 "ILOVE" → `1100 001 1101 10 011`; mode 1 "ICLAB" → `1100 010 001 111 000`.

```python
def huffman(w):                       # w: dict 'A'..'V' -> weight
    nodes = [dict(w=w[c], pri=i, sym=c, kids=None) for i, c in enumerate('ABCEILOV')]
    stamp = 100
    while len(nodes) > 1:
        nodes.sort(key=lambda n: (-n['w'], n['pri']))   # descending; lower pri = "bigger" on ties
        a, b = nodes[-2], nodes[-1]                      # a bigger (left), b smallest (right)
        stamp += 1                                       # newer subtree = smaller on ties
        nodes = nodes[:-2] + [dict(w=a['w'] + b['w'], pri=stamp, sym=None, kids=(a, b))]
    codes = {}
    def walk(n, p):
        if n['kids'] is None: codes[n['sym']] = p; return
        walk(n['kids'][0], p + '0'); walk(n['kids'][1], p + '1')
    walk(nodes[0], '')
    return codes
```

## 3. Design approach
**SORT_IP (single cycle, generate)**
- Rank-based sort: for each element `i`, count how many elements beat it (`w_j > w_i`, or equal weight and `j` has higher priority). That count is `i`'s output position. With `generate`, it's N² comparators + N popcounts + an output mux. Easy to parameterize.
- Or a generate-built bubble / odd-even network (N stages of compare-swap).
- Tie rule inside the IP: equal weights must follow a fixed character priority. Check the spec's demo vectors (`IN_character = {N−1, …, 0}`) to confirm the direction before coding.

**HT_TOP**
- Hardware Huffman = repeat 7 times: sort (SORT_IP) → merge the last two → record parent links.
- Track for each leaf its **code bits and length**: when two nodes merge, every leaf under the left node gets a `0` prepended, every leaf under the right node a `1`. Keep a membership mask (8 bits) per node, so a merge is a few masked shifts.
- Output: shift out the 5 characters' codes, MSB first, one bit per cycle.

## 4. Lab06 in other semesters
| Semester | Title |
|---|---|
| 2021 Spring | CheckSum |
| 2022 Spring | RSA |
| 2023 Spring | Elliptic Curve Group Operation |
| 2023 Fall / 2024 Spring | Huffman Code Operation |
| 2024 Fall | Matrix Determinant Calculator + Hamming-code soft IP |

**Soft-IP tips (past students):** first write the IP for one fixed width, then convert to `parameter` + `generate`. Compute required bit-widths first. Large shared operators save area, but a huge input mux can cost more than it saves. Always check with real synthesis.

## 5. Takeaways
- Writing `syn.tcl` yourself is the point: know what every constraint does (Week 7 notes).
- `generate` is for structure that scales with a parameter; test every width the grader uses.
- Huffman in hardware = sort + merge + bit bookkeeping; a membership mask avoids building an explicit tree.
