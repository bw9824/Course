# Week 8 – Lab 4 (Final Project): ECC Memory System on the DE1-SoC

> **Context.** Lab 4 is the course's final project. It brings together almost everything from Weeks 1–8. You use **combinational logic** (encoder/decoder = XOR trees, muxes), **sequential logic** (registers, counters), **FSMs** (Week 4–6), **control/datapath (ASMD) split** (Week 6–7, the same structure as Lab 3's binary search) and **memory** (Week 8). You pick a project (or propose your own, "Venture Capitalist"), build it, simulate it in ModelSim and demo it on the board.
>
> My project is a custom one, approved by Prof. Sep: a **SECDED ECC memory** (Single-Error-Correct, Double-Error-Detect). It is the same idea used in SSD controllers and server DRAM. Line-by-line code walkthrough: `UW EEP 535A/HW/Final Project.md`.

---

## 1. The assignment (the "question")

### 1.1 Rules

| Item | Requirement |
|---|---|
| Clock | **Single-clock policy**: everything runs from `CLOCK_50`. Slow events come from enable pulses or counters, never from a divided clock driving `always_ff` |
| Project | Pick a listed project (Array Sorting, Frogger, Flappy Bird, Snake, Connect-4) or a custom "Venture Capitalist" project with **written approval** from the Professor first |
| Bonus | Early demo bonus (by 12/12), up to 20 bonus points for extra features |
| Check-off | A TA checks off ModelSim simulation and the board demo |

### 1.2 Minimum technical requirements

| Area | Requirement |
|---|---|
| Modules | ≥ 3 modules with clear hierarchy (control vs datapath) |
| FSM | ≥ 3 states that drive the system |
| Memory | RAM / register storage with ≥ 16 elements, used for actual work (movement, comparison, update…) |
| Inputs | ≥ 4 inputs from KEY and SW, driving deterministic state changes |
| Outputs | ≥ 2 output interfaces (LEDR, HEX, LED matrix) reflecting state or results |
| Verification | ModelSim **and** the physical FPGA; repeatable on hardware |
| Timing | Real-time systems: 5–25 Hz frame rate; algorithmic systems finish within 1 s at 50 MHz. Timing comes from **hardware counters**, not wait loops |
| Documentation | Report with block diagram, I/O mapping, user instructions; commented code; testbenches |

**How my design meets them:** 12 modules · a 6-state FSM · 16 × 13-bit memory · 4 KEYs + 10 SWs · HEX0–5 + LEDR0–9 · each module plus the full system is verified in ModelSim, then on the board · the scrubber runs at 4 words/s from a counter (`enable_gen`).

---

## 2. Background: what ECC does

Memory cells can flip (radiation, wear, noise). **ECC** stores extra **check bits** with each data word, so on a read the hardware can:

| Case | Name | What the hardware does |
|---|---|---|
| 0 bits wrong | — | Returns the data as stored |
| 1 bit wrong | **CE** (Correctable Error) | Finds the bit and flips it back |
| 2 bits wrong | **UE** (Uncorrectable Error) | Detects it and flags it; does not output wrong data |

A **scrubber** walks through memory in the background, reads each word and writes back the corrected version. Single-bit errors then get fixed before a second error can hit the same word and turn it into a UE.

---

## 3. The code: Hamming (13,8) + overall parity

8 data bits + 4 Hamming check bits (positions 1, 2, 4, 8 = powers of two) + 1 overall parity bit p0 = **13-bit codeword**.

![EEP535_Lab4_codeword|700](../HW/Picture/EEP535_Lab4_codeword.png)

| Position | 12 | 11 | 10 | 9 | 8 | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Content | d7 | d6 | d5 | d4 | **p8** | d3 | d2 | d1 | **p4** | d0 | **p2** | **p1** | **p0** |

- **pk covers every position whose binary number has bit k set.** For example, p1 covers 3, 5, 7, 9, 11 (binary xxx1).
- **Encoder**: p1 = d0⊕d1⊕d3⊕d4⊕d6, p2 = d0⊕d2⊕d3⊕d5⊕d6, p4 = d1⊕d2⊕d3⊕d7, p8 = d4⊕d5⊕d6⊕d7, p0 = XOR of all other 12 bits.
- **Decoder**: re-check each group → 4-bit **syndrome** = the position of the wrong bit, in binary. `overall` = XOR of all 13 bits (1 = an odd number of flips).

| Syndrome | Overall | Meaning | Action |
|---|---|---|---|
| 0 | 0 | No error | — |
| 0 | 1 | p0 itself flipped | CE, flip bit 0 |
| 1–12 | 1 | One bit flipped | CE, flip bit `syndrome` |
| 13–15 | 1 | Impossible for one flip | UE |
| ≠ 0 | 0 | Two bits flipped | UE |

**Worked example (A5 = 1010 0101):** p1 = 1, p2 = 1, p4 = 0, p8 = 0, p0 = 0 → codeword = **0x144E**. Flip bit 5 (d1) → the stored data reads A7. Syndrome = 0101 = 5 and overall = 1, so it is a CE at position 5 and the corrected data is A5 again.

---

## 4. Architecture

![EEP535_Lab4_block|750](../HW/Picture/EEP535_Lab4_block.png)

| Module | Type | Job |
|---|---|---|
| `synchronizer` | seq | 2-FF synchronizer for KEY/SW (Week 3 metastability) |
| `userInput` | FSM | Turns a held key into a 1-clock pulse (Lab 2) |
| `enable_gen` | counter | 1-clock `scrub_tick` every `SCRUB_DIV` clocks (12.5 M → 4 Hz) |
| `ecc_encoder` | comb | 8 → 13 bits |
| `fault_injector` | comb | XOR one chosen bit (0–12) to model a fault |
| `ecc_decoder` | comb | Syndrome, CE/UE, corrected data |
| `ecc_mem` | RAM | 16 × 13, synchronous write, one port |
| `ecc_control` | FSM | 6 states; arbitrates user vs scrubber |
| `ecc_datapath` | regs + mem | Address muxes, `cw_reg`, result registers, counters |
| `ecc_core` | wiring | control + datapath (same pattern as Lab 3 `binarySearch`) |
| `seg7` | comb | Hex → 7-segment |
| `DE1_SoC` | top | I/O mapping and display modes |

**Control ↔ datapath interface** (the ASMD idea from Week 7): control sends `do_write, do_inject, ld_cw, check, do_fix, by_scrub, clr_count` **down**. Datapath sends one status bit, `ce_now`, **up**.

---

## 5. Control FSM (ecc_control)

![EEP535_Lab4_control_fsm|800](../HW/Picture/EEP535_Lab4_control_fsm.png)

| State | Datapath action this clock | Next |
|---|---|---|
| IDLE | wait | user request: SW[9:8] = 00 → WRITE, 01 → INJECT, 10 → READ_MEM, 11 → stay (pulse `clr_count`)<br>else scrub due & scrub on → READ_MEM (for the scrubber) |
| WRITE | write `encode(SW[7:0])` to the selected word | IDLE |
| INJECT | write the codeword with bit SW[3:0] flipped | IDLE |
| READ_MEM | latch memory output into `cw_reg` | CHECK |
| CHECK | decode `cw_reg`; for a user read, save the results and count CE/UE | scrubber & CE → FIX, else IDLE |
| FIX | write the corrected codeword back, `fix_count++` | IDLE |

Design points:
- **Arbitration: the person wins.** `start_scrub = IDLE & ~user_req & scrub_on & scrub_due`. A KEY0 press that arrives while the FSM is busy is remembered in `pending`, and a scrub tick in `scrub_due`, because each pulse lasts only one clock.
- **Read takes two states** (READ_MEM then CHECK). The decoder then reads from a register, which splits the long memory → decoder → result path and helps timing.
- **Only the scrubber writes back.** A user read shows the corrected data but leaves the error in memory, so in the demo you can watch the scrubber repair it later.
- Outputs are Moore (`do_write = (ps == WRITE)` …), except `clr_count`, which is a Mealy pulse from IDLE.

The KEY → pulse FSM (`userInput`) used for KEY0/1/2:

![EEP535_Lab4_userInput_fsm|550](../HW/Picture/EEP535_Lab4_userInput_fsm.png)

---

## 6. Board I/O mapping

| Input | Function |
|---|---|
| SW[9:8] | Mode: 00 WRITE, 01 INJECT, 10 READ, 11 STATS |
| SW[7:0] | Data to write (mode 00); SW[3:0] = bit to flip (mode 01) and word number for KEY1 |
| KEY0 | Execute the selected mode (one pulse per press) |
| KEY1 | Load SW[3:0] as the current word (0–15) |
| KEY2 | Scrubber on/off |
| KEY3 | Reset (memory, counters, scrubber off, word 0) |

| Mode | HEX5 | HEX4 | HEX3 | HEX2 | HEX1 | HEX0 |
|---|---|---|---|---|---|---|
| 00 WRITE | word | "5" = scrub on | stored data hi | stored data lo | SW[7:4] | SW[3:0] |
| 01 INJECT | word | bit to flip | cw[12] | cw[11:8] | cw[7:4] | cw[3:0] |
| 10 READ | word | "5" = scrub on | syndrome | error pos (CE only) | corrected hi (off on UE) | corrected lo (off on UE) |
| 11 STATS | CE count hi | CE lo | UE hi | UE lo | fix hi | fix lo |

LEDR9 = last read was a UE, LEDR8 = CE. LEDR7–0 = the **raw** stored data (not corrected). In mode 11 they show scrubber on + the next scrub address instead.

> **Key idea for the demo:** LEDR7–0 shows what is *really* in memory (wrong, e.g. A7), and HEX1–0 in READ mode shows what ECC *returns* (right, A5).

---

## 7. Verification

| Testbench | What it checks |
|---|---|
| `ecc_encoder` | Known vectors (e.g. A5 → 0x144E) |
| `ecc_decoder` | **Exhaustive**: all 256 data values × no error / every single flip / every double flip |
| `ecc_control` | Every transition, user-over-scrubber arbitration, `pending` |
| `ecc_datapath`, `ecc_mem` | Write/read/inject/fix and the counters |
| `ecc_core` | Randomized end-to-end: random writes, injects and reads compared against a model |
| `DE1_SoC` | Whole chain from KEY/SW to HEX/LEDR, with `SCRUB_DIV = 20` so the scrubber is visible in a short simulation |

![EEP535_Lab4_wave_core|800](../HW/Picture/EEP535_Lab4_wave_core.png)
![EEP535_Lab4_wave_de1|800](../HW/Picture/EEP535_Lab4_wave_de1.png)

**Quartus results:** 312 ALMs, 348 registers. Setup slack **+12.808 ns** and hold slack **+0.373 ns** at 50 MHz, so timing is met with margin.

---

## 8. Demo procedure

![EEP535_Lab4_demo_flow|750](../HW/Picture/EEP535_Lab4_demo_flow.png)

| # | Action | Expected result |
|---|---|---|
| 1 | KEY3 (reset) | All words 0; HEX4 off (scrubber off) |
| 2 | SW[3:0] = 0011, KEY1 | HEX5 = 3 (current word) |
| 3 | SW[9:8] = 00, SW[7:0] = A5, KEY0 | HEX3–2 changes to A5; LEDR7–0 = 1010 0101 |
| 4 | SW[9:8] = 01, SW[3:0] = 0101, KEY0 | HEX3–0 changes 144E → 146E; LEDR shows A7 (error stored) |
| 5 | SW[9:8] = 10, KEY0 | HEX3 = 5 (syndrome), HEX2 = 5 (position), HEX1–0 = A5, **LEDR8 on (CE)** |
| 6 | Mode 01, flip one more bit (e.g. 9), KEY0; mode 10, KEY0 | **LEDR9 on (UE)**, HEX1–0 blank |
| 7 | Rewrite A5, inject one flip, KEY2 (scrubber on), wait ≈ 4 s | Scrubber fixes the word: STATS mode shows fix count +1; LEDR7–0 back to A5 |
| 8 | Mode 11 | HEX = CE / UE / fix counters; KEY0 clears them |

**Max flip bit:** bit numbers are 0–12 (13-bit codeword). SW[3:0] = 13–15 points to no bit, so nothing is flipped.

---

## 9. Takeaways

- ECC = XOR trees (Week 2 combinational logic) + memory (Week 8) + an FSM (Week 4–6). Nothing exotic.
- Control/datapath split: the FSM only sequences; all data lives in the datapath. Just one status bit (`ce_now`) goes back up.
- Short pulses (button, timer) must be **latched** (`pending`, `scrub_due`) if the FSM might be busy when they arrive.
- Register the long combinational path (memory → decoder) to meet timing.
- Single clock + enable pulses, never a slow derived clock.
