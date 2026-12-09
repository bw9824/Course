# Cell-Based APR I: Innovus Flow from Netlist to Routed Chip

> **Source:** 2023 Fall Lecture 12 *Cell-Based APR Design Flow* (Mu-Yun Weng), *Lab12 APR flow* tutorial, *Lab12 check list*. Exercise: [[Lab/Week 14_Lab 12|Lab12 APR of your own Lab05 design]].

## 1. Where APR Fits
- RTL → synthesis (DC, [[Week 7]]) → **physical implementation (Innovus)** → post-layout simulation with the layout SDF.
- New problems once wires are real: **timing closure** (wire RC), **signal-integrity closure** (crosstalk), **power closure** (IR drop, electromigration).

![NYCU_ICLAB_W14_apr_flow|900](HW/Picture/NYCU_ICLAB_W14_apr_flow.png)

## 2. Data Preparation
| File | Content |
|---|---|
| `.lib` (slow / fast, std cells, IO, SRAM) | Timing: delay vs input slew and output load |
| `.lef` (tech + cells + IO + SRAM, antenna) | Physical: metal layers, pitch, direction; cell size, pin shapes |
| `.captbl` / `.tch` | RC extraction tables |
| CeltIC `.cdb` | Noise models for SI optimization |
| `.gds` | Final layout geometry |
| `CHIP.sdc` | From DC: `write_sdc` |
| `CHIP_SYN.v` | `cat CHIP_SHELL.v CORE_SYN.v`: core netlist + I/O, I/O-power and core-power pads |
| `CHIP.io` | Pad order per side: `Pad: <instance> <N/S/E/W> [PFILL/PCORNER]` |
- Pads (UMC 0.18): core power `PVDDC/PVSSC` (one pair ≈ 40–50 mA), IO power `PVDDR/PVSSR` (one pair per 3–4 output or 6–8 input pads), `PCORNER`, `PFILL`.
- **MMMC** (multi-mode multi-corner): max libraries (slow, worst case) for setup, min libraries (fast) for hold; analysis views combine a mode (SDC) and a corner.

## 3. Floorplan and Power Plan
![NYCU_ICLAB_W14_floorplan|850](HW/Picture/NYCU_ICLAB_W14_floorplan.png)

| Step | Command / note |
|---|---|
| Floorplan | `floorPlan -s coreW coreH left bottom right top`; place macros near corners/edges, keep routing channels |
| Global nets | `globalNetConnect VDD -type pgpin -pin VCC ...`, tie-high → VDD, tie-low → GND |
| Core ring | Wire group + interleaving; top/bottom odd metal, left/right even metal |
| Core power pins | Connect pads to the ring (`sroute` pad pins) |
| Stripes | ~one set per 100 µm; e.g. 1600 µm core → 15 sets |
| Block ring | Around each SRAM |
| Follow pins | `sroute -noBlockPins -noPadRings -noPadPins -noStripes` (std-cell rails) |
| IO fillers | `addIoFiller -cell PFILL ...` wide → narrow, last one `-fillAnyGap`. **Before routing.** |
- Why power planning: **electromigration** (current density, keep ≤ ~1 mA/µm) and **IR drop** (slower cells, setup/hold failures, less noise margin, leakage, latch-up).

## 4. Placement → CTS → Route
| Stage | Check | Fix |
|---|---|---|
| Placement (`setPrerouteAsObs`, blockages for macros) | `timeDesign -preCTS` (trial route + RC) | `optDesign -preCTS [-incr]` |
| **CTS** (buffer tree, balance insertion delay, low skew) | `timeDesign -postCTS [-hold]` | `optDesign -postCTS [-hold]` |
| **NanoRoute** (timing- and SI-driven, fix antenna with diodes) | `timeDesign -postRoute [-hold] [-si]` | `optDesign -postRoute [-si] [-hold]` |
| Finish | core fillers, `verify geometry` (DRC), `verify connectivity` (LVS) | |
- Reports land in `timingReports/` (`.cap`, `.fanout`, `.tran`, `_all.tarpt`). Goal: slack ≥ 0 and **DRV (fanout, cap, tran) = 0**.
- Clock problems CTS solves: heavy load, long insertion delay, skew, coupling to signals, clock power, electromigration on clock nets.
- **Crosstalk** fixes: buffers, upsized drivers, less congestion, shorter parallel runs, wider spacing, shielding.
- **Antenna effect**: during plasma etching, a long metal wire collects charge that can break the gate oxide it connects to. Antenna ratio = metal area / gate area. Fix with a jumper (layer change), an antenna diode, or a dummy transistor.
- **Filler cells** keep the n-well and power rails continuous, and some add decap.

## 5. Checklist Mindset
| Before submitting | |
|---|---|
| SDC | Period, waveform, input/output delay = ½ period |
| Floorplan | Core-to-IO margin, macros inside the core, IO fillers + corners present |
| Power | Ring pairs / width / wire group / interleaving; stripe spacing and width; core and IO power pads connected |
| Timing | Post-route setup and hold (with SI) slack ≥ 0, DRV = 0 |
| Verification | DRC + LVS clean **after** core fillers |
| Post-sim | Same latency in cycles as gate-level simulation |
