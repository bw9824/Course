# Week 13 – Lab 11: Formal Bug Hunt with ABVIP + Scoreboard (bonus)

> **Context.** A short bonus lab. The TA gives a customized-I/O-to-AXI4-Lite `bridge.sv` with **4 inserted hardware bugs**. Use JasperGold (ABVIP for the AXI side, scoreboard and your own SVA for the C_* side) to find them, then answer the Quick Test (PDF on E3). No Verilog submission, no second demo.
> Source: 2023 Fall Lab11 *Formal Verification* exercise.

---

## 1. Environment

![NYCU_ICLAB_Lab11_formal|900](../HW/Picture/NYCU_ICLAB_Lab11_formal.png)

| File | Role |
|---|---|
| `00_TESTBED/Usertype_PKG.sv`, `INF.sv` | TA types and interface |
| `01_RTL/bridge.sv` | Design under verification (4 bugs) |
| `02_JG/top.sv` | DUV + ABVIP + scoreboard + **blanks you fill in** |
| `02_JG/run.tcl`, `run_jg`, `jg.f` | JasperGold script |
- Run: `cd 02_JG; source license.sh; ./run_jg`.

| C_* signal | Width | Meaning |
|---|---|---|
| `C_addr` | 7 | Address (the bridge converts it) |
| `C_data_w` / `C_data_r` | 32 | Write data / returned read data |
| `C_in_valid` | 1 | Request |
| `C_r_wb` | 1 | 1 = read, 0 = write |
| `C_out_valid` | 1 | Response ready |

## 2. What you fill in
| Blank | Idea |
|---|---|
| Scoreboard port connection | Connect `inf.AW_ADDR` as the scoreboard's output side, to check that the address is converted correctly and not lost |
| Data-integrity assertion, method 1 (glue logic) | Register `C_data_w` when `C_in_valid && !C_r_wb`; assert `W_DATA` equals it when `W_VALID && W_READY` |
| Data-integrity assertion, method 2 (nondeterministic constant) | `wire [31:0] DVAL; assume property ($stable(DVAL));` then `C_in_valid && !C_r_wb && C_data_w == DVAL \|-> ##[1:$] W_VALID && W_DATA == DVAL` |

## 3. Debug loop
1. `prove -all`. The AXI ABVIP assertions should be proven first; protocol bugs show up there.
2. Double-click each failing property (CEX) → waveform → walk back from the failing cycle to the bridge logic.
3. Check your **assumes** whenever something looks impossible: a wrong assume can hide or fake a bug.
4. Write down each of the 4 bugs (signal, cycle, cause) for the Quick Test.

## 4. Takeaways
- Simulation shows that the tests you wrote pass; formal shows that **no** input sequence breaks the property.
- Protocol checking = buy it (ABVIP). Data checking = scoreboard or a nondeterministic constant.
- The same bridge idea appears in Lab03 (AXI) and Lab09 (Tea House); here you verify it instead of designing it.
