# Week 14 – Lab 12: APR I (your Lab05 convolution design on a chip)

> **Context.** Take the Lab05 design (convolution + max pooling / transposed convolution with SRAM, renamed `CAD`) through the full Innovus flow: synthesis → APR → post-layout simulation. You may use the TA's design for less performance credit. This lab teaches the flow; Lab13 adds power/IR analysis, and the Final Project uses the same flow.
> Source: 2023 Fall Lab12 exercise and check list.

---

## 1. Design recap (from Lab05)
| Item | Value |
|---|---|
| Inputs | 16 images (8×8 / 16×16 / 32×32, signed 8-bit) + 16 kernels (5×5), then 16 × (mode, image idx, kernel idx) |
| Modes | 0: convolution + 2×2 max pooling · 1: transposed convolution |
| Output | Serial: 1 bit per cycle, 20-bit values from LSB, raster order (pad count is limited on a chip) |
| Must use | Self-generated SRAM (area must appear in the report) |
| Limits | Clock ≤ 20 ns, cell area ≤ 30,000,000 µm², latency ≤ 100,000 cycles, no latch |
- Details and tricks: [[Week 6_Lab 05]].

## 2. APR constraints

![NYCU_ICLAB_W14_floorplan|800](../HW/Picture/NYCU_ICLAB_W14_floorplan.png)

| Category | Lab12 rule |
|---|---|
| Floorplan | Core size free; core-to-IO ≥ 250 on each side; all hard macros inside the core |
| Core ring | Top/bottom odd metal, left/right even metal, width 9, wire group, interleaving, **≥ 10 pairs** |
| Stripes | Vertical even metal, horizontal odd metal, width ≥ 2, gap (stripe–stripe or stripe–edge) < 200 |
| Power pads | ≥ 1 pair core power, ≥ 1 pair IO power, connected to the ring |
| Timing | No negative slack after post-route setup/hold (with SI); DRV = 0 |
| Verification | No LVS (`verify connectivity`) or DRC (`verify geometry`) violations, after core fillers |

## 3. Grading
| Design used | Correctness (syn + RTL + gate + APR + post-sim) | Performance |
|---|---|---|
| Your own | 70 % | 30 %: **chip area × total latency** (post-sim clock × (latency + 1)) |
| TA's | 70 % | 10 % |
- `./00_tar <pre-layout period> <post-layout period> ME|TA`. RTL/gate are demoed at the pre-layout clock, APR at the post-layout clock.
- Submit RTL, clock file, `04_MEM` (SRAM `.v/.db/.lef/.lib`), file list, and the APR files (`.sdc`, `.inn` + `.inn.dat`, `.io`, `.v`, `.sdf`).

## 4. Practical tips
- Size the core from cell area + SRAM area at ~70–80 % utilization; a slightly larger core routes more easily, and the die area includes the 250 margins and the pad ring anyway, so the core is only part of the score's area.
- Place SRAMs along the core edge, pins facing the logic; add block rings; leave a channel.
- Post-layout clock is usually a little longer than pre-layout. Leave synthesis slack so post-route timing closes.
- If hold fails after CTS/route, run `optDesign -postRoute -hold` (it inserts delay cells); avoid huge input-delay assumptions.
- **Restore your own tarball in a fresh folder and walk the checklist.** Most failures are missing files or a wrong SDC waveform.

## 5. Takeaways
- APR = floorplan → power → place → CTS → route → verify, with check-and-fix at every stage.
- Pad-limited vs core-limited, ring/stripe sizing, and margins set the final chip area as much as your RTL does.
