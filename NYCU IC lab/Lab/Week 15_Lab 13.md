# Week 15 – Lab 13: APR II (layout of a TA netlist + power and IR-drop analysis)

> **Context.** No RTL. The TA gives a netlist (the 2023 Fall handout describes the Lab06 Huffman-code design, `out_mode` 0 = "ILOVE", 1 = "ICLAB"). You finish `CHIP.io` and `CHIP_SHELL.v`, run the whole Lab12 flow under new layout rules, then run power and rail analysis and prove the IR drop is within spec. Graded by a **report** with screenshots.
> Source: 2023 Fall Lab13 exercise, check list, and power-rail tutorial.

---

## 1. Layout specification
| Item | Rule |
|---|---|
| SDC | Period fixed 20 ns, input/output delay 10 ns |
| Power pads | ≥ 1 pair core power **and** ≥ 1 pair IO power **on each side** |
| Floorplan | Core size free; core-to-IO > 100 per side |
| Core ring | Top/bottom odd metal, left/right even metal, width 9, wire group, interleaving, **≥ 4 pairs** |
| Stripes | Vertical even metal, horizontal odd metal; width and count free |
| Timing | Post-route setup/hold slack ≥ 0; DRV (fanout, cap, tran) = 0 |
| Verification | No DRC / LVS violations, re-checked **after** fillers (an isolated filler can open LVS) |
| Rail | VCC threshold 1.7 V, GND threshold 0.1 V; **IR drop ≤ 2 mV** |
| Post-sim | Same latency as gate-level (20 ns, ~32,000 cycles in the 2022 checklist) |

## 2. Flow

![NYCU_ICLAB_W15_irdrop|850](../HW/Picture/NYCU_ICLAB_W15_irdrop.png)

1. Write `CHIP.io` (pad order, corners, power pads on all 4 sides) and `CHIP_SHELL.v` (pad instances wired to the core).
2. Lab12 flow: import → floorplan → ring/stripes → place → CTS → route → optimize → fillers → DRC/LVS.
3. Save netlist + SDF, run post-layout simulation (`06_POST`) → `CHIP_POST.fsdb`.
4. Power analysis (FSDB-based) → rail analysis (PG library tech + std cells) → IR-drop map. Details in [[Week 15]].

## 3. Getting the IR drop down
| Knob | Why it helps |
|---|---|
| More / wider stripes, both directions | Lower grid resistance to every cell |
| Power pads on every side, near the middle of each side | Shorter path to the core centre |
| Square core | No long thin power paths |
| Decap / filler cells with caps | Local charge for switching bursts |
- This design is small and slow (20 ns), so a reasonable ring and stripe grid normally passes. If not, add stripe sets before changing anything else.

## 4. Submission
- `09_SUBMIT/Lab13_iclabXXX/`: `CHIP_iclabXXX.inn` + `.inn.dat/`, `CHIP_SHELL_iclabXXX.v`, `CHIP_iclabXXX.io`. Missing any file = fail.
- Report `Lab13_report_iclabXXX.pdf` (screenshots + short explanations, from the TA template). Report = 100 points; second-demo pass = 70.

## 5. Takeaways
- Timing-clean is not enough: power integrity (IR drop, EM) is the last sign-off step.
- IR drop is mostly a floorplan/power-plan decision. Fix it with pads and stripes, not RTL.
