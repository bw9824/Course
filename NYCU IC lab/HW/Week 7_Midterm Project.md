## Midterm Project: Maze Router Accelerator (MRA)

> 2023 Fall, announced Week 7, due Week 10. TAs rate it ★★★★★. 1de pass rate ~59 % (2023 Fall); the same project ran again in 2024 Spring.
> Sources: Midterm Project spec, *AXI4 Introduction* and *Midterm Project Note* slides (TA Lin-Hung Lai).

**Q:** Build a router chip. A pattern gives a `frame_id` and a list of nets (source / sink terminal coordinates). Fetch the 64×64 location map and weight map from DRAM over **AXI4**, connect every net's source to its sink with a path that avoids other macros and paths, write the routed map back to DRAM, and output the total path **cost** (sum of weights on the paths).

### 1. Spec summary
| Item | Value |
|---|---|
| Top / file | `MRA` / `MRA.v` |
| Frame | 64 × 64 × 4-bit location map (0 = empty, 1–15 = NET_ID); 2-cell margin never holds macros |
| Nets | 1–15 per frame; each net = source macro + sink macro (2–6 cells wide, or 2–4 if > 10 nets), one terminal each |
| Inputs | `in_valid`, `frame_id[4:0]` (0–31), `net_id[3:0]` (2 cycles each), `loc_x[5:0]`, `loc_y[5:0]` (source, then sink) |
| Output | `busy` (high while working), plus the routed map in DRAM and the cost |
| Clock | ≤ 15 ns, your choice; IO delay = 0.5 × CT |
| Limits | Area ≤ 2,500,000 µm²; latency ≤ 1,000,000 cycles; **must use SRAM** |
| Demo DRAM latency | 300–500 cycles (random) |
| Grading | Sample cases 20 % + random functionality 50 % + **Total latency × Cycle time** 30 % (area doesn't score) |
| Checks (in order) | ① map consistent with the original ② every source reaches its sink ③ reported cost matches your map |

![NYCU_ICLAB_MP_system|800](Picture/NYCU_ICLAB_MP_system.png)

**DRAM map**
| Data | Address of frame `id` |
|---|---|
| Location map | `0x0001_0000 + id × 0x800` … `+ 0x7FF` |
| Weight map | `0x0002_0000 + id × 0x800` … `+ 0x7FF` |
- 1 byte = 2 cells (`[3:0]` first, `[7:4]` second), raster order. Example: frame 5 → `0x0001_2800–0x0001_2FFF` and `0x0002_2800–0x0002_2FFF`.

### 2. AXI4 (full, with bursts) in this project
| Term | Meaning |
|---|---|
| Transaction | M bursts |
| Burst | N beats, `N = AxLEN + 1` (up to 256) |
| Beat | One data transfer, 128 bits here |

| Signal | Value in MP |
|---|---|
| `AxID[3:0]` | Fixed (no reordering) |
| `AxADDR[31:0]` | Byte address of the first beat |
| `AxLEN[7:0]` | Beats − 1 |
| `AxSIZE[2:0]` | `3'b100` = 16 bytes per beat |
| `AxBURST[1:0]` | `2'b01` INCR only |
| `RLAST` / `WLAST` | Marks the last beat |
| `BRESP` | OKAY only |
- One frame = 2048 bytes = **128 beats** → one burst with `ARLEN = 127` (or two of 64).
- Handshake rules as in Lab03: VALID never waits for READY; READY may wait for VALID.

### 3. Algorithm: Lee maze router (the TA's method)
![NYCU_ICLAB_MP_lee|850](Picture/NYCU_ICLAB_MP_lee.png)

| Step | Action |
|---|---|
| 0 | Read inputs; fetch location + weight maps (AXI4) into SRAM |
| 1 | **Fill**: wave-propagate from the source with labels `1, 2, 3, 1, 2, 3 …` into empty cells until the sink is reached |
| 2 | **Retrace** from the sink: step to a neighbour with the previous label (`… 3 → 2 → 1 → 3 …`), priority **Down (y+1) > Up (y−1) > Right (x+1) > Left (x−1)** |
| 3 | Write the NET_ID onto the path cells; clear the other labels |
| 4 | Cost += weights of path cells (source and sink excluded) |
| — | Repeat 1–4 for every net in the given order |
| 5 | Write the frame back to DRAM, then pull `busy` low |
- Lee's algorithm always finds a shortest path if one exists, but needs memory for the whole grid and is slow in software. The hardware trick is **2-bit labels**: the previous wave always has the previous label mod 3, so 0 = empty, 1/2/3 = wave, plus "blocked".
- Any valid routing passes; it doesn't have to match the TA's path. Cost is only checked against **your** map.

### 4. Architecture hints
- The TAs' recommended order: PATTERN → AXI read → AXI write → memory plan → FSM per step → algorithm → more tests → find the bottleneck → optimize latency → optimize area → (optional) better cost.
- **Fill in parallel**: keep the 64×64 path map as registers (2 bits × 4096 = 8 kbit) so one cycle expands the whole wavefront (every empty cell next to a labelled one). The location map / weight map live in SRAM.
- DRAM latency (300–500 cycles) dominates: start fetching the weight map while routing the first net, and write back with long bursts.
- The FOM is `latency × cycle time`; area only has to stay below 2.5 M µm². Spend area on parallel fill and pipelined DRAM access.
- 2024 Fall MP was an ISP (auto-focus / auto-exposure) over the same DRAM + AXI4 style. Past students' advice: keep the cycle time very low, since DRAM waits are counted in cycles. Pipeline even large muxes, and replace dividers with multi-cycle subtraction.
