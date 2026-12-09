# Week 11 – LLM-Assisted Testbenches, FPGA Job Market, Course Wrap-up

> **Context.** Two short slide decks this week (blank WEB versions only, no filled-out handwriting yet).
> 1. **Writing and Checking LLM-Assisted Testbenches** – a mini-lecture plus a 60-min in-class workshop. The worked workshop (case table, full testbench, fault runs) is in [[Week 11_ICTE LLM Testbench]].
> 2. **Job Market (FPGA + Embedded)** and a **wrap-up** of the whole course.

---

## 1. Plan for the testbench session
- **Mini-lecture + live demo (15 min):** compare a waveform-only bench and a self-checking bench on the same FSM; predict which one catches a deliberately wrong transition.
- **How to use an LLM:** first use the **spec** to predict the output and **which clock edge** to check; then ask an LLM (or a teammate) to **critique the plan** before any code is written.
- **Workshop (60 min):** 30 min write a testbench for a small pipeline (`rotate_pipe`), 30 min review another team's bench against the clean design and **three faulty versions**.

## 2. What does a passing test establish?
**Q:** The testbench compiles and the log says "PASS". Which statements are true?

| Statement | True? |
|---|---|
| The design satisfies every requirement. | ❌ Only the requirements that were actually checked. |
| The checks that ran reported no mismatches. | ✅ This is **all** a PASS proves. |
| The design will behave correctly on the FPGA. | ❌ Simulation ≠ hardware (timing, I/O, synthesis differences). |
| We first need to know which checks actually ran. | ✅ |

**Evidence to ask for:** the case table (what was driven), the list of checks and the edge each one samples, the simulator transcript with the number of checks, and proof that the bench **fails** on a known-bad design.

## 3. What a self-checking testbench does
1. **Drive** the DUT (device under test) with **named** cases.
2. **Predict** expected values *and timing* from the **spec** (not from the RTL).
3. **Check** outputs and report **expected vs actual** (use `!==` so X/Z also fail).
4. **Bound** the run with a **timeout**, and keep the transcript.

## 4. Repair the testbench prompt
Bad prompt: *"Write a thorough testbench for this FSM."*
- Details the model would have to **guess**: port names and widths, reset polarity (active high/low, sync/async), which clock edge to drive and sample, latency, what "correct" means for each case.
- Better prompt: give the **exact ports, reset rule and sampling rule**, plus the requirements (R1…R4).
- Ask for a **case table first**, approve it, then ask for code.
- Require a **named failure message** (expected vs actual) and **real run evidence** (paste the transcript; don't trust "this should pass").

## 5. Two testbenches for one FSM (demo)
Spec: in state S2, input 0 should **stay in S2**. Fault: the RTL goes back to S1.

| | Bench A – waveform only | Bench B – self-checking |
|---|---|---|
| Code | `$dumpvars(0, fsm_wv_tb);` apply timed inputs, `$finish;` | `if (dut.ps !== exp_state \|\| out !== exp_out) $fatal(1);` |
| Clean RTL | Runs, no verdict | Reaches its PASS message |
| Fault RTL | `$finish at 150 ns`. **No automated comparison** → nobody notices | **FAIL at 50 ns**: state 00, expected 01 |

- A waveform bench never fails by itself; it only works if a human reads the waves carefully.
- Probing the internal state (`dut.ps`) catches the fault early. A **port-level** check only catches it if the input sequence makes the **outputs** of the two states differ.

## 6. Review an RD53B testbench
```systemverilog
ready = 1;
// Other stimulus omitted.
wait (dout_eos == 1'b1);
// More cycles, then disable.
wait (busy == 1'b0);
$display("Simulation complete. Event stream finished successfully.");
```
**Q1. What does the completion message establish about payload and stream length?**
Nothing. It only says the end-of-stream and idle events happened. No data value or word count was compared.

**Q2. What if the expected end-of-stream or idle event never arrives?**
`wait` blocks forever → the simulation hangs (or runs to the tool's limit) with **no error message**. Add a timeout.

**Q3. One checker for the data and one for a stall:**
- Data: a scoreboard. Push the expected words into a queue when they are sent; on every `dout_valid`, pop and compare `dout !== expected` → `$fatal`. At the end, check the count and that the queue is empty.
- Stall: a watchdog. Count cycles since the last `dout_valid` (or since `ready`); if it exceeds a bound → `$fatal(1, "STALL: no output for N cycles")`. Also wrap each `wait` in a `fork … join_any` with a timeout.

## 7. From RD53B to the classroom DUT
- RD53B (a pixel-detector readout chip) rotates data **right**; the low bit wraps to the top.
- `valid` is delayed **together** with the data, so test them together.
- The classroom DUT `rotate_pipe` keeps rotation, valid, and reset flush.

**Q: Draw the path of input bit 0 for a right rotation of one.**
Every bit moves one place right; b0 wraps to bit 7: `out = {b0, b7, b6, b5, b4, b3, b2, b1}`.

![EEP535_W11_rotate_right|650](HW/Picture/EEP535_W11_rotate_right.png)

General rule: **out[j] = in[(j + shift) mod 8]**. Rotate right by s = rotate left by 8 − s. In RTL: `{d, d} >> s`, keep the low 8 bits (`doubled[shift +: 8]`).

## 8. Put the check on the intended edge
**An item accepted at edge E appears after edge E+1.**

| Before E | Rising edge E | Rising edge E+1 |
|---|---|---|
| Drive `valid`, payload and `shift` at the **falling** edge | The DUT **accepts** the new item | After updates settle (`#1`), **check** the new item's valid bit and payload |

![EEP535_W11_check_edge|650](HW/Picture/EEP535_W11_check_edge.png)

- Driving at the falling edge means inputs are stable at the rising edge → no race between TB and DUT.
- **Check `valid` on every edge, even during bubbles** (gaps). **Score data only when `valid` is expected to be 1** (data is unspecified otherwise).

## 9. Workshop exercises
- **Exercise 1 – Write a testbench (30 min, teams of 2–3)**
  - 0–6 min: derive expected values and edges from R1–R4.
  - 6–12 min: critique the plan with an LLM or a teammate.
  - 12–24 min: write the checker, compile, and run the baseline.
  - 24–30 min: exchange the bench, case table and simulator transcript.
- **Exercise 2 – Review another bench (30 min)**
  - 30–35 min: reproduce the baseline with the peer bench.
  - 35–47 min: run the three fault variants; record the first mismatch or missing case.
  - 47–54 min: give one strength and one improvement.
  - 54–60 min: return feedback; revise and rerun if time permits.
- In the feedback, report the **stimulus, observation edge, and expected result**.
- Full worked solution → [[Week 11_ICTE LLM Testbench]].

---

## 10. Job market (FPGA + embedded)

**Why FPGAs matter**
- Used in high-performance computing, custom hardware, signal processing, AI/ML, and communication systems.
- Demand is growing with 5G, IoT, and autonomous vehicles.

**Typical roles:** Digital Design Engineer, FPGA/RTL Design Engineer, Verification Engineer, Hardware Design Engineer, Embedded FPGA/Systems Engineer, ASIC Front-End Engineer (RTL + verification), Systems Architecture Intern.

**Companies:** NVIDIA, AMD/Xilinx, Intel PSG / Altera, Qualcomm, Apple Silicon, Google, Tesla, Amazon Devices/Lab126, SpaceX, Broadcom, Lattice, Siemens (Mentor), Microchip.

**Fundamentals (non-negotiable)** – each one maps to a week of this course:

| Topic | Where in these notes |
|---|---|
| Combinational vs sequential logic | Week 1–4 |
| Blocking (`=`) vs non-blocking (`<=`) | Week 5 §2 |
| FSM design (Mealy / Moore) | Week 4, 5, 7 |
| Synthesizable SystemVerilog | Week 2, 3, 5 |
| Flip-flops, latches, clocking | Week 4, 5 |
| Setup / hold timing and critical path | Week 5 |
| Synchronous design style | Week 5 |

**What companies test for (common interview topics)**
- FIFO design (full/empty logic) → Week 8
- Two-flop synchronizer for CDC (clock-domain crossing) → Week 5
- Memory inference (block-RAM templates) → Week 8, Lab 3
- Ready/valid handshakes
- Multi-cycle and false paths
- Pipelining for timing closure
- Register duplication / retiming
- Simple protocols: UART, SPI, AXI-lite

**What companies care about most**
1. Strong RTL fundamentals: clean, synthesizable code, no unintended latches.
2. Understanding hardware timing: constraints, delays, **slack**.
3. Translating algorithms to hardware: loops, decisions and data movement → **datapath + control** (Week 7, 10).
4. Debugging mindset: timing reports, simulation mismatches, waveform reading.
5. Communication: explaining design trade-offs, not just answers.
6. Willingness to learn tools: Vivado, Quartus, ModelSim, Synopsys VCS, SpyGlass, Verdi.

**How to prepare**
- Re-learn the fundamentals: FSMs, timing, memory structures, CDC.
- **Practice writing SystemVerilog by hand** – interviews rarely let you run code.
- Review timing diagrams and STA (static timing analysis) reports: slack, path delay, critical path.
- Study common patterns: FIFO, synchronizers, pipelined datapaths.
- Practice explaining designs out loud.

**How to stand out**
- Turn software-like logic into hardware.
- Be comfortable reading waveforms and debugging mismatches.
- Show you understand trade-offs: **area, latency, throughput**.
- Mention FPGA / Quartus / Vivado / hardware-lab experience.
- Know basic protocols (UART, SPI, AXI-lite).
- Show interest in low-level systems, not just coding.

**Behavioral expectations:** ask clarifying questions first, structured problem solving, explain your thought process, **admit uncertainty instead of guessing**, discuss a course project in detail, curiosity about hardware.

**Common interview mistakes**
- Mixing blocking and non-blocking assignments incorrectly.
- Forgetting reset behavior in FSMs.
- Accidental combinational loops.
- Confusing latches with flip-flops.
- Ignoring timing when writing RTL.
- Not explaining trade-offs.
- Treating hardware like software.

**Tips:** networking (DAC, FPGA conferences, IEEE / ACM); a **portfolio** of FPGA projects on GitHub with designs, simulations and results; keep learning (AI accelerators, DSP).

---

## 11. Course wrap-up

| Topic | Key idea |
|---|---|
| Combinational logic, K-maps | Boolean algebra, SOP/POS, minimization (Week 1–3) |
| Sequential logic, timing | Latches, flip-flops, setup/hold, metastability (Week 4–5) |
| Finite state machines | Mealy vs Moore, state tables, ASM charts (Week 4, 7) |
| Routing elements | MUX, encoder, decoder (Week 6) |
| Computational blocks | Adders, registers, shift registers, counters, RAM (Week 5–8) |
| Verilog | Structural, `always_comb` / `always_ff`, testbenches (all weeks) |

**Multiplexers** do two jobs in an FPGA:
- **Logic:** a LUT is a MUX with the truth table on its data inputs → any function.
- **Routing:** select between many simultaneous computations.

**Flip-flops** do three jobs:
- **Store** information: registers, shift registers, counters, FSM state, RAM cells.
- **Synchronize** the system: a delay element that "holds up" information until the next clock edge.
- **Deal with metastability**: the 2-FF synchronizer for asynchronous inputs.
