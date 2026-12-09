# Week 12 – Lab 10: Coverage & Assertion for the Tea House

> **Context.** No design this time. You write the **verification environment** for the Lab09 system: a constrained-random `PATTERN.sv` that hits 100 % functional coverage and catches wrong answers, and a `CHECKER.sv` with covergroups + 9 SVA assertions that catch spec violations.
> Source: 2023 Fall Lab10 spec; past students' notes.

---

## 1. How it is graded

![NYCU_ICLAB_Lab10_demo|900](../HW/Picture/NYCU_ICLAB_Lab10_demo.png)

| Part | Weight |
|---|---|
| `./00_run_cov` normal (2 %) + FAIL_1…4 "Wrong Answer" (8 %) | 10 % |
| 100 % coverage (requires the above) | 30 % |
| Simulation time of the coverage run (only if everything passes) | 10 % |
| `./01_run` normal + SPEC_1_1 … SPEC_9_2 ("Assertion X is violated") | 50 % |
- Submit `PATTERN.sv`, `CHECKER.sv`, `dram.dat`, `Usertype_BEV.sv`. Generate patterns **inside** PATTERN.sv (no reading pattern files), but the DRAM init comes from your `dram.dat`.
- Names containing *error*, *latch*, *fail* are forbidden.

## 2. Coverage goals (CHECKER.sv)
| # | Covergroup / point | Goal |
|---|---|---|
| 1 | Beverage type | each of 8 ≥ 100 |
| 2 | Size | each of 3 ≥ 100 |
| 3 | Cross type × size | each of 24 ≥ 100 |
| 4 | `err_msg` sampled at `out_valid` | each of 4 ≥ 20 |
| 5 | Action transitions (sampled `iff sel_action_valid`) | each of 9 ≥ 200 |
| 6 | Supply material, `auto_bin_max = 32` | each bin ≥ 1 |

**Cheapest pattern plan** (fewer operations = shorter sim time):
- Goal 5 needs 9 × 200 = 1800 transitions → at least ~1801 operations. Schedule the action sequence **deterministically** (cycle through all 9 transitions) instead of random.
- Goal 3 needs 24 × 100 = 2400 Make Drinks, and goal 5 needs ≥ 600 Supply and ≥ 600 Check Date (each starts 3 transitions × 200). So the floor is about **3600 operations**; make one action order meet goals 3 and 5 together.
- Goal 4: make enough failing cases on purpose: an expired date for `No_Exp`, an empty box for `No_Ing`, a big supply for `Ing_OF`. Design `dram.dat` so these happen naturally.
- Goal 6: 4 ingredients × 12 bits, 32 bins of 128 values. Sweep the supply amounts through every bin.
- Keep the idle gaps at the minimum (1 cycle) and finish right after the last pattern.

## 3. Assertions (CHECKER.sv)
| # | Spec | SVA idea |
|---|---|---|
| 1 | All outputs 0 after reset | check at `negedge rst_n` (+ small delay) |
| 2 | Latency < 1000 per operation | `$fell(last input valid) \|-> ##[1:999] out_valid` |
| 3 | `complete` ⇒ `err_msg == No_Err` | `out_valid && complete \|-> err_msg == 0` |
| 4 | Next input valid 1–4 cycles after the previous falls | per action, sequence of `$fell(x) \|-> ##[1:4] next` |
| 5 | Input valids never overlap | `$onehot0({...})` |
| 6 | `out_valid` exactly 1 cycle | `out_valid \|=> !out_valid` |
| 7 | Next operation 1–4 cycles after `out_valid` falls | `$fell(out_valid) \|-> ##[1:4] sel_action_valid` |
| 8 | Input date is a legal calendar date | Immediate check on month 1–12 and day vs month (Feb = 28) |
| 9 | `C_in_valid` 1 cycle, not again before `C_out_valid` | `C_in_valid \|=> !C_in_valid` + a "busy" flag |
- Print exactly the TA message (copy from `message.txt`) and `$fatal`.
- #4 is the hardest: the "next" valid depends on the action (Supply has 4 `box_sup_valid` pulses). Track the expected next input with a small state variable in CHECKER.
- Assertion 4 must also see that `sel_action_valid` is followed by the right valid for that action.

## 4. PATTERN.sv as a golden model
- Keep a copy of the DRAM (`dram.dat` loaded with `$readmemh`) in the pattern; model Make Drink / Supply / Check Date and compare at `out_valid`. Supply updates the box even on `Ing_OF`, and failed Make Drinks don't.
- FAIL_1…4 are wrong designs: compare `complete` **and** `err_msg` each time, and stop at the first mismatch with "Wrong Answer".

## 5. Takeaways
- Coverage tells you when to **stop** testing; assertions tell you **where** it broke.
- Directed ordering beats pure randomness when the score includes simulation time.
- Write assertions from the spec, not from your design: the TA's buggy patterns break the spec in ways your own design never does.
