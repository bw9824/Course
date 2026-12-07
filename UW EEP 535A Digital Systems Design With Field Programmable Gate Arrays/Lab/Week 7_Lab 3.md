# RAM on the DE1-SoC + ASMD (Bit Counter, Binary Search)

- M10K block = 10240 bits, 397 blocks on the chip. Aspect ratio = depth × width (here 32 × 4, later 32 × 8).
- M10K **registers its inputs** (address, data, wren) on the clock edge; we leave **q unregistered** → read data appears **one clock after** the address.
- IP RAM in ModelSim needs `vsim -L altera_mf_ver` (otherwise *altsyncram not found*), and every file must use the same `` `timescale 1 ps / 1 ps``.
- Board: run a **full compile (Ctrl+L)** to get the `.sof`; Analysis & Synthesis alone gives no programming file.
- Switches / keys → always through a **synchronizer** to `CLOCK_50`; KEY is active-low → `~KEY[i]`.

##### Task 1.2 — IP Catalog RAM: 1-PORT (practice)
- Tools → IP Catalog → Basic Functions → On Chip Memory → **RAM: 1-PORT**, file `ram32x4.v`, 4 bits × 32 words, M10K, single clock, **untick "q output port" register**.
- Compile report: 128 bits used in one M10K.
- Testbench: write 5–8 to addresses 0–3, read them back; q = M[address] one clock later.

```systemverilog
module DE1_SoC (KEY, LEDR, SW, CLOCK_50);
    output logic [9:0] LEDR;
    input  logic [3:0] KEY;
    input  logic [9:0] SW;
    input  logic       CLOCK_50;

    // The RAM registers its inputs on the rising edge. q is unregistered.
    ram32x4 RAM (
        .address (SW[4:0]),
        .clock   (CLOCK_50),
        .data    (SW[8:5]),
        .wren    (SW[9]),
        .q       (LEDR[3:0])
    );

    assign LEDR[9:4] = 6'b0;
endmodule
```


##### Task 1.3 — Memory from SystemVerilog D flip-flops
**Q:** 32 × 4 RAM as `logic [3:0] memory_array [31:0]`. SW3–0 = DataIn, SW8–4 = Address, SW9 = Write, KEY0 = clock. HEX5–4 = Address, HEX2 = DataIn, HEX0 = DataOut.
**Ans:**
- Register the address (`addr_r`) like the M10K → same timing as the IP RAM (read data one edge later).
- `(* ramstyle = "logic" *)` forces real flip-flops, so Quartus does not turn the array into an M10K.
- `clk = ~KEY[0]` → pressing KEY0 = one rising edge = one read/write.

```systemverilog
module ram32x4_ff (clk, wr, addr, din, dout);
    input  logic       clk;
    input  logic       wr;
    input  logic [4:0] addr;
    input  logic [3:0] din;
    output logic [3:0] dout;

    (* ramstyle = "logic" *) logic [3:0] memory_array [31:0];
    logic [4:0] addr_r;

    always_ff @(posedge clk) begin
        addr_r <= addr;
        if (wr)
            memory_array[addr] <= din;
    end

    // Read from the address captured on the last rising edge.
    assign dout = memory_array[addr_r];
endmodule
```

```systemverilog
module DE1_SoC (CLOCK_50, HEX0, HEX1, HEX2, HEX3, HEX4, HEX5, KEY, LEDR, SW);
    input  logic       CLOCK_50;
    output logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
    output logic [9:0] LEDR;
    input  logic [3:0] KEY;
    input  logic [9:0] SW;

    logic       clk;
    logic [3:0] dout;

    // KEY[0] is active-low, so pressing it gives clk a rising edge.
    assign clk = ~KEY[0];

    ram32x4_ff ram (
        .clk,
        .wr   (SW[9]),
        .addr (SW[8:4]),
        .din  (SW[3:0]),
        .dout
    );

    // HEX5:HEX4 show the address. HEX2 shows input and HEX0 shows output.
    seg7 h5 (.hex({3'b000, SW[8]}), .leds(HEX5));
    seg7 h4 (.hex(SW[7:4]),         .leds(HEX4));
    seg7 h2 (.hex(SW[3:0]),         .leds(HEX2));
    seg7 h0 (.hex(dout),            .leds(HEX0));

    assign HEX3 = 7'b1111111;
    assign HEX1 = 7'b1111111;
    assign LEDR[9]   = SW[9];
    assign LEDR[8:0] = 9'b0;
endmodule
```


##### Task 1.4 — IP Catalog RAM: 2-PORT (independent read / write) + MIF + SignalTap
**Q:** RAM: 2-PORT `ram32x4port2.v` (one read + one write port), initialized from `ram32x4.mif`. SW8–4 = write address, SW3–0 = write data, SW9 = wren, CLOCK_50 clock, KEY3 = reset. KEY0 press → read address counter +1. HEX5–4 = write addr, HEX3–2 = read addr, HEX1 = write data, HEX0 = read data.
**Ans:**
- Wizard: "one read port and one write port", 4 × 32, M10K, single clock, q unregistered, mixed-port read-during-write = **I do not care**, init file = `ram32x4.mif` (write only the file name, not `../ram32x4.mif`).
- MIF: File → New → Memory Initialization File, 32 words × 4 bits, any values (not all the same).
- Reuse Lab 2: `synchronizer` (now with a `WIDTH` parameter for the 10 switches) + `userInput` (one pulse per press) → `counter` enable.

![EEP535_Lab3_1.4_block|650](../HW/Picture/EEP535_Lab3_1.4_block.png)

```systemverilog
module counter (q, en, reset, clk);
    output logic [4:0] q;
    input  logic       en, reset, clk;

    always_ff @(posedge clk) begin
        if (reset)
            q <= 0;
        else if (en)
            q <= q + 1;
    end
endmodule
```

```systemverilog
module synchronizer #(parameter WIDTH = 1) (clk, in, out);
    input  logic             clk;
    input  logic [WIDTH-1:0] in;
    output logic [WIDTH-1:0] out;

    logic [WIDTH-1:0] q1;

    always_ff @(posedge clk) begin
        q1  <= in;
        out <= q1;
    end
endmodule
```

```systemverilog
module DE1_SoC (CLOCK_50, HEX0, HEX1, HEX2, HEX3, HEX4, HEX5, KEY, LEDR, SW);
    input  logic       CLOCK_50;
    output logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
    output logic [9:0] LEDR;
    input  logic [3:0] KEY;
    input  logic [9:0] SW;

    logic       clk, reset, key0_s, step;
    logic [9:0] sw_s;
    logic [4:0] rdaddr;
    logic [3:0] dout;

    assign clk = CLOCK_50;

    // The buttons are active-low.
    synchronizer sync_rst  (.clk, .in(~KEY[3]), .out(reset));
    synchronizer sync_key0 (.clk, .in(~KEY[0]), .out(key0_s));
    synchronizer #(.WIDTH(10)) sync_sw (.clk, .in(SW), .out(sw_s));

    userInput press (.clk, .reset, .in(key0_s), .out(step));
    counter rdcnt (.q(rdaddr), .en(step), .reset, .clk);

    ram32x4port2 RAM (
        .clock     (CLOCK_50),
        .data      (sw_s[3:0]),
        .wraddress (sw_s[8:4]),
        .wren      (sw_s[9]),
        .rdaddress (rdaddr),
        .q         (dout)
    );

    // HEX5:4 show the write address. HEX3:2 show the read address.
    seg7 h5 (.hex({3'b000, sw_s[8]}),   .leds(HEX5));
    seg7 h4 (.hex(sw_s[7:4]),           .leds(HEX4));
    seg7 h3 (.hex({3'b000, rdaddr[4]}), .leds(HEX3));
    seg7 h2 (.hex(rdaddr[3:0]),         .leds(HEX2));
    seg7 h1 (.hex(sw_s[3:0]),           .leds(HEX1));
    seg7 h0 (.hex(dout),                .leds(HEX0));

    assign LEDR[9]   = sw_s[9];
    assign LEDR[8:0] = 9'b0;
endmodule
```

- **SignalTap II** (Tools → Signal Tap Logic Analyzer):
  - Clock = `CLOCK_50`; add nodes with Node Finder filter **Signal Tap: pre-synthesis** (otherwise `step`, `dout`, `sw_s` are optimized away / renamed).
  - Trigger on `rdaddr == 01h`, recompile (Ctrl+L), program, then **Run Analysis** and press KEY0 → Data tab shows the capture.
  - Remove / disable SignalTap before copying the project to the next task.

##### 2.1 ASMD background
- State box = actions every clock in that state (Moore); diamond = test; oval = conditional action (Mealy).
- **Implied timing:** everything in a state (box + ovals + next state) happens **on the clock edge that leaves it**.
- Split into **control** (FSM, makes control signals) and **datapath** (registers / counters / comparators, returns status signals).

##### Task 2.2 — Bit Counter
**Q:** Count the 1s in A = SW7–0. Start s = SW9 (synchronized), reset = KEY0, CLOCK_50. Result on HEX0, LEDR9 = done. Example: 0100_1100 → 3.
**Ans:**

![EEP535_Lab3_bitCounter_asmd|380](../HW/Picture/EEP535_Lab3_bitCounter_asmd.png)


| Signal | From → to | Meaning |
| ------ | --------- | ------- |
| clr_result, load_A | control → datapath | S1: result ← 0, A ← SW |
| shift_A | control → datapath | S2: A ← A >> 1 |
| inc_result | control → datapath | S2 and A ≠ 0 and a0 = 1 |
| zero, a0 | datapath → control | A == 0, A[0] |

- **Switch-bounce bug:** board showed HEX0 = 0. SW9 bounces → a short 0 in S3 sends the FSM back to S1 (result cleared) while s is 1 again, so A (already shifted to 0) was never reloaded. Fix: `load_A = (ps == S1)` regardless of s.
- `inc_result` is combinational from the state and a0 (also in the datapath testbench) → if it is registered, the count is one cycle late.

```systemverilog
module bitCounter_control (
    clk, reset, s, zero, a0, clr_result, load_A, shift_A, inc_result, done
);
    input  logic clk, reset, s, zero, a0;
    output logic clr_result, load_A, shift_A, inc_result, done;

    // S1 loads the input, S2 counts, and S3 waits for s to go low.
    enum logic [1:0] { S1, S2, S3 } ps, ns;

    always_comb begin
        case (ps)
            S1: begin
                if (s)
                    ns = S2;
                else
                    ns = S1;
            end
            S2: begin
                if (zero)
                    ns = S3;
                else
                    ns = S2;
            end
            S3: begin
                if (s)
                    ns = S3;
                else
                    ns = S1;
            end
            default: ns = S1;
        endcase
    end

    assign clr_result = (ps == S1);
    // Load A on every clock in S1 (not only when s = 0). The ASM chart loads A only on the
    // s = 0 branch, but on the board SW9 bounces: a short 0 glitch in S3 sends the FSM back
    // to S1 (result cleared) while s is already 1 again, so A (already shifted to 0) was
    // never reloaded and the recount gave 0. Loading in S1 regardless of s fixes this.
    assign load_A     = (ps == S1);
    assign shift_A    = (ps == S2);
    assign inc_result = (ps == S2) & ~zero & a0;
    assign done       = (ps == S3);

    always_ff @(posedge clk) begin
        if (reset)
            ps <= S1;
        else
            ps <= ns;
    end
endmodule
```

```systemverilog
module bitCounter_datapath (
    clk, data_in, clr_result, load_A, shift_A, inc_result, zero, a0, result
);
    input  logic       clk;
    input  logic [7:0] data_in;
    input  logic       clr_result, load_A, shift_A, inc_result;
    output logic       zero, a0;
    output logic [3:0] result;

    logic [7:0] A;

    always_ff @(posedge clk) begin
        if (load_A)
            A <= data_in;
        else if (shift_A)
            A <= A >> 1;
    end

    always_ff @(posedge clk) begin
        if (clr_result)
            result <= 4'd0;
        else if (inc_result)
            result <= result + 4'd1;
    end

    assign zero = (A == 8'd0);
    assign a0   = A[0];
endmodule
```

```systemverilog
module bitCounter (clk, reset, s, data_in, result, done);
    input  logic       clk, reset, s;
    input  logic [7:0] data_in;
    output logic [3:0] result;
    output logic       done;

    logic clr_result, load_A, shift_A, inc_result;
    logic zero, a0;

    bitCounter_control ctrl (
        .clk, .reset, .s, .zero, .a0,
        .clr_result, .load_A, .shift_A, .inc_result, .done
    );

    bitCounter_datapath dp (
        .clk, .data_in, .clr_result, .load_A, .shift_A, .inc_result,
        .zero, .a0, .result
    );
endmodule
```

```systemverilog
module DE1_SoC (CLOCK_50, HEX0, HEX1, HEX2, HEX3, HEX4, HEX5, KEY, LEDR, SW);
    input  logic       CLOCK_50;
    output logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
    output logic [9:0] LEDR;
    input  logic [3:0] KEY;
    input  logic [9:0] SW;

    logic       clk, reset, s, done;
    logic [3:0] result;

    assign clk = CLOCK_50;

    synchronizer sync_rst (.clk, .in(~KEY[0]), .out(reset));
    synchronizer sync_s   (.clk, .in(SW[9]),   .out(s));

    // Set SW[7:0] before raising SW[9].
    bitCounter bc (.clk, .reset, .s, .data_in(SW[7:0]), .result, .done);

    seg7 h0 (.hex(result), .leds(HEX0));
    assign HEX1 = 7'b1111111;
    assign HEX2 = 7'b1111111;
    assign HEX3 = 7'b1111111;
    assign HEX4 = 7'b1111111;
    assign HEX5 = 7'b1111111;

    assign LEDR[9]   = done;
    assign LEDR[8:0] = 9'b0;
	 //assign LEDR[8]   = s;          // debug: synchronized start signal
    //assign LEDR[7:0] = SW[7:0];    // debug: the value A will load in S1
endmodule
```


##### Task 2.3 — Binary Search
**Q:** Find 8-bit A (SW7–0) in a sorted 32 × 8 RAM after Start (SW9); reset = KEY0. Loc (5 bits) on HEX1–0, Found on LEDR9. Requirements: ASMD chart, control and datapath in **separate modules**, memory = **Quartus IP**, 32 words × 8 bits, initialized by **my_sorted_array.mif**.
**Ans:**
- `my_sorted_array.mif`: 3 8 12 20 27 31 40 52 57 63 70 77 85 91 99 104 110 118 125 131 140 147 155 162 170 178 186 193 201 215 230 250.
- mid = (low + high) / 2 with a **6-bit sum** (low + high can reach 62).
- **WAIT state:** RAM q is valid one clock after the address → WAIT → CMP every step.
- Not found: CMP sees `A < M[mid]` with mid == low, or `A > M[mid]` with mid == high → DONE with found = 0 → HEX1–0 show **"--"**, LEDR9 off.
- Verified all 256 values of A: 0 errors, at most 14 cycles (5 compares × WAIT + CMP).

![EEP535_Lab3_binarySearch_asmd|480](../HW/Picture/EEP535_Lab3_binarySearch_asmd.png)

![EEP535_Lab3_binarySearch_block|700](../HW/Picture/EEP535_Lab3_binarySearch_block.png)

```systemverilog
module binarySearch_control (
    clk, reset, start, eq, lt, mid_is_low, mid_is_high,
    init, go_left, go_right, set_found, done
);
    input  logic clk, reset, start;
    input  logic eq, lt, mid_is_low, mid_is_high;
    output logic init, go_left, go_right, set_found, done;

    enum logic [1:0] { IDLE, WAIT, CMP, DONE } ps, ns;

    always_comb begin
        case (ps)
            IDLE: begin
                if (start)
                    ns = WAIT;
                else
                    ns = IDLE;
            end
            WAIT: ns = CMP;  // Give the RAM one clock to read mid.
            CMP: begin
                if (eq)
                    ns = DONE;
                else if (lt & mid_is_low)
                    ns = DONE;
                else if (~lt & mid_is_high)
                    ns = DONE;
                else
                    ns = WAIT;
            end
            DONE: begin
                if (start)
                    ns = DONE;
                else
                    ns = IDLE;
            end
            default: ns = IDLE;
        endcase
    end

    assign init      = (ps == IDLE);
    assign set_found = (ps == CMP) & eq;
    assign go_left   = (ps == CMP) & ~eq &  lt & ~mid_is_low;
    assign go_right  = (ps == CMP) & ~eq & ~lt & ~mid_is_high;
    assign done      = (ps == DONE);

    always_ff @(posedge clk) begin
        if (reset)
            ps <= IDLE;
        else
            ps <= ns;
    end
endmodule
```

```systemverilog
module binarySearch_datapath (
    clk, A_in, q, init, go_left, go_right, set_found,
    addr, eq, lt, mid_is_low, mid_is_high, loc, found
);
    input  logic       clk;
    input  logic [7:0] A_in, q;
    input  logic       init, go_left, go_right, set_found;
    output logic [4:0] addr;
    output logic       eq, lt, mid_is_low, mid_is_high;
    output logic [4:0] loc;
    output logic       found;

    logic [7:0] A;
    logic [4:0] low, high, mid;
    logic [5:0] sum;

    // The bounds can add up to 62.
    assign sum  = {1'b0, low} + {1'b0, high};
    assign mid  = sum[5:1];
    assign addr = mid;

    always_ff @(posedge clk) begin
        if (init) begin
            A     <= A_in;
            low   <= 5'd0;
            high  <= 5'd31;
            loc   <= 5'd0;
            found <= 1'b0;
        end
        else begin
            if (go_left)
                high <= mid - 5'd1;
            if (go_right)
                low <= mid + 5'd1;
            if (set_found) begin
                found <= 1'b1;
                loc   <= mid;
            end
        end
    end

    assign eq          = (q == A);
    assign lt          = (A < q);
    assign mid_is_low  = (mid == low);
    assign mid_is_high = (mid == high);
endmodule
```

```systemverilog
module binarySearch (clk, reset, start, A, loc, found, done);
    input  logic       clk, reset, start;
    input  logic [7:0] A;
    output logic [4:0] loc;
    output logic       found, done;

    logic init, go_left, go_right, set_found;
    logic eq, lt, mid_is_low, mid_is_high;
    logic [4:0] addr;
    logic [7:0] q;

    binarySearch_control ctrl (
        .clk, .reset, .start, .eq, .lt, .mid_is_low, .mid_is_high,
        .init, .go_left, .go_right, .set_found, .done
    );

    binarySearch_datapath dp (
        .clk, .A_in(A), .q, .init, .go_left, .go_right, .set_found,
        .addr, .eq, .lt, .mid_is_low, .mid_is_high, .loc, .found
    );

    // The RAM registers the address on the rising edge.
    ram32x8 mem (.address(addr), .clock(clk), .data(8'd0), .wren(1'b0), .q);
endmodule
```

```systemverilog
module DE1_SoC (CLOCK_50, HEX0, HEX1, HEX2, HEX3, HEX4, HEX5, KEY, LEDR, SW);
    input  logic       CLOCK_50;
    output logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
    output logic [9:0] LEDR;
    input  logic [3:0] KEY;
    input  logic [9:0] SW;

    localparam logic [6:0] BLANK = 7'b1111111;
    localparam logic [6:0] DASH  = 7'b0111111;

    logic       clk, reset, start;
    logic [7:0] A;
    logic [4:0] loc;
    logic       found, done;
    logic [6:0] loc_hi, loc_lo;

    assign clk = CLOCK_50;

    synchronizer sync_rst   (.clk, .in(~KEY[0]), .out(reset));
    synchronizer sync_start (.clk, .in(SW[9]),   .out(start));
    synchronizer #(.WIDTH(8)) sync_A (.clk, .in(SW[7:0]), .out(A));

    binarySearch bs (.clk, .reset, .start, .A, .loc, .found, .done);

    seg7 h1 (.hex({3'b000, loc[4]}), .leds(loc_hi));
    seg7 h0 (.hex(loc[3:0]),         .leds(loc_lo));

    // Show the address on a hit and "--" on a miss.
    always_comb begin
        if (found) begin
            HEX1 = loc_hi;
            HEX0 = loc_lo;
        end
        else if (done) begin
            HEX1 = DASH;
            HEX0 = DASH;
        end
        else begin
            HEX1 = BLANK;
            HEX0 = BLANK;
        end
    end

    assign HEX2 = BLANK;
    assign HEX3 = BLANK;
    assign HEX4 = BLANK;
    assign HEX5 = BLANK;

    assign LEDR[9]   = found;
    assign LEDR[8:0] = 9'b0;
endmodule
```
