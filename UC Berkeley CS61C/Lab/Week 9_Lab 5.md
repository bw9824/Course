# Lab 5 — Logisim
Due Tue 10/20/2026, local (GUI). Prep for Project 3. Notes: [Week 7](../Week%207.md).
- Use only the course build (`bash tools/download_tools.sh`, needs Java 16+). **Logisim does not auto-save** — save and commit often.
- Don't move / edit the provided I/O pins or harnesses; don't edit `tests/out/*.ref`. Test with `python3 test.py`.

## Exercise 1 — Interface
- AND gate + 2 input pins + 1 output pin; **Poke** tool toggles inputs.
- Dragging across a wire does **not** connect; ending on a wire creates a junction (big dot).

| Wire color | Meaning |
|---|---|
| dark / bright green | 0 / 1 |
| blue | floating (`UUUU`, not driven) |
| red | conflict (`EEEE`, two drivers) |
| black | multi-bit bus |
| orange | **bit-width mismatch** |

## Exercise 2 — Sub-circuits (only AND / OR / NOT, reuse your own sub-circuits)
| Sub-circuit | Build |
|---|---|
| NAND2 | NOT(AND(A, B)) |
| NOR2 | NOT(OR(A, B)) |
| XOR2 | `A·B' + A'·B` (or OR(A,B) AND NAND2(A,B)) |
| MUX2 | `out = SEL'·A + SEL·B` |
| MUX4 | two MUX2 on **SEL0** (bit 0) + one MUX2 on **SEL1** (bit 1) |
- Don't rename sub-circuits; don't swap SEL0 / SEL1.

## Exercise 3 — Storing State: AddMachine
![CS61C_Lab5_addmachine|750](../HW/Picture/CS61C_Lab5_addmachine.png)
- 8-bit Adder + 8-bit Register + 8-bit Constant 1 (set **Data Bits = 8** everywhere → no "Incompatible widths").
- `ADD_OUT` from the adder, `REG_OUT` from the register; `clk` → register clock.
- Simulate: Tick Half Cycle `Ctrl/Cmd+T`, Full Cycle `F2`, auto ticks `Ctrl/Cmd+K`, reset `Ctrl/Cmd+R`.
- Registers are **rising-edge** triggered → the second half-tick (falling edge) changes nothing. "Extremely important for Project 3."

## Advanced Features
| Feature | Use |
|---|---|
| **Splitter** | split a bus into fields / merge fields into a bus (set fan-out + bit mapping) — e.g. instruction fields |
| **Tunnel** | named invisible wire (label is case-sensitive) |
| **Bit Extender** | zero / sign extend or truncate — clearer than a splitter for width changes |

## Exercise 4 — RotRight
![CS61C_Lab5_rotright|900](../HW/Picture/CS61C_Lab5_rotright.png)
**Q:** `RotRight(INPUT0[15:0], AMOUNT[3:0])` = `A >> B | A << (16 − B)`. No shifters, no clock. Why is AMOUNT 4 bits?
**Ans:**
- 4 bits because rotation amounts are 0 … 15 (rotating by 16 = no change).
- Build fixed rotators `rot1`, `rot2`, `rot4`, `rot8` with **splitters only** (rotating by k = re-wiring bit i to bit (i − k) mod 16).
- Chain them; mux *k* chooses rotated / not rotated using **AMOUNT[k]** → any amount = sum of powers of 2 (9 = 8 + 1). This is exactly a **barrel shifter** (log₂16 = 4 stages).
