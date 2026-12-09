# Verification, PATTERN, Testbench, Verdi

> **Source:** 2023 Fall Lecture 03 *Testbench and Pattern* (TA Ting-Yu Chang) + *Intro to Synopsys Verdi*. Exercise: [[Lab/Week 4_Lab 03|Lab03 AXI-SPI DataBridge]].

## 1. What Verification Is
- **Verification** = prove the design does what the spec says, **before** tape-out ("bug hunting").
- **Testing** = check that a *manufactured* chip has no fabrication defects. Different job.
- Scope: functionality (main goal), performance, power, security, safety.

| Method | Where in IClab |
|---|---|
| RTL simulation with a testbench | Lab03 |
| Static / dynamic timing checks | Lab07 |
| Power-aware simulation | Lab08 |
| Assertions + functional coverage | Lab10 |
| Formal verification | Lab11 |
| Emulation / FPGA prototyping | — |

**Steps:** generate stimulus → apply to the DUT → capture the response → check against a golden model → measure progress (coverage).

![NYCU_ICLAB_W4_strategy|700](HW/Picture/NYCU_ICLAB_W4_strategy.png)

| Stage | Example |
|---|---|
| Preliminary (spec rules) | "All outputs are 0 after reset" |
| Broad-spectrum | Random tests: find what you **don't** know |
| Corner cases | Directed tests: boundaries, max values, max latency |

## 2. Environment Files
| File | Role |
|---|---|
| `TESTBED.v` | Top: `` `timescale ``, waveform dump, connects DUT ↔ PATTERN |
| `DESIGN.v` | Design under test |
| `PATTERN.v` | Clock/reset, stimulus, golden answer, checks |
| `filelist.f` | Files for the simulator |

**Scripts in each folder**: `01_run_vcs_rtl` (VCS, used in demos), `02_irun_rtl` / `03_xrun_rtl` (Cadence), `04_verdi`, `05_nWave`, `08_check`, `09_clean_up`. `02_SYN` also has `02_run_design_vision` (GUI), `03_read_dv_rtl`, `04_read_ddc`.

## 3. Writing PATTERN.v
**Structure**
```verilog
initial begin
  f_in  = $fopen("../00_TESTBED/input.txt",  "r");
  reset_task;
  for (i_pat = 0; i_pat < PAT_NUM; i_pat = i_pat + 1) begin
    input_task;              // drive one pattern
    wait_out_valid_task;     // count latency
    check_ans_task;          // compare with golden
    $display("PASS PATTERN NO.%4d", i_pat);
  end
  YOU_PASS_task;  $finish;
end
```

**Clock and asynchronous reset**
```verilog
real CYCLE = 2.5;
always #(CYCLE/2.0) clk = ~clk;
task reset_task; begin
  rst_n = 1'b1;  in_valid = 1'b0;  in_data = 'bx;
  force clk = 0;                       // hold the clock during reset
  #(0.5) rst_n = 1'b0;
  #(10)  rst_n = 1'b1;
  if (out_valid !== 1'b0 || out !== 0) begin   // case inequality catches X/Z
    $display("Output should be 0 after reset"); $finish;
  end
  #(3) release clk;
end endtask
```

![NYCU_ICLAB_W4_pattern_timing|800](HW/Picture/NYCU_ICLAB_W4_pattern_timing.png)

**Rules the TAs' patterns use (copy them)**
| Rule | Why |
|---|---|
| Change inputs at **↓clk**, sample outputs at **↓clk** | Half a cycle of margin on both sides |
| Inputs = `'bx` outside `in_valid` | Catches designs that read data without checking `in_valid` |
| `repeat($urandom_range(2,5)) @(negedge clk);` between patterns | Random gaps catch FSMs that don't return to IDLE |
| Latency counter with a limit | Catches hangs |
| `===` / `!==` in checks | `==` returns X on X/Z, so the `if` silently fails |
| Print only **one** FAIL message, then `$finish` soon | Graders look for exactly one keyword |

**Input delay** can also be absolute: `@(posedge CLK) #INDLY IN1 = 1;`.

## 4. Tasks and Functions
| | `task` | `function` |
|---|---|---|
| Timing control (`#`, `@`, `wait`) | ✔ | ✗ |
| Simulation time | May take time | Zero time |
| Arguments | input / output / inout / none | inputs only, returns one value |
| Can call | tasks + functions | functions only |
| Synthesizable | ✗ (PATTERN only) | ✔ (combinational logic) |
- A task without local declarations reads and writes **global** variables. Convenient, but easy to clobber.

## 5. Random Stimulus
| Call | Returns |
|---|---|
| `$random(seed)` | 32-bit **signed** |
| `$urandom(seed)` | 32-bit unsigned |
| `$urandom_range(MAX, MIN=0)` | Value in range |

```verilog
number = $random(SEED) % 7;       // integer: can be NEGATIVE  ✗
number = $urandom(SEED) % 7;      // 0..6                      ✔
reg [3:0] n; n = $random(SEED) % 'd7;   // unsigned operation  ✔
```
- Key point: make the `%` an **unsigned** operation.
- Or generate data in Python/MATLAB, write files, and read them in PATTERN (most common in IClab).

## 6. File I/O
| Task | Use |
|---|---|
| `fd = $fopen("f.txt", "r"/"w")` / `$fclose(fd)` | Open / close |
| `$fscanf(fd, "%d %h", a, b)` | Read formatted |
| `$fgetc`, `$fgets` | Read a byte / line |
| `$readmemh("f.dat", mem)` / `$readmemb` | Load a memory (`@addr` lines set the address) |
| `$writememh("f.dat", mem)` | Dump a memory (Lab03 final state) |
| `$fdisplay` / `$fwrite` / `$fstrobe` / `$fmonitor` | Write (with / without newline; strobe & monitor run late in the time step) |

**Display formats:** `%h %d %b %o %c %s %t %m` (hierarchy) `%e %f`; `$fdisplayh/b/o` change the default radix.

## 7. Stratified Event Queue
![NYCU_ICLAB_W4_event_queue|700](HW/Picture/NYCU_ICLAB_W4_event_queue.png)

- `$display` in the same time step as a `<=` can print the **old** value; `$strobe` prints the settled value.

## 8. `timescale`
- `` `timescale <unit>/<precision> ``; delays are rounded to the precision.
- `1ns/100ps` with `CYCLE = 2.5` → `CYCLE/2 = 1.25 ns` rounds to **1.3 ns** (wrong clock). Use `1ns/10ps`.

| timescale | delay | actual |
|---|---|---|
| 10ns/1ns | #5.738 | 57 ns |
| 10ns/10ns | #5.5 | 60 ns |
| 10ns/100ps | #5.738 | 57.4 ns |
- With SRAM macros, use the timescale of the memory model.

## 9. Verdi Debug
| Feature | Use |
|---|---|
| **nTrace** | Source code view; `x` shows signal values on the code; drag signals into the waveform |
| **nWave** | Waveform; change radix (2's complement), highlight, group |
| **nMemory** | View arrays / memories, synced with the waveform cursor |
| **nState** | Shows FSM states / transitions |
- Flow: `./01_run_vcs_rtl` (dumps `.fsdb`) → `./04_verdi`.

## 10. Encrypting a PATTERN
- `vcs +autoprotect PATTERN.v` (everything except the module name) or `vcs +auto2protect` (keeps the port list); Cadence: `ncprotect -autoprotect`. Delete old `PATTERN.vp` first.
