# Week 11 ICTE – LLM-Assisted Testbench Workshop (rotate_pipe)

> In-class exercise, 10 formative points (2 each: spec-derived cases, timing and checks, reproducible evidence, actionable feedback, revision rationale). Lecture context: [[Week 11]].
> The testbench below was run with Icarus Verilog 12.0 on the clean DUT and all three fault versions from the Peer Review Kit.

## Device Under Test (spec)
`rotate_pipe` accepts an 8-bit word and a 3-bit rotation amount, rotates the word **right**, and reports when the output is valid. Edit only `tb_rotate_pipe.sv`.

| Port | Dir | Width |
|---|---|---|
| clk, reset, in_valid | in | 1 |
| data_in | in | 8 |
| shift | in | 3 |
| out_valid | out | 1 |
| data_out | out | 8 |

- **R1 Reset.** Inputs are sampled at each rising edge. Reset is **synchronous, active high**, and has priority: after a reset edge, `out_valid = 0`.
- **R2 Rotation and latency.** At rising edge E with reset = 0 and in_valid = 1, the module accepts `data_in` and `shift`. **Just after edge E+1**, `out_valid = 1` and `data_out` is the rotated word. **Output bit j = input bit (j + shift) mod 8**, shift = 0…7.
- **R3 Consecutive items and gaps.** A new item can be accepted every cycle; items come out in order. If in_valid = 0 at E, then out_valid = 0 after E+1. When out_valid = 0, data_out is unspecified.
- **R4 Pending data at reset.** A reset edge **discards** any pending item and ignores the inputs at that edge. The first edge after reset must not report an old item.

![EEP535_W11_check_edge|600](Picture/EEP535_W11_check_edge.png)

---

## Part 1 – Write a testbench

### Step 1: Case table (written before any code)
Drive at the falling edge before E; check `#1` after the rising edge. "Check edge" = the edge whose result is checked.

| # | Case / requirement | Input at edge | Check edge → expected |
|---|---|---|---|
| 0 | Startup reset (R1) | reset = 1 | same edge → out_valid = 0 |
| 1 | Shift 0 (R2) | E1: A5, shift 0 | E2 → valid 1, data **A5** |
| 2 | Shift 7 (R2) | E2: 81, shift 7 | E3 → valid 1, data **03** |
| 3 | Wrap a 1 bit (R2) | E3: 01, shift 1 | E4 → valid 1, data **80** (bit 0 wraps to bit 7) |
| 4 | Back-to-back distinct items (R3) | E4: 3C, shift 2 | E5 → valid 1, data **0F** |
| 5 | Gap (R3) | E5, E6: in_valid 0 | E6, E7 → valid **0** (data not checked) |
| 6 | Item pending (R4 setup) | E7: F0, shift 5 | (would be 87 at E8) |
| 7 | Reset with item pending (R4) | E8: reset = 1, in_valid = 1, FF | E8 → valid 0 |
| 8 | First edge after reset (R4) | E9: in_valid 0 | E9 → valid **0** (old F0 item must NOT appear) |
| 9 | Recovery (R2 after R4) | E10: C3, shift 1 | E11 → valid 1, data **E1** |
| 10 | Drain / idle | E11, E12: in_valid 0 | valid 0 |

Expected values worked by hand (rotate right by s = rotate left by 8 − s):
- 81 = 1000 0001, ror 7 = rol 1 → 0000 0011 = **03**
- 3C = 0011 1100, ror 2 → 0000 1111 = **0F**
- F0 = 1111 0000, ror 5 = rol 3 → 1000 0111 = **87**
- C3 = 1100 0011, ror 1 → 1110 0001 = **E1**

### Step 2: Prompt / plan critique (LLM or teammate)
Prompt used (gives everything the model would otherwise guess):
> Ports: clk, reset (sync, active high), in_valid, data_in[7:0], shift[2:0] → out_valid, data_out[7:0]. Requirements R1–R4 (pasted). Drive inputs at the falling edge; sample #1 after the rising edge; latency is one edge (accept at E, valid after E+1). Simulator: Icarus Verilog 12, `-g2012`. First critique my case table (pasted). Do not write code until I approve it. The bench must use `!==`, `$fatal` with expected vs actual, and a timeout.

- **Suggestion received:** "Compute the expected value with a reference model instead of hard-coding each output."
- **Decision: kept.** A spec-level model (`rotr()` + a 1-entry pipeline model) checks `out_valid` on **every** edge, including gaps and the reset edge, which hard-coded checks easily miss. The model is written from R2/R4, **not** copied from the RTL (the RTL uses `{d,d}[shift +: 8]`; the model loops `out[j] = in[(j+s)%8]`), so a shared bug is unlikely.

### Step 3: Testbench (answer)
```systemverilog
`timescale 1ns/1ps

// Self-checking testbench for rotate_pipe (spec R1-R4 in the handout).
// Drive inputs at the falling edge, sample #1 after each rising edge.
// A spec-level model predicts out_valid / data_out for every edge.
module tb_rotate_pipe;
    logic clk = 1'b0;
    logic reset = 1'b1;
    logic in_valid = 1'b0;
    logic [7:0] data_in = 8'h00;
    logic [2:0] shift = 3'd0;
    logic out_valid;
    logic [7:0] data_out;

    rotate_pipe dut (
        .clk(clk), .reset(reset), .in_valid(in_valid),
        .data_in(data_in), .shift(shift),
        .out_valid(out_valid), .data_out(data_out)
    );

    always #5 clk = ~clk;

    initial begin
        repeat (80) @(posedge clk);
        $fatal(1, "TIMEOUT before the test sequence completed");
    end

    // ---- reference model (from the spec, not from the RTL) ----
    // R2: output bit j = input bit (j + shift) mod 8  -> rotate right
    function automatic logic [7:0] rotr(input logic [7:0] d, input logic [2:0] s);
        for (int j = 0; j < 8; j++) rotr[j] = d[(j + s) % 8];
    endfunction

    logic       m_pend = 1'b0;      // item accepted at the last edge
    logic [7:0] m_pdata;
    string      m_pname = "";
    logic       m_valid;            // expected out_valid after this edge
    logic [7:0] m_data;
    string      m_name;
    int         n_checks = 0;

    // One clock cycle: drive at negedge, accept at posedge E, check #1 later.
    task automatic step(input string name, input logic rst, input logic iv,
                        input logic [7:0] d = 8'h00, input logic [2:0] s = 3'd0);
        @(negedge clk);
        reset = rst; in_valid = iv; data_in = d; shift = s;
        @(posedge clk);
        // model update at this edge
        if (rst) begin                  // R1, R4: reset wins, flush pending
            m_valid = 1'b0; m_pend = 1'b0;
        end else begin                  // R2, R3: 1-cycle latency, gaps give valid 0
            m_valid = m_pend; m_data = m_pdata; m_name = m_pname;
            m_pend  = iv;
            if (iv) begin m_pdata = rotr(d, s); m_pname = name; end
        end
        #1;
        n_checks++;
        if (out_valid !== m_valid)
            $fatal(1, "FAIL [%s] at %0t: out_valid=%b expected %b", name, $time, out_valid, m_valid);
        if (m_valid) begin
            n_checks++;
            if (data_out !== m_data)
                $fatal(1, "FAIL [%s] at %0t: data_out=%h expected %h", m_name, $time, data_out, m_data);
        end
    endtask

    initial begin
        @(posedge clk);
        #1;
        if (out_valid !== 1'b0) $fatal(1, "startup reset: out_valid=%b", out_valid);

        step("startup reset",       1, 0);
        step("shift 0  (A5 -> A5)", 0, 1, 8'hA5, 3'd0);
        step("shift 7  (81 -> 03)", 0, 1, 8'h81, 3'd7);   // checks shift 0 result here
        step("wrap 1   (01 -> 80)", 0, 1, 8'h01, 3'd1);   // bit 0 wraps to bit 7
        step("b2b      (3C -> 0F)", 0, 1, 8'h3C, 3'd2);   // back-to-back distinct items
        step("gap",                 0, 0);                // in_valid 0
        step("after gap",           0, 0);                // expect out_valid 0 here
        step("pending  (F0 -> 87)", 0, 1, 8'hF0, 3'd5);   // item pending ...
        step("reset w/ pending",    1, 1, 8'hFF, 3'd1);   // R4: discard it, ignore inputs
        step("first edge after rst",0, 0);                // must NOT report the old item
        step("recovery (C3 -> E1)", 0, 1, 8'hC3, 3'd1);
        step("drain",               0, 0);
        step("idle",                0, 0);

        $display("PASS: %0d checks (R1-R4: reset, shift 0/7, wrap, back-to-back, gap, reset flush, recovery)", n_checks);
        $finish;
    end
endmodule
```
Why it is written this way:
- `!==` / `===` are **four-state** compares: an X or Z output fails instead of slipping through.
- `out_valid` is checked on **every** edge (catches early/late valid and the reset flush); `data_out` only when valid is expected (R3: unspecified otherwise).
- The failure message names the case and prints expected vs actual; the timeout stops a hang.
- The final line counts the checks, so PASS says *how much* was verified.

### Step 4: Baseline run (clean DUT)
```sh
iverilog -g2012 -s tb_rotate_pipe -o sim.vvp rotate_pipe.sv tb_rotate_pipe.sv && vvp sim.vvp
```
```
PASS: 18 checks (R1-R4: reset, shift 0/7, wrap, back-to-back, gap, reset flush, recovery)
tb_rotate_pipe.sv:87: $finish called at 136000 (1ps)
```
Simulator: Icarus Verilog 12.0 (stable).

---

## Part 2 – Review a peer testbench (fault runs)
Each fault is compiled alone from `rotate_pipe_faults.sv`:
```sh
iverilog -g2012 -DFAULT_WRAP -s tb_rotate_pipe -o wrap.vvp rotate_pipe_faults.sv tb_rotate_pipe.sv && vvp wrap.vvp
```

| Run | What the fault does | Verdict | First relevant log line |
|---|---|---|---|
| Baseline | – | PASS | `PASS: 18 checks …` |
| FAULT_WRAP | `data_in >> shift` (shift, no wrap: low bits are lost, top filled with 0) | **Detected** | `FAIL [shift 7 (81 -> 03)] at 46000: data_out=01 expected 03` |
| FAULT_EARLY | `out_valid <= in_valid` (valid one cycle too early) | **Detected** | `FAIL [shift 0 (A5 -> A5)] at 26000: out_valid=1 expected 0` |
| FAULT_FLUSH | reset does not clear `pending` if an item is pending | **Detected** | `FAIL [first edge after rst] at 106000: out_valid=1 expected 0` |

Why each case matters (what a weaker bench would miss):
- **FAULT_WRAP** is only visible when a **1 bit wraps** (shift ≠ 0 and low bits set). A bench that only uses shift 0, or data like F0 with shift 4, can miss it.
- **FAULT_EARLY** is only visible if `out_valid` is checked at the **acceptance edge E**, not just at E+1. A bench that checks only "valid when expected" misses it.
- **FAULT_FLUSH** needs **reset while an item is pending** and a check at the **first edge after reset**. A bench that resets only at startup misses it.

**Example review feedback (for a peer bench)**
- *Good check:* "Checking `out_valid` at every edge with `!==` establishes R3's bubble behavior and catches early/late valid (FAULT_EARLY)."
- *Improvement:* "Add reset with an item pending: accept F0 / shift 5 at E7, assert reset at E8, then drive in_valid = 0 at E9. Observe #1 after E9: expect `out_valid = 0` (R4). This catches FAULT_FLUSH."

## Revision rationale (what to submit)
Submit: the original bench, case table, baseline transcript, the prompt / design note, the peer review, and one revision with its reason.
- Possible revision: add a **randomized** section (e.g. 50 random items with random gaps and resets) driven through the same model, and print a coverage summary (each shift value 0–7 seen, at least one wrap, at least one reset-with-pending). Reason: the directed cases prove the listed requirements; random traffic checks combinations nobody wrote down.
