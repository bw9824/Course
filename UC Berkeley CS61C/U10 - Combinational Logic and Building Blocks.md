# U10 - Combinational Logic and Building Blocks

## Big Picture
- Any CL function can be described by a **truth table**, simplified with **Boolean algebra**, then built from gates.
- Reusable blocks: **mux, decoder, adder, ALU** → the parts list of the datapath.

---

## 1. Truth Table → Sum of Products
- For each row with output 1, AND the inputs (complemented if 0), then OR all rows.
- Majority of 3 (a, b, c): `y = a'bc + ab'c + abc' + abc` → simplify → **`y = ab + bc + ac`**

## 2. Boolean Algebra Laws
| Law | AND form | OR form |
|---|---|---|
| Identity | x·1 = x | x + 0 = x |
| Null | x·0 = 0 | x + 1 = 1 |
| Idempotent | x·x = x | x + x = x |
| Complement | x·x' = 0 | x + x' = 1 |
| Absorption | x(x + y) = x | x + xy = x |
| Distributive | x(y + z) = xy + xz | x + yz = (x + y)(x + z) |
| **De Morgan** | (xy)' = x' + y' | (x + y)' = x'y' |
- Useful: `x + x'y = x + y`.

## 3. Multiplexer (Mux)
- 2:1 mux: `y = s'·a + s·b`.
- N-bit wide: replicate per bit. 4:1 mux = tree of 2:1 muxes, select = 2 bits.
- Datapath uses muxes **everywhere** (ALU input select, write-back select, PC select).

## 4. Adders
### Half adder / Full adder
| a | b | c_in | s | c_out |
|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 |
| 0 | 1 | 0 | 1 | 0 |
| 1 | 1 | 0 | 0 | 1 |
| 1 | 1 | 1 | 1 | 1 |
- **s = a ⊕ b ⊕ c_in**
- **c_out = ab + a·c_in + b·c_in** (majority)

### Ripple-Carry Adder
- Chain N full adders; carry ripples → delay **O(N)**.
- Faster: carry-lookahead (O(log N)), carry-select (trade area for speed).

### Subtraction
- a − b = a + (~b) + 1 → XOR each b bit with `SUB`, feed `SUB` into c_in of bit 0.
```
b_i ──⊕── to adder        c_in(0) = SUB
     SUB
```

### Overflow (signed)
- **overflow = c_in(MSB) ⊕ c_out(MSB)**
- Unsigned overflow = c_out(MSB) (for add).

## 5. ALU
- Compute candidates (add/sub, and, or, xor, shifts, slt) **in parallel**, select with a mux by `ALUSel`.
```
A ─┬─[ +/- ]──┐
B ─┼─[ AND ]──┤
   ├─[ OR  ]──┼──[ MUX ]──► result
   ├─[ XOR ]──┤     ▲
   └─[ SLL ]──┘   ALUSel
```
- Same idea as the "Logical Function Unit" in [[Course/UW EEP 535A Digital Systems Design With Field Programmable Gate Arrays/Week 4]] §3.

## 6. Other Blocks
| Block | Function | Datapath use |
|---|---|---|
| Decoder (n → 2^n) | One-hot select | Register file write enable |
| Comparator | `==`, `<` (signed / unsigned) | **Branch comparator** |
| Shifter (barrel) | Shift by k in log stages | `sll`, `srl`, `sra` |
| Sign/zero extender | Wire replication | Immediates, `lb` vs `lbu` |

> 💡 Logisim tip: build each block as a **subcircuit** with clear input/output pins, test it alone with a small test circuit, then compose. Same discipline as unit testing in Verilog.
