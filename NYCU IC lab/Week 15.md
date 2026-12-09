# APR II: Power and IR-Drop Analysis, Bonding Pads, Flow Review + Final Project

> **Source:** 2023 Fall Lecture 13 *APR II: Things to do after layout* (Shao-Hua Lian), *Lab13 Power Rail Analysis* tutorial, Final Project spec. Exercise: [[Lab/Week 15_Lab 13|Lab13 IR drop]]. Project: [[HW/Week 15_Final Project|Final Project: single-core CPU]].

## 1. Power Components (layout view)
| Component | Formula / source |
|---|---|
| Switching | P = ½ · C_L · V² · f · A (A = activity from VCD/FSDB or estimated) |
| Internal (short-circuit) | Both transistors on during a transition; from `.lib` |
| Leakage | No switching; from `.lib` |
- **Vector-based** analysis uses a simulation waveform (needs full-chip simulation with high-activity vectors). **Vector-independent** analysis uses a timing window file from STA plus estimated input toggle rates.

## 2. IR Drop and Electromigration
![NYCU_ICLAB_W15_irdrop|900](HW/Picture/NYCU_ICLAB_W15_irdrop.png)

| Problem | Effect | Prevention |
|---|---|---|
| **IR drop** (average or instantaneous) | Cells see less than VDD: slower, timing failures, less noise margin; worse in advanced nodes | Stripes, pad placement, square chip, decap cells |
| **Electromigration** | Long-term metal transport → resistance change, opens, shorts | Wire width from current density; tool compares per-wire current to foundry EM rules |

**Innovus rail analysis (Lab13)**
1. Save netlist + SDF → post-layout simulation → `CHIP_POST.fsdb`.
2. Power → Power Analysis → Run with the FSDB (scope `TESTBED/u_CHIP`) → `static_VCC.ptiavg`, `static_GND.ptiavg`.
3. Set PG Library Mode **Tech Only** → generate `techonly.cl`; then **Std Cells** → `stdcells.cl` (filler names, `icecaps.tch`, layermap, 1.8 V, VCC/GND).
4. Setup Rail Analysis (static, both libraries) → Run (domain PD; VCC 1.8 V threshold 1.7; GND 0 V threshold 0.1; power-pad XY files created by *Fetch*).
5. Power & Rail Result → Rail → `ir`: inspect the IR-drop map.

## 3. Bonding Pads
- A bonding pad (all metal layers stacked with vias) connects a die pad to a package pin.
- Flow (scripts from the foundry): export `CHIP.def` → `perl addbonding_v3.6.pl CHIP.def` → `source addbond.cmd` in Innovus.

## 4. Flow Review and LEF
| LEF part | Contains |
|---|---|
| Technology LEF | Layers (poly, metal, via), width/spacing/area rules, parasitics, **site** (e.g. `umc6site` 0.66 × 5.04), **pitch**, default direction, via rules |
| Cell / macro LEF | Each std cell, IO pad, SRAM: class, size, pins and their layers, obstructions |
- Pitch = routing-grid spacing; routing on grid reduces complexity and DRC errors.

## 5. Whole Course in One Line
```
RTL (Lab01–09) → verification (Lab03, 10, 11) → synthesis + STA (Week 5, 7, 9) → low power (Lab08) → APR (Lab12) → power/IR sign-off (Lab13)
```
