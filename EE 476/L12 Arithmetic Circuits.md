# Arithmetic Circuits (MUX, Priority Encoder, Shifter, Adder, Counter)

## 1. Multiplexers
| Type | Select | Equation (CMOS versions are inverting) |
|---|---|---|
| **Encoded** 4:1 | 2-bit S1S0 | `Z = S1'S0'·D0' + S1'S0·D1' + S1S0'·D2' + S1S0·D3'` |
| **One-hot** | One select line per input | `Z = S0·D0' + S1·D1' + S2·D2' + …` (one TG per input) |

## 2. Short-Circuit Current Revisited
- Previously (L09): PUN/PDN both on due to a non-ideal input transition — affects a single CMOS gate.
- **New problem in TG MUXes**: delay between the complementary inputs **S and S'** → for a moment both TGs are partly on, so the driver of A (PDN on) and the driver of B (PUN on) are shorted together.

![EE476_L12_tg_short|850](Picture/EE476_L12_tg_short.png)

**Solutions**
- Increase the select inverter's drive strength to minimize the delay between S and S'.
- **Delay matching**: run S_raw through two small inverters `S = not(not(S_raw))` and one big inverter `S' = not(S_raw)`.
- Have upstream gates generate complementary outputs for S and S'.

## 3. Charge Sharing in Tri-State Buffers
- Two tri-state designs: S-controlled transistors **next to the output** (left, ✔) vs. data transistors next to the output (right).
- The left design is better: when **S = 0**, the output is **disconnected from the parasitic capacitors** inside the stack.
- In the inferior design, even when S = 0, **toggling D** may connect one of the two internal parasitic capacitors to the output. Charge accumulated on them may affect the output — "**charge sharing**".

## 4. Priority Encoder
- Detect the **first 1** based on priority (index 0 first). a.k.a. "**prefix detection**" (how many "prefix-0"s are there?).
- Use cases: next-instruction logic, interrupt controllers.
```
a: 0 0 0 1 1 0 1 0   (a0 … a7)
z: 0 0 0 1 0 0 0 0
z0 = a0,   z_{i+1} = a_{i+1} · Π_{k=0}^{i} a_k'
```
**Intermediate values** (recursive!)
```
x_{i:i} = a_i'
x_{i:j} = Π_{k=i}^{j} a_k' = x_{i:m} · x_{m+1:j}
z_i     = a_i · x_{0:i−1}
```
![EE476_L12_priority|850](Picture/EE476_L12_priority.png)
- Implementations: (a) ripple, (b) look-ahead, (c) increment, (d) **Sklansky** tree.

> 💡 Key lesson: **parallel computing shortens the critical path**, but sometimes complicates circuit design (**breaks regularity**).

## 5. Shifter Operations
Example `8'b1010_1100`, shift by 3:
| Op | Result |
|---|---|
| SLL (shift left logical) | `8'b0_1100_000` |
| SRL (shift right logical) | `8'b000_1010_1` |
| SRA (shift right arithmetic) | `8'b111_1010_1` (sign fill) |
| ROL (rotate left) | `8'b0_1100_101` |
| ROR (rotate right) | `8'b100_1010_1` |

## 6. Funnel Shifter
**Step 1** — construct a (2N−1)-bit extended input `Z[2N−2:0]`, then always shift **right** by the offset:
| Operation | Z[2N−2:N] | Z[N−1] | Z[N−2:0] | Offset |
|---|---|---|---|---|
| Logical R | 0 | X[N−1] | X[N−2:0] | K |
| Arithmetic R | X[N−1] (sign) | X[N−1] | X[N−2:0] | K |
| Rotate R | X[N−2:0] | X[N−1] | X[N−2:0] | K |
| Logical L | X[N−1:1] | X[0] | 0 | ~K |
| Arithmetic L | X[N−1:1] | X[0] | 0 | ~K |
| Rotate L | X[N−1:1] | X[0] | X[N−1:1] | ~K |

**Step 2** — select N bits based on the shift amount (shmt):

![EE476_L12_funnel|850](Picture/EE476_L12_funnel.png)

| Structure | How | Key difference |
|---|---|---|
| **Logarithmic** | One 2:1 mux level per shmt bit: shmt[1] = 1 → shift by 2, else forward; shmt[0] = 1 → shift by 1, else forward | **MUX tree** |
| **Array** | Decode shmt → one-hot; a MUX array | **Wide one-hot MUX** |

## 7. Barrel Shifter
- **Rotate + masking**.
- Supporting left/right (and negative shmt): **left by x = right by −x = right by ~x + 1** → **pre-shift by 1**, then `k1 = MUX(left, ~shmt[1], shmt[1]) = XOR(left, shmt[1])`.
- **Masking**: which bits to mask? A **thermometer decoder** — a "reverse priority encoder".

## 8. Revisiting 2's Complement
- N bits encode 2^N discrete numbers. Unsigned: encoding = binary value (5 = 3'b101).
- Signed: want a roughly equal positive/negative range, simple circuits. Note −1 = 3'b111 (since −1 + 1 = 0), and −3 + 2 = 3'b101 + 3'b010 = 3'b111 → **the same adder works for positive and negative numbers**.
```
x = −2^(N−1)·b_{N−1} + Σ_{i=0}^{N−2} 2^i·b_i
```
![EE476_L12_twos_wheel|550](Picture/EE476_L12_twos_wheel.png)
- Subtraction: `u − v = u + (−v)`; derive `−v = 2^(N−1)v_{N−1} − Σ 2^i v_i = … = 1 + v̄` (bit-wise inverse).
- Therefore **`u − v = u + v̄ + 1`** (Verilog `u + (~v) + 1`) — works on unsigned inputs or 2's-complement signed inputs.

## 9. Half & Full Adder
| A | B | S | Cout |
|---|---|---|---|
| 0 | 0 | 0 | 0 |
| 0 | 1 | 1 | 0 |
| 1 | 0 | 1 | 0 |
| 1 | 1 | 0 | 1 |
- **Half adder**: `s = a ⊕ b` (XOR gate — **not XNOR!!!**), `co = ab` (1 + 1 = 2'b10 → carry out).
- **Full adder** (three inputs): `s = abci + a'b'ci + a'bci' + ab'ci'` (odd parity), `co = ab + aci + bci` (majority). Costly when built with standard gates (NAND/NOR/INV).

**Mirror full adder** — leverage logic regularity:
```
co = (a + b)·ci + ab
s  = abci + co'·(a + b + ci)        ← reuses co'
```
- PUN and PDN have identical ("mirror") structure → fewer transistors; produces inverted outputs.

## 10. Multi-Bit (Ripple-Carry) Adder
![EE476_L12_ripple_fa|850](Picture/EE476_L12_ripple_fa.png)
- `C_in` is useful for supporting subtraction (C_in = 1 for the "+1").
- **Save on inverters**: alternate inverted/non-inverted bit cells along the carry chain.
- **Critical path**: the carry ripples through every bit → **O(N)**. Can we use parallelism like the priority encoder? Not straightforward, due to the `c_i → c_{i+1}` dependency.

## 11. Carry Propagation and Generation
```
c_{i+1} = (a_i + b_i)·c_i + a_i·b_i
g_i = a_i·b_i      carry generation:  if g_i = 1, c_{i+1} = 1 regardless of c_i
p_i = a_i + b_i    carry propagation: if p_i = 1, c_{i+1} = c_i
c_{i+1} = p_i·c_i + g_i,      s_i = a_i ⊕ b_i ⊕ c_i
```
- Quick note: the classic definition is `p_i = a_i ⊕ b_i` (reusable for s_i); both work in the carry chain.
- p_i and g_i are **independent of the carry chain** and computed **in parallel** for all digits. Not super helpful yet… the dependency `c_{i+1} = p_i·c_i + g_i` still exists.

**Group P/G** — do as much as possible before depending on c_i:
```
c4 = p3c3 + g3 = … = p3p2p1p0·c0 + (p3p2p1g0 + p3p2g1 + p3g2 + g3)
   = p_{3:0}·c0 + g_{3:0}           ← neither p_{3:0} nor g_{3:0} depends on the carry chain!

p_{i:j} = p_i p_{i−1} … p_j = Π_{k=j}^{i} p_k                 (p_{i:i} = p_i;  p_{i:j} = p_{i:k}·p_{k−1:j})
g_{i:j} = g_i + Σ_{k=j+1}^{i} p_{i:k}·g_{k−1}                  (g_{i:i} = g_i;  g_{i:j} = g_{i:k} + p_{i:k}·g_{k−1:j})
c_{i+1} = p_{i:j}·c_j + g_{i:j}
```
- Associative combine → prefix trees (black cell = G & P, gray cell = G only, buffer). Built from **AO21** = `OR(AND2, 1)`; exploit bubble propagation.

## 12. Carry-Skip, Look-Ahead and Select Adders (16-bit, 4-bit groups)
> ⚠️ **Index change** (textbook convention): previously bits 15:0, c_0 = carry-in, c_16 = MSB carry-out, **c_i = carry-IN of bit i**. Here bits **16:1**, c_in = carry-in, c_0 = LSB carry-out, c_16 = MSB carry-out, **c_i = carry-OUT of bit i**.

![EE476_L12_adders|850](Picture/EE476_L12_adders.png)

**Carry-skip**
- Red box = 4-bit P/G network. Recall `c_j = p_{i:j}·c_{i−1} + g_{i:j}`.
- **Key**: if `p_{i:j} = 0`, c_j **no longer depends on c_{i−1}**! Otherwise c_j takes the faster of `p_{i:j}·c_{i−1}` and `g_{i:j}` (the former is typically faster) → a MUX skips the group.
- Critical path: generate in group 1 (`g1 = 1, g2 = g3 = g4 = 0`, so `p_{4:1} = 0`), propagate through groups 8:5 and 12:9 by skipping (`p_{8:5} = p_{12:9} = 1`), then ripple through 16:13 (`g16..g13 = 0, p16..p13 = 1`):
```
t_pd = t_pg + 3t_ao21 + 3t_mux + 3t_ao21 + t_xor2
t_cd = 2t_xor2          (s1 = a1 ⊕ b1 ⊕ c_in; slide writes c1)
```
- Real numbers depend on the gate implementation (e.g. AND5 for p4p3p2p1c_in, XOR3 for a1 ⊕ b1 ⊕ c_in).

**Carry look-ahead (CLA)**: bit & group P/G network per block, ripple only between blocks (and in the last block):
```
t_pd = t_pg + t_pg(4) + 3t_ao21 + 3t_ao21 + t_xor2
        gen p,g  group P,G  look-ahead  ripple 16:13  sum
```

**Carry select**: compute both (c_in = 0 and 1), then select — trade off **area for performance**:
```
t_pd = t_pg + 4t_ao21 + 2t_ao21 + t_mux
```

**Performance comparison**
| Adder | t_pd | Distinguishing term |
|---|---|---|
| Carry skip | t_pg + 3t_ao21 + 3t_mux + 3t_ao21 + t_xor2 | 3t_mux + t_xor2 |
| Carry look-ahead | t_pg + t_pg(4) + 3t_ao21 + 3t_ao21 + t_xor2 | t_pg(4) + t_xor2 |
| Carry select | t_pg + 4t_ao21 + 2t_ao21 + t_mux | t_mux |
- Skip and look-ahead are pretty close (`g_{4:1} = p4p3p2g1 + p4p3g2 + p4g3 + g4`).

**Variable group size**: least significant bits matter more than most significant bits!! → **smaller groups at the LSB end, larger at the MSB end**.

## 13. Counters
**RTL example** — synchronous reset, no enable, no terminal count (terminal = max), non-programmable (initial = 0)
```systemverilog
always_ff @(posedge clk) begin
  if (~rst_n) begin
    cnt  <= 'b0;
    done <= 1'b0;
  end else begin
    cnt  <= cnt + 1;
    done <= &cnt;
  end
end
```

**Basic counter**: toggle a flop when **ALL lower-significance bits are ones** (AND gates); TC = terminal count (overflow).

![EE476_L12_counter|850](Picture/EE476_L12_counter.png)

| Type | Idea | Pros / cons |
|---|---|---|
| **Basic synchronous** | XOR toggle + AND chain | Challenge: AND gates form a **long critical path** for wide counters |
| **Fast counter** | Break into a least-significant segment (prescalar, LSS-TC) and a most-significant segment (MSS-TC) | Breaks the long path; MSS may take > 1 cycle (skewed clocks, more sections, or intentional **multi-cycle paths**) |
| **Async (ripple) counter** | Use each flop's output as the next flop's clock | Very fast and simple, but async behavior is difficult for variation/setup/hold analyses → limited use |
| **Up/down** | Up: `cnt <= cnt + 1`; down: `cnt <= cnt − 1 = cnt + 4'b1111` | One adder, `up` selects the addend |
| **Multi-function** | Up, down, **preload**, enable, reset | Mux (load) in front of D, en gates the clock |

## 14. [Optional] Topics
- Leading-zero detector, multiplier, floating-point arithmetic — listed in the outline, not covered in these slides.
