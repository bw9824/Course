# Week 11 – Lab 09: Tea House (SystemVerilog design + AXI-Lite bridge)

> **Context.** First SystemVerilog design lab. `BEV.sv` is a beverage-shop controller that reads and writes 64-bit ingredient boxes in DRAM through your own `Bridge.sv` (AXI4-Lite master). Lab10 then writes a **SystemVerilog testbench + coverage** for the same system, so a clean Lab09 saves time later. Lab09/10/11 form one series each semester.
> Source: 2023 Fall Lab09 spec; past students' notes.

---

## 1. System

![NYCU_ICLAB_Lab09_tea|900](../HW/Picture/NYCU_ICLAB_Lab09_tea.png)

| Action (`D.d_act`) | Inputs, in order | Result |
|---|---|---|
| **Make Drink** (0) | type → size → today's date → box no. | Read box; check date, then stock; on success deduct and write back |
| **Supply** (1) | expire date → box no. → 4 × amount (BT, GT, milk, PJ) | Add (saturate at 4095), replace the expire date, write back |
| **Check Valid Date** (2) | today's date → box no. | Read box, compare dates |

| Error (`err_msg`) | When | `complete` |
|---|---|---|
| `No_Err` 2'b00 | Success | 1 |
| `No_Exp` 2'b01 | today > expire date (checked **before** stock) | 0 |
| `No_Ing` 2'b10 | Some ingredient < required | 0 |
| `Ing_OF` 2'b11 | Supply overflow (the box **is still updated**, clamped to 4095) | 0 |
- A failed Make Drink doesn't change the DRAM; a failed Supply does.
- Need per ingredient = volume × ratio / (sum of ratios). For example, milk tea L: 960 × 3/4 = 720 black tea + 240 milk. All volumes divide exactly.
- Dates: compare `{month, day}` as one number. The real calendar is used, February has 28 days.

## 2. Handshake rules
| Rule | Detail |
|---|---|
| Inputs | 6 valid signals (`sel_action_valid`, `type_valid`, `size_valid`, `date_valid`, `box_no_valid`, `box_sup_valid` ×4) + shared `D[71:0]`, never overlapping; 1–4 idle cycles between them |
| Output | `out_valid` exactly 1 cycle, only after all inputs, never overlapping input valids |
| BEV ↔ Bridge | `C_in_valid` 1 cycle, not again before `C_out_valid`; `C_r_wb` 1 = read, 0 = write |
| DRAM | R/W/B latencies 1–100 in demo, so design to handshakes, not counts |
| Reset | Async, all outputs of BEV and Bridge = 0 |
| Limits | Clock ≤ 15 ns; latency < 1000 cycles per operation; area (Bridge + BEV) < 70,000; no DesignWare, no SRAM, no latch |
| Grading | 70 % function + 30 % performance = **(Bridge area + BEV area) × latency × cycle time** |

## 3. Design tips
- **Start the DRAM read as soon as `box_no` arrives.** The remaining inputs (Supply's four amounts) arrive while the read is in flight.
- Use the packed structs / unions from `Usertype_BEV.sv` (don't modify TA types; you may add your own) to slice the 64-bit box instead of hand-written bit ranges.
- Write `typedef enum` FSM states. Make Drink and Supply both end in "write back if needed → out_valid".
- Supply's write back goes out **before** `out_valid`: wait for the B channel (`B_VALID`) first.
- Bridge.sv is a small FSM (IDLE → AR → R → IDLE, or IDLE → AW+W → B → IDLE). Reuse Lab03's AXI knowledge.
- Narrow arithmetic (12-bit add + saturate, shift-add for the ratios) keeps area small; most latency is the DRAM, which you can't change, so area usually dominates.

## 4. Takeaways
- SystemVerilog types make a 64-bit packed record readable and safe.
- Design to the handshake, not to a fixed latency.
- Check error priority carefully: "date before stock" is the classic failing case.
