## Final Project: 16-bit Single-Core CPU (RTL → SRAM → APR)

> **Context.** The capstone: a MIPS-like 16-bit CPU with 16 registers that fetches instructions and data from two AXI4 DRAMs, must use SRAM, and goes through synthesis **and APR**. Score = (total cycles × clock)² × core area, with DRAM latency 100–1000 cycles in the performance pattern, so **memory latency is the whole game**.
> Source: 2023 Fall Final Project spec, APR flow and check list; past students' notes (cache-based designs).

---

## Q1. What must the CPU execute?

![NYCU_ICLAB_FP_cpu|900](Picture/NYCU_ICLAB_FP_cpu.png)

**Ans.**
| Instr | Encoding | Semantics |
|---|---|---|
| ADD / SUB | `000-rs-rt-rd-f` | rd = rs + rt (f=0) / rs − rt (f=1) |
| SLT / MULT | `001-rs-rt-rd-f` | rd = (rs < rt) (f=0) / low 16 bits of rs × rt (f=1) |
| LOAD | `010-rs-rt-imm` | rt = DM[(rs + imm) × 2 + 0x1000] |
| STORE | `011-rs-rt-imm` | DM[(rs + imm) × 2 + 0x1000] = rt |
| BEQ | `100-rs-rt-imm` | if rs == rt: pc = pc + 1 + imm, else pc + 1 |
| JUMP | `101-address` | pc = address (0x1000–0x1FFF) |
- All values are signed; `imm` is 5-bit signed. Each instruction is 16 bits, so byte addresses advance by 2. The first fetch is at 0x1000.
- No overflow cases. Load/store/branch/jump targets stay within about ±64 of the current address.

## Q2. What are the interface rules?
**Ans.**
| Item | Rule |
|---|---|
| Top | `CPU.v`; register names/types from the template must not change (TA reads them hierarchically, also after APR) |
| `IO_stall` | High while busy; **low for one cycle per finished instruction**. TA checks all registers then, and data DRAM every 10 instructions |
| Stall limits | Not high for 2000 consecutive cycles (function test), 100,000 (performance test) |
| AXI4 | Two masters with `_m_inf` suffix: instruction DRAM read-only (`ARADDR[63:32]`), data DRAM read/write (`ARADDR[31:0]`, `AWADDR[31:0]`); bursts allowed; RVALID→RREADY and BVALID→BREADY ≤ 300 cycles |
| DRAM | Declared in PATTERN only. Latency 1–20 (function), 100–1000 (performance) |
| Reset | Async active-low, once; all registers 0 |
| Limits | Clock ≤ 20 ns; I/O delay ½ period; area < 2,000,000; must use SRAM; no latch |

## Q3. Which architecture wins?
**Ans.** A multi-cycle (or simple pipelined) core with **SRAM caches**:
- **Instruction cache**: on a miss, burst-read a block (e.g. 64–128 instructions) around the PC. Branches and jumps stay within ±64, so most fetches hit.
- **Data**: a data cache, or at least a block buffer for loads. Stores must reach DRAM (TA checks it every 10 instructions), so use write-through with a single write and wait for `BVALID`.
- One-cycle execute for hits; MULT can take its own cycle(s).
- If you pipeline, handle data hazards (forwarding/stall) and flush on BEQ/JUMP. With DRAM latency of hundreds of cycles, a pipeline gains far less than the caches do.

| Choice | Effect on score |
|---|---|
| Bigger block per burst | Fewer misses, but each miss waits longer and the SRAM is bigger |
| Burst length ≥ 64 for I-cache | Large win: one 100–1000-cycle latency per block instead of per instruction |
| Faster clock | Helps only if cycles don't grow; time is squared, area isn't |

## Q4. What does APR require?
**Ans.**
| Category | Rule |
|---|---|
| Floorplan | Core-to-IO > 100; SRAM macros inside the core |
| Power | Ring: wire group, interleaving, ≥ 4 pairs, width ≥ 9. Stripes: gap < 200, width ≥ 4 |
| Timing | No negative slack after post-route setup/hold incl. SI; DRV = 0 |
| Verification | No LVS (`verify connectivity`), no DRC (`verify geometry`); core filler added |
| Penalty | Violating ring/stripe/margin specs only costs 2 points each if everything else passes |
- Submit RTL, clock, `04_MEM`, file list, `.sdc`, `.inn` + `.inn.dat`, `.io`, `.v`, `.sdf`. Pre- and post-layout clock must match (`./00_tar 20.0`). A restore error = fail.

## Q5. Grading?
**Ans.** 70 % correctness (synthesis, RTL, gate, APR, post-sim, both patterns) + 30 % performance = **(Total Cycle × Clock Period)² × Core Area**. Second demo = 70 % of total.

## Q6. How to avoid failing?
**Ans.**
- Write a C/Python **instruction-set simulator** and generate random programs that respect the ±64 range rule; compare all 16 registers at every `IO_stall` low.
- Test with random DRAM latency (1–20 and 100–1000).
- Keep registers as plain flip-flops with the template names. If DC renames or merges them, the TA pattern can't read them after APR.
- Run the Lab12 checklist on a fresh restore of your tarball.
