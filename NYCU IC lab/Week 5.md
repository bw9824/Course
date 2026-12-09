# Timing (Setup / Hold), Pipelining, DesignWare IP

> **Source:** 2023 Fall Lecture 04 *Advanced Sequential Circuit Design* (TA Jia-Yu Lee). Exercise: [[Lab/Week 5_Lab 04|Lab04 Siamese Neural Network]].

## 1. Launch and Capture
- Every timing path: **FF1 (launch edge) → combinational logic → FF2 (capture / latch edge one cycle later)**.
- **Setup time**: D must be stable *before* the capture edge. **Hold time**: D must stay stable *after* it. Violating either can make the FF **metastable**.

| Term | Meaning |
|---|---|
| Data arrival time | When data actually reaches FF2's D |
| Clock arrival time | When the clock actually reaches FF2 (includes skew) |
| Data required time | Latest (setup) / earliest (hold) time data may arrive |
| **Slack** | Margin; must be **≥ 0 (MET)** |
| t_pcq / t_ccq | Clock-to-Q **propagation** (max) / **contamination** (min) delay |
| t_pd / t_cd | Logic propagation (max) / contamination (min) delay |

![NYCU_ICLAB_W5_setup_hold|800](HW/Picture/NYCU_ICLAB_W5_setup_hold.png)

**Setup (max-delay) check**
```
T_cycle + t_skew > t_pcq + t_pd + t_setup
setup slack = (T_cycle + t_skew − t_setup) − (t_pcq + t_pd)
```
**Hold (min-delay) check**
```
t_ccq + t_cd > t_hold + t_skew
hold slack  = (t_ccq + t_cd) − (t_hold + t_skew)
```
- The clock period appears only in the setup check. Slowing the clock **never** fixes a hold violation.

| Violation | Cause | Fix |
|---|---|---|
| Setup | Too much logic in one cycle | **Pipeline** the path, simplify logic, or raise the clock period |
| Hold | Path too short (or big skew) | Add delay (buffers / inverters / muxes); normally done in back-end after **CTS** |

## 2. Area vs Time: Basic, Parallel, Pipeline
![NYCU_ICLAB_W5_laundry|800](HW/Picture/NYCU_ICLAB_W5_laundry.png)

| | Area | 4 loads |
|---|---|---|
| Basic (one washer-dryer) | 1 | 160 min |
| Parallel (two washer-dryers) | 2 | 80 min |
| Pipeline (washer + dryer, 0.7 each) | 1.4 | 100 min |

**Hardware version: compute `a + b + c + d` 1000 times** (a, b 8-bit; c, d 4-bit)

![NYCU_ICLAB_W5_adder_arch|800](HW/Picture/NYCU_ICLAB_W5_adder_arch.png)

- Pipeline timeline (one new input per cycle):

| T | Stage 1 | Stage 2 | Stage 3 |
|---|---|---|---|
| 0 | c1 + d1 | | |
| 1 | c2 + d2 | a1 + (c1+d1) | |
| 2 | c3 + d3 | a2 + (c2+d2) | b1 + (a1+c1+d1) → **out 1** |
| 3 | c4 + d4 | a3 + … | b2 + … → out 2 |

- **Latency** of one item does not improve (it can even grow); **throughput** improves.
- Ideal speed-up = number of stages, **only if stages are balanced**. The slowest stage sets the clock; register setup / clk→Q is overhead.

## 3. IP and DesignWare
| IP type | Form | Note |
|---|---|---|
| Soft IP | RTL | Flexible; must be verified |
| Firm IP | Netlist | Rare |
| Hard IP | GDSII | Fast but tied to one process |

**DesignWare Building Block IP**: pre-verified, parameterized, synthesizable components inside the Synopsys flow (Logic, Math, Memory/FIFO, DSP, data integrity, GTECH generic gates…).

**Two ways to use it**
| | Operator inference | Instantiation |
|---|---|---|
| How | Write `+ - * / == <` | Instantiate `DW02_mult`, `DW_fp_add`, … |
| Control | Default function only | Pick architecture / parameters |
| Extra | DC does arithmetic optimization (`a+b+c+d → (a+b)+(c+d)`) and **resource sharing** | Pre-compiled sub-blocks speed up synthesis |

| Synthetic operator | HDL |
|---|---|
| adder / subtractor | `+`, `-` |
| comparator | `== < <= > >=` |
| multiplier | `*` |
| selector | `if`, `case` |
| divider | `/` (needs a DesignWare license) |

**Instantiating an IP**
```verilog
module SignedMultiplier (a, b, product);
  input  [7:0]  a, b;
  output [15:0] product;
  DW02_mult #(8, 8) U1 (.A(a), .B(b), .TC(1'b1), .PRODUCT(product));   // TC=1: two's complement
  //synopsys dc_script_begin
  //set_implementation csa U1        // pick an architecture from the datasheet
  //synopsys dc_script_end
endmodule
```
- RTL simulation needs the behavioral model: `` `include "/usr/synthesis/dw/sim_ver/DW02_mult.v" `` or `-incdir .../dw/sim_ver/`.
- Wrap simulation-only code in `//synopsys translate_off` … `//synopsys translate_on`.
- Manual: `evince /usr/cad/synopsys/synthesis/cur/dw/doc/manuals/dwbb_userguide.pdf &`.

**Floating-point IPs used in Lab04** (IEEE-754 single: `sig_width = 23`, `exp_width = 8`, `ieee_compliance = 0`)
| IP | Function |
|---|---|
| `DW_fp_add` / `DW_fp_sub` | a ± b (with rounding mode `rnd`) |
| `DW_fp_mult` | a × b |
| `DW_fp_div` | a / b (largest, slowest) |
| `DW_fp_recip` | 1 / a |
| `DW_fp_exp` | eᵃ |
| `DW_fp_cmp` | compare, gives max / min |
| `DW_fp_sum3`, `DW_fp_dp3` | 3-input sum, 3-term dot product |
- Never name your own signals `DW_fp…` (forbidden in Lab04).
