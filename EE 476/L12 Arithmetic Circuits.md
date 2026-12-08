# Arithmetic Circuits (MUX, Priority Encoder, Shifter, Adder, Counter)

## Big Picture
- Recurring lesson: **parallel prefix computation shortens the critical path** (priority encoder, carry look-ahead) at the cost of regularity/area.
- MUX circuit details: TG short-circuit current from S/S' skew; **charge sharing** in tri-state buffers.
- Shifters = build an extended word, then pick N bits (**funnel**: log mux tree or array).
- Adders: ripple carry is O(N); **generate/propagate** (g = ab, p = a + b) let carries be computed in groups → carry-skip, look-ahead, select.
- Subtraction is free: `u − v = u + ~v + 1`.

---

## 1. Multiplexers
| Type | Select | Equation |
|---|---|---|
| **Encoded** 4:1 | 2-bit S1S0 | `Z = S1'S0'D0 + S1'S0 D1 + S1S0' D2 + S1S0 D3` |
| **One-hot** | One select line per input | `Z = S0D0 + S1D1 + S2D2 + …` (TG per input) |

**Short-circuit current in transmission gates**
- Single gate (L09): PUN & PDN both on during a slow input edge.
- **New problem in TG MUXes**: delay between **S and S'** → both TGs partly on → current between the two data inputs.
- Fixes:
  - Strong select inverter → minimize S/S' skew.
  - **Delay matching**: `S = not(not(S_raw))` with two small inverters, `S' = not(S_raw)` with one big inverter.
  - Have upstream logic produce complementary S and S' directly.

**Charge sharing in tri-state buffers**
- Good design: the S-controlled transistors sit **next to the output**, so when S = 0 the output is isolated from internal parasitic caps.
- Inferior design (data transistors next to output): toggling D while disabled can connect an internal node's charge to the floating output → disturbs it (**charge sharing**).

## 2. Priority Encoder
- Find the **first 1** (lowest index has priority) → one-hot output. a.k.a. prefix detection. Uses: next-instruction logic, interrupt controllers.
```
a: 0 0 0 1 1 0 1 0
z: 0 0 0 1 0 0 0 0
z0 = a0,   z_i = a_i · Π_{k<i} a_k'
```
**Prefix form**
```
x_{i:i} = a_i'
x_{i:j} = Π_{k=i..j} a_k' = x_{i:m} · x_{m+1:j}     ← associative → build a tree
z_i = a_i · x_{0:i−1}
```
- Linear chain → O(N) delay; **tree of prefix ANDs → O(log N)**.

> 💡 Key lesson: parallel (prefix) computation shortens the critical path, but breaks the nice regular structure.

## 3. Shifter Operations
Example `8'b1010_1100`, shift by 3:
| Op | Result |
|---|---|
| SLL (shift left logical) | `0_1100_000` |
| SRL (shift right logical) | `000_1010_1` |
| SRA (shift right arithmetic) | `111_1010_1` (sign fill) |
| ROL (rotate left) | `0_1100_101` |
| ROR (rotate right) | `100_1010_1` |

## 4. Funnel Shifter
**Step 1** — build a (2N−1)-bit word Z, then always do a **right shift**:
| Operation | Z[2N−2:N] | Z[N−1] | Z[N−2:0] | Offset |
|---|---|---|---|---|
| Logical R | 0 | X[N−1] | X[N−2:0] | K |
| Arithmetic R | X[N−1] (sign) | X[N−1] | X[N−2:0] | K |
| Rotate R | X[N−2:0] | X[N−1] | X[N−2:0] | K |
| Logical L | X[N−1:1] | X[0] | 0 | ~K |
| Arithmetic L | X[N−1:1] | X[0] | 0 | ~K |
| Rotate L | X[N−1:1] | X[0] | X[N−1:1] | ~K |

**Step 2** — select N bits by shift amount:
| Structure | How | Note |
|---|---|---|
| **Logarithmic** | One mux level per shamt bit: shamt[1] = 1 → shift 2, shamt[0] = 1 → shift 1 | log₂N levels of 2:1 MUXes |
| **Array** | Decode shamt to one-hot → wide one-hot MUX per output bit | One level but N-input muxes, big wiring |

## 5. Barrel Shifter
- **Rotate + mask**.
- Left/right with one rotator: left by x = right by −x = right by `~x + 1` → **pre-shift by 1** and invert shamt (e.g. `k1 = MUX(left, ~shmt[1], shmt[1])` = `left XOR shmt[1]`).
- Which bits to mask? **Thermometer decoder** (reverse of a priority encoder).

## 6. 2's Complement & Subtraction
```
x = −2^(N−1)·b_{N−1} + Σ_{i=0}^{N−2} 2^i·b_i
```
- Roughly symmetric range, and the **same adder** works for signed & unsigned (e.g. `−3 + 2 = 101 + 010 = 111 = −1`).
- Negation: `−v = ~v + 1` ⇒ **`u − v = u + ~v + 1`** (Verilog `u + (~v) + 1`): invert B, set carry-in = 1.

## 7. Half & Full Adder
| A | B | S | Cout |
|---|---|---|---|
| 0 | 0 | 0 | 0 |
| 0 | 1 | 1 | 0 |
| 1 | 0 | 1 | 0 |
| 1 | 1 | 0 | 1 |
- Half adder: `S = A ⊕ B` (XOR, not XNOR!), `Co = AB`.
- Full adder: `S = A ⊕ B ⊕ Ci`, `Co = AB + ACi + BCi` (majority). Costly from plain NAND/NOR/INV.

**Mirror full adder** — exploit regularity:
```
Co = (A + B)·Ci + AB
S  = ABCi + Co'·(A + B + Ci)       ← reuses Co'
```
- PUN and PDN are identical ("mirror") structures → fewer transistors; produces inverted outputs.
- In a multi-bit adder, alternate **inverted/non-inverted** bit cells to **save inverters** on the carry chain.

## 8. Ripple-Carry Adder
- Chain of N full adders; carry ripples from bit 0 to bit N−1 → **critical path O(N)**: `c_i → c_{i+1}` dependency.
- Can we parallelize like the priority encoder? Not directly → rewrite the carry.

## 9. Generate & Propagate
```
c_{i+1} = (a_i + b_i)·c_i + a_i·b_i
g_i = a_i·b_i      generate:  if 1, carry out = 1 regardless of c_i
p_i = a_i + b_i    propagate: if 1, carry out = c_i   (classic def: a_i ⊕ b_i — both work for carries)
c_{i+1} = p_i·c_i + g_i
s_i = a_i ⊕ b_i ⊕ c_i
```
- p_i, g_i don't depend on the carry chain and are computed **in parallel** for all bits.

**Group P/G**
```
c4 = p3p2p1p0·c0 + (p3p2p1g0 + p3p2g1 + p3g2 + g3)
   = p_{3:0}·c0 + g_{3:0}

p_{i:j} = p_i p_{i−1} … p_j            = p_{i:k} · p_{k−1:j}
g_{i:j} = g_i + Σ p_{i:k} g_{k−1}       = g_{i:k} + p_{i:k} · g_{k−1:j}
c_{i+1} = p_{i:j}·c_j + g_{i:j}
```
- Associative combine `(g, p) ∘ (g', p') = (g + p·g', p·p')` → prefix trees, just like the priority encoder.
- Implement with **AO21** gates (`OR(AND2, 1)`) and bubble pushing (alternating AOI/OAI).

> ⚠️ Index convention changes on the carry-skip slides (textbook): bits numbered **16:1**, `c_in` is carry-in, **c_i = carry-OUT of bit i**. Earlier slides used 15:0 with c_i = carry-IN.

## 10. Carry-Skip Adder (16-bit, 4-bit groups)
- Per group compute `p_{i:j}`. If **p_{i:j} = 1**, carry-out = carry-in → **skip** the group via a MUX.
- If p_{i:j} = 0, c_j doesn't depend on c_{i−1} at all (group generates or kills).
```
Critical path: generate in group 1, propagate through groups 2–3 via skip, ripple in group 4
  g1 = 1, g2..g4 = 0, p_{4:1} = 0;   p_{8:5} = p_{12:9} = 1;   p13..p16 = 1
t_pd = t_pg + 3·t_AO21 + 3·t_mux + 3·t_AO21 + t_xor2
t_cd = 2·t_xor2        (s1 = a1 ⊕ b1 ⊕ c_in)
```
- Real numbers depend on gate implementation (e.g. AND5 for p4p3p2p1c_in, XOR3 for the sum).

## 11. Carry Look-Ahead Adder (CLA)
- Compute **group** p/g for each 4-bit block with a dedicated P/G network, then ripple only **between groups** (and inside the last).
```
t_pd = t_pg + t_pg(4) + 3·t_AO21 + 3·t_AO21 + t_xor2
g_{4:1} = p4p3p2g1 + p4p3g2 + p4g3 + g4      ← the t_pg(4) block
```

## 12. Carry-Select Adder
- For each upper group compute sums for **both** c_in = 0 and c_in = 1, then **MUX** when the real carry arrives → trades **area for speed**.
```
t_pd = t_pg + 4·t_AO21 + 2·t_AO21 + t_mux
```

## 13. Comparison
| Adder | t_pd | Distinguishing term |
|---|---|---|
| Carry-skip | t_pg + 3t_AO21 + 3t_mux + 3t_AO21 + t_xor2 | 3t_mux + t_xor2 |
| Look-ahead | t_pg + t_pg(4) + 3t_AO21 + 3t_AO21 + t_xor2 | t_pg(4) + t_xor2 |
| Select | t_pg + 4t_AO21 + 2t_AO21 + t_mux | t_mux |
- Skip and look-ahead are close; select is fastest but largest.

**Variable group size**: LSB carries are needed earlier on the critical path → use **smaller groups at the LSB end, larger at the MSB end**.

## 14. Counters
**RTL** (sync reset, no enable, free-running from 0)
```systemverilog
always_ff @(posedge clk) begin
  if (~rst_n) begin
    cnt  <= '0;
    done <= 1'b0;
  end else begin
    cnt  <= cnt + 1;
    done <= &cnt;          // terminal count: all ones
  end
end
```
| Type | Idea | Pros / cons |
|---|---|---|
| **Basic synchronous** | Toggle bit i when **all lower bits are 1** (AND chain); TC = terminal count / overflow | AND chain = long critical path for wide counters |
| **Fast counter** | Split into least- / most-significant segments (LSS-TC, MSS-TC); MSS may take > 1 cycle (skewed clocks, more segments, or intentional **multi-cycle paths**) | Breaks the long AND path |
| **Async (ripple)** | Each flop's output clocks the next | Very fast & simple, but hard to analyze (variation/setup/hold) → limited use |
| **Up/down** | `cnt + 1` or `cnt − 1 = cnt + 4'b1111` (adder with `up` selecting the addend) | |
| **Multi-function** | Up, down, **preload**, enable, reset (mux in front of D) | |

## 15. [Optional] Topics Listed
- Leading-zero detector, multiplier, floating-point arithmetic (not in these slides).
