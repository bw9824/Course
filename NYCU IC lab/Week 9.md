# Static Timing Analysis (Clock Latency, Uncertainty, Multicycle) and Clock-Domain Crossing

> **Source:** 2023 Fall Lecture 07 *Static Timing Analysis* + *Jasper CDC* (TA Ting-Yu Chang). Exercise: [[Lab/Week 9_Lab 07|Lab07 PRNG with CDC]].

## 1. STA vs DTA
| | Static timing analysis (STA) | Dynamic timing analysis (DTA) |
|---|---|---|
| How | Analyze **every** timing path against constraints, no vectors | Simulate with test vectors (gate / post-sim with SDF) |
| Coverage | Complete for timing | Depends on the vectors |
| Speed | Fast (per corner) | Slow, especially post-sim |
| Also checks function? | No | Yes |
- Timing is the one thing you can't compromise: a chip that misses timing doesn't work.

## 2. Clock Latency
| Type | From → to | Command |
|---|---|---|
| Source latency | Clock source → clock definition point (on- or off-chip) | `set_clock_latency -source 2.0 CLK` |
| Network latency | Definition point → FF clock pin (clock tree) | `set_clock_latency 1.0 CLK` |
- Before CTS, DC treats the clock as **ideal** (0 delay); latency settings model the future clock tree. `report_clock -skew` shows them.
- Arrival and required times both include latency, so **equal** latency on launch and capture cancels. Only **different** latency (skew) changes setup / hold:

```
arrival  = T_launch + T_clk→Q + T_pd
required = T_capture + T_cycle − T_setup          (setup: arrival < required)
hold:      T_launch + T_clk→Q + T_cd > T_capture + T_hold
```
- Capture clock later than launch → setup looser, hold tighter.

## 3. Clock Uncertainty
- Models jitter, skew and a margin for APR imperfection. It **tightens** both checks.
- Setup uses the **minus** uncertainty (subtracted from required time); hold uses the **plus** uncertainty.

```tcl
set_clock_uncertainty -setup 0.5 CLK1
set_clock_uncertainty -hold  0.3 CLK1
set_clock_uncertainty -from CLK1 -to CLK2 0.7      ;# inter-clock
```
- For a CLK1 → CLK2 path without an inter-clock value, DC uses the **capture** clock's (CLK2) uncertainty. In the slide example the required time drops from 10.00 to 9.40 (−0.6), then to 9.30 once the 0.7 inter-clock value is set.

**Check edge summary (positive-edge FFs)**
| Check | Required edge |
|---|---|
| Setup | ideal capture edge + (source + network latency) − setup uncertainty − library T_setup |
| Hold | ideal launch-aligned edge + (source + network latency) + hold uncertainty + library T_hold |

## 4. Multicycle Paths
- Some paths are allowed several cycles (e.g. a big block only sampled every 2nd cycle with an enable).

![NYCU_ICLAB_W9_multicycle|800](HW/Picture/NYCU_ICLAB_W9_multicycle.png)

| Command | Effect |
|---|---|
| default | setup = 1 cycle, hold = 0 |
| `set_multicycle_path 2 -setup -from A -to B` | Setup checked at edge 2, **but** the hold edge also moves to edge 1 (much tighter) |
| `+ set_multicycle_path 1 -hold -from A -to B` | Moves hold back to edge 0, which is what you want |
- `-end` (default for setup) counts in capture-clock cycles; `-start` (default for hold) in launch-clock cycles. Matters when the two clocks differ.

## 5. Clock-Domain Crossing
- Different blocks run at different clocks so the fast ones aren't held back by slow ones.
- A signal from an unrelated clock can change inside the setup/hold window → **metastability**. Since it can't be avoided, it must be **contained**.

![NYCU_ICLAB_W9_cdc|850](HW/Picture/NYCU_ICLAB_W9_cdc.png)

| Scheme | Carries | Cost |
|---|---|---|
| 2-FF (NDFF) synchronizer | 1-bit level (flag) | 2 cycles latency |
| Toggle + 2-FF + XOR (pulse sync) | 1-cycle event | Source pulses must be spaced out |
| **Handshake** (REQ/ACK each through NDFF, data held stable) | Multi-bit word, low rate | High, uncertain latency |
| **Async FIFO** (dual-port RAM + Gray pointers) | Multi-bit stream, high rate | Complex; memory area |

![NYCU_ICLAB_W9_async_fifo|850](HW/Picture/NYCU_ICLAB_W9_async_fifo.png)

- **Never** run a multi-bit binary value through separate 2-FF synchronizers: bits can resolve on different cycles → garbage. Gray code changes one bit per step, so a sampled pointer is either the old or the new value.

**Telling the tools about it**
```tcl
set_clock_groups -name group1 -asynchronous -group {clk1} -group {clk2} -group {clk3}  ;# no STA across domains
set_false_path -from FF_A/CK -to FF_D/D                                                ;# path-level exception
```
```tcl
pt_shell> set_annotated_check 0 -setup -from F1/CK -to F1/D -clock rise   ;# first sync flop may go
pt_shell> set_annotated_check 0 -hold  -from F1/CK -to F1/D -clock rise   ;# metastable by design
```
- Only exclude paths that really have a synchronizer; otherwise you hide real bugs.

## 6. Jasper CDC (formal structural + functional checks)
| Step | Command |
|---|---|
| Find clock domains / CDC pairs | `check_cdc -clock_domain -find`, `check_cdc -pair -find` |
| Map your synchronizers to schemes | `check_cdc -scheme -add handshake -module Handshake_syn -map {...}`; same for `fifo` |
| Find convergence | `check_cdc -group -find` |

| Scheme | Violations Jasper looks for |
|---|---|
| Handshake | `ACK_WO_SREQ`, `DAT_HS_STBL` (data changed before ACK), `NAK_WO_SREQ`, `NRQ_WO_DACK`, `REQ_NO_HOLD` |
| FIFO | `POP_ON_EMTY`, `PSH_ON_FULL`, `RPT_NO_GRAY`, `WPT_NO_GRAY` |
- Don't rename the mapped modules / ports. Add one register stage after the dual-port SRAM read data in the read clock, or Jasper reports `CDC_NO_SYNC`.
