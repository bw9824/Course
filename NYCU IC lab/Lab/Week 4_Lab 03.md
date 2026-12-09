# Week 4 – Lab 03: AXI-SPI DataBridge

> **Context.** The verification lab. You write the **PATTERN** and a **pseudo SD card** model (60 %), then a small **BRIDGE** design (40 %) that copies one 64-bit word between a DRAM (AXI4-Lite) and an SD card (simplified SPI). There's **no performance score**, but the TAs run 34 deliberately broken designs against your PATTERN and pseudo_SD, and it must catch each one with exactly the right FAIL message.
> Sources: 2023 Fall Lab03 exercise spec + TA note (Ting-Yu Chang). Same lab in 2024 Spring; 2024 Fall used Tetris + PATTERN; 2025 Fall used a DRAM controller with full AXI4 (~27 % 1de pass rate).

---

## 1. The assignment

![NYCU_ICLAB_Lab03_system|800](../HW/Picture/NYCU_ICLAB_Lab03_system.png)

### 1.1 Files and grading
| You write | Graded by |
|---|---|
| `PATTERN.v` + `pseudo_SD.v` (60 %) | TA's encrypted correct / incorrect BRIDGEs |
| `BRIDGE.v` (40 %) | TA's PATTERN + pseudo_SD |
| — | No performance ranking; 2nd demo × 0.7 |

### 1.2 Input.txt
```
2            ← number of patterns
0 11 22      ← direction 0: DRAM[11] → SD[22]
1 33 44      ← direction 1: SD[44] → DRAM[33]
```
- DRAM address 0–8191, SD address 0–65535, every address holds **64 bits**. Initial contents: `DRAM_init.dat`, `SD_init.dat` (`$readmemh`).
- The PATTERN must compute the golden answer itself (no golden file), and dump `DRAM_final.dat` / `SD_final.dat` with `$writememh` at the end.
- Hierarchical access: `u_DRAM.DRAM[addr]`, `u_SD.SD[addr]`.

### 1.3 BRIDGE I/O
| Signal | Dir | Width | Meaning |
|---|---|---|---|
| `in_valid` | in | 1 | 1 cycle per pattern |
| `direction` | in | 1 | 0 DRAM → SD, 1 SD → DRAM |
| `addr_dram`, `addr_sd` | in | 13, 16 | Addresses (0 when not valid) |
| `out_valid` | out | 1 | High for exactly **8 cycles** |
| `out_data` | out | 8 | The 64-bit word, MSB byte first |
| AXI4-Lite, SPI ports | — | — | To pseudo_DRAM / pseudo_SD |
- Clock 40 ns (shared by all three). Async active-low reset given once. Latency ≤ 10,000 cycles. Next pattern 2–4 cycles after `out_valid` ↓.

## 2. AXI4-Lite (pseudo_DRAM)
AXI4-Lite = AXI4 **without bursts**: one address, one data beat.

![NYCU_ICLAB_Lab03_axi|800](../HW/Picture/NYCU_ICLAB_Lab03_axi.png)

**Handshake rule:** a transfer happens on the clock edge where **VALID and READY are both 1**. VALID must not depend on READY; READY may wait for VALID.

| Spec checked by pseudo_DRAM | Read | Write |
|---|---|---|
| Address READY within 1–50 cycles of VALID | AR | AW |
| VALID + ADDR stable until READY | ✔ | ✔ |
| Address legal (0–8191), reset to 0 when VALID = 0 | ✔ | ✔ |
| Data channel completes within 1–100 cycles | R | W |
| DATA stable until READY; reset when VALID = 0 | R | W |
| Response | — | B_VALID within 1–100 cycles; `B_RESP = OKAY (2'b00)`; master's B_READY must be up early |

## 3. Simplified SPI to the SD card (you write pseudo_SD)

![NYCU_ICLAB_Lab03_spi|800](../HW/Picture/NYCU_ICLAB_Lab03_spi.png)

| Spec your pseudo_SD must check | |
|---|---|
| SD-1 | Command format correct (`01` + CMD17/CMD24 + arg + CRC7 + `1`) |
| SD-2 | Address in 0–65535 |
| SD-3 | CRC-7 correct |
| SD-4 | CRC-16-CCITT correct |
| SD-5 | Every gap is a whole number of 8-cycle **units** (10 cycles = 1.25 units ✗) |

**CRC functions** (bit-serial; checked: CMD0 with argument 0 gives CRC-7 `0x4A` → byte `0x95`, and CRC-16 of "123456789" is `0x31C3`):
```verilog
function [6:0] CRC7;                 // poly x^7 + x^3 + 1
  input [39:0] data;                 // {2'b01, cmd[5:0], arg[31:0]}
  reg [6:0] c; reg fb; integer i;
  begin
    c = 7'd0;
    for (i = 39; i >= 0; i = i - 1) begin
      fb = c[6] ^ data[i];
      c  = {c[5:0], 1'b0};
      if (fb) c = c ^ 7'h09;
    end
    CRC7 = c;
  end
endfunction

function [15:0] CRC16_CCITT;         // poly x^16 + x^12 + x^5 + 1, init 0
  input [63:0] data;
  reg [15:0] c; reg fb; integer i;
  begin
    c = 16'd0;
    for (i = 63; i >= 0; i = i - 1) begin
      fb = c[15] ^ data[i];
      c  = {c[14:0], 1'b0};
      if (fb) c = c ^ 16'h1021;
    end
    CRC16_CCITT = c;
  end
endfunction
```

## 4. PATTERN checks (each must print its exact keyword)
| Spec | Check | Keyword |
|---|---|---|
| MAIN-1 | All outputs reset (MOSI = 1) 100 ns after `rst_n` ↓ | `SPEC MAIN-1 FAIL` |
| MAIN-2 | `out_data` = 0 while `out_valid` = 0 | `SPEC MAIN-2 FAIL` |
| MAIN-3 | Latency ≤ 10,000 cycles | `SPEC MAIN-3 FAIL` |
| MAIN-4 | `out_valid` high for exactly 8 cycles | `SPEC MAIN-4 FAIL` |
| MAIN-5 | `out_data` correct | `SPEC MAIN-5 FAIL` |
| MAIN-6 | DRAM and SD contents correct when `out_valid` is high | `SPEC MAIN-6 FAIL` |
| SD-1…5 | (in pseudo_SD) | `SPEC SD-n FAIL` |
- Run every broken design: `./01_run_vcs_rtl SPEC_MAIN_1_1` … or `./07_check_pattern` for all; `./08_check_design` for your BRIDGE.
- Print **only one** keyword per run. Don't keep simulating after the first failure, or a second check may fire.

## 5. BRIDGE design
| Direction | Sequence |
|---|---|
| 0: DRAM → SD | AXI read (AR, R) → SPI write (CMD24, wait resp, 0xFE + data + CRC16, wait data-response, wait busy) → output 8 bytes |
| 1: SD → DRAM | SPI read (CMD17, wait resp, wait 0xFE, shift in 64 bits + CRC) → AXI write (AW, W, B) → output 8 bytes |
- One FSM, one 64-bit shift register for SPI, one counter for bit positions.
- Pseudo_DRAM checks AXI rules on **your** BRIDGE, so keep VALID/ADDR/DATA stable until READY and zero them otherwise.

## 6. Takeaways
- A good PATTERN = golden model + every spec rule as an `always` checker + exact error keywords.
- Protocol models (pseudo_SD) are verification code too: they must **check** the master, not just answer it.
- AXI basics (VALID/READY, 5 channels) come back in the Midterm Project (full AXI4 with bursts) and Lab09.
