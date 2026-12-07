# Lab 1 — Quartus / ModelSim Flow, Combinational Logic, RTL Verilog

##### Tool flow (intro)
- `DE1_SoC.qpf`: Quartus project file (preconfigured for the DE1-SoC). In Verilog the **file name = module name**.
- **Set as Top-Level Entity**: Quartus starts from the top level and follows the instances; modules not used by the top level are not compiled.
- *Analysis & Synthesis* = syntax check; double-click an error to jump to the line.
- **Golden rule: simulate first.** If it's wrong in ModelSim, it's wrong on the board (and much harder to debug there).
- `runlab.do`: `vlib work` (library) → `vlog "./file.sv"` (one line per .sv) → `vsim -voptargs="+acc" -t 1ps -lib work <tb>` (keep internal signals, 1 ps precision) → `do <module>_wave.do`.
- `<module>_wave.do`: saved waveform layout (*File > Save Format*), one per module.
- Every new task: copy the previous project folder and rename it (keeps the old design as reference).
- Board: *Start Compilation* → open `ProgramTheDE1_SoC.cdf` → Hardware Setup = DE-SoC → Start.
- Fix warnings that mention your line numbers / signals; timing-constraint and settings warnings can usually be ignored.
- `.qsf` = pin assignments, `.sdc` = timing info, `.srf` = suppress useless warnings.
- HEX displays are **active-low** → `assign HEX0 = '1;` turns a display off; unused outputs must still be driven (otherwise warning / X in simulation).

##### Task 1.3 — Verilog design and simulation (mux2_1, mux4_1)
**Q:** Copy the project folder (lab1-1.3), follow the tutorial through section 7 to simulate `mux2_1` and `mux4_1`. Write a short plain-English explanation of what `mux4_1` accomplishes (its function, not a list of gates) and save a screenshot of the `mux4_1` simulation.
**Ans:**
- **mux2_1** = data selector: `out = i0` when `sel = 0`, `out = i1` when `sel = 1` → `out = i1·sel + i0·sel'`.
- **mux4_1** picks exactly one of four inputs: `{sel1, sel0}` = 00 → i00, 01 → i01, 10 → i10, 11 → i11.
- Built as a tree of three mux2_1: m0, m1 choose inside each pair with `sel0`, m chooses between the pairs with `sel1`.
- Testbench loops over all 64 combinations of `{sel1, sel0, i00, i01, i10, i11}`.
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab1_mux2_1.png|501]]
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab1_mux4_1.png|500]]
```systemverilog
module mux2_1(out, i0, i1, sel);
	output logic out;
	input logic i0, i1, sel;
	
	assign out = (i1 & sel) | (i0 & ~sel);
endmodule

module mux2_1_testbench();
	logic i0, i1, sel;
	logic out;
	mux2_1 dut (.out, .i0, .i1, .sel);
	initial begin
		sel=0; i0=0; i1=0; #10;
		sel=0; i0=0; i1=1; #10;
		sel=0; i0=1; i1=0; #10;
		sel=0; i0=1; i1=1; #10;
		sel=1; i0=0; i1=0; #10;
		sel=1; i0=0; i1=1; #10;
		sel=1; i0=1; i1=0; #10;
		sel=1; i0=1; i1=1; #10;
	end
endmodule
```
```systemverilog
module mux4_1(out, i00, i01, i10, i11, sel0, sel1);
	output logic out;
	input logic i00, i01, i10, i11, sel0, sel1;
	
	logic v0, v1;
	
	mux2_1 m0(.out(v0), .i0(i00), .i1(i01), .sel(sel0));
	mux2_1 m1(.out(v1), .i0(i10), .i1(i11), .sel(sel0));
	mux2_1 m (.out(out), .i0(v0), .i1(v1), .sel(sel1));
endmodule

module mux4_1_testbench();
	logic i00, i01, i10, i11, sel0, sel1;
	logic out;
	
	mux4_1 dut (.out, .i00, .i01, .i10, .i11, .sel0, .sel1);
	
	integer i;
	initial begin
		for(i=0; i<64; i++) begin
			{sel1, sel0, i00, i01, i10, i11} = i; #10;
		end
	end
endmodule
```

##### Task 2.1 — Multi-digit recognizer on the DE1
**Q:** Copy the folder (lab1-2.1). Finish the Quartus tutorial (load `mux2_1` on the board and test it with the switches). Then edit `DE1_SoC` to recognize the bottom two digits of your student ID: SW3–SW0 = bottom digit, SW7–SW4 = next digit (BCD, e.g. SW7 = 1 and SW6..SW4 = 0 → 8). Light LEDR[0] only for that 2-digit number. Simulate it and save a screenshot.
**Ans:** Digits **2** and **4** → `LEDR[0] = (SW[7:4] == 4'b0010) && (SW[3:0] == 4'b0100)`.
- Testbench sweeps all 256 values of `SW[7:0]`; LEDR[0] is high for exactly one value (0010_0100).
- Board demo: the two digits light the LED, no other combination does.
```systemverilog
// Top-level module that defines the I/Os for the DE-1 SoC board
module DE1_SoC (HEX0, HEX1, HEX2, HEX3, HEX4, HEX5, KEY, LEDR, SW);
	output logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
	output logic [9:0] LEDR;
	input  logic [3:0] KEY;
	input  logic [9:0] SW;

	mux2_1 m(.out(LEDR[0]), .i0(SW[0]), .i1(SW[1]), .sel(SW[9])); // SW[0]: light, SW[1] & SW[9]: light
	// Default: HEX displays off
	assign HEX0 = '1;
	assign HEX1 = '1;
	assign HEX2 = '1;
	assign HEX3 = '1;
	assign HEX4 = '1;
	assign HEX5 = '1;
endmodule
```
```systemverilog
// Top-level module that defines the I/Os for the DE-1 SoC board
module DE1_SoC (HEX0, HEX1, HEX2, HEX3, HEX4, HEX5, KEY, LEDR, SW);
	output logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
	output logic [9:0] LEDR;
	input  logic [3:0] KEY;
	input  logic [9:0] SW;

	// Default: HEX displays off
	assign HEX0 = '1;
	assign HEX1 = '1;
	assign HEX2 = '1;
	assign HEX3 = '1;
	assign HEX4 = '1;
	assign HEX5 = '1;
	
	// LEDR[0] = 1 only when SW[7:4] digit = 2 and SW[3:0] digit = 4
	assign LEDR[0]   = (SW[7:4] == 4'b0010) && (SW[3:0] == 4'b0100);
	assign LEDR[9:1] = '0;
endmodule

module DE1_SoC_testbench();
	logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
	logic [9:0] LEDR;
	logic [3:0] KEY;
	logic [9:0] SW;

	DE1_SoC dut (.HEX0, .HEX1, .HEX2, .HEX3, .HEX4, .HEX5, .KEY, .LEDR, .SW);
	// Try all combinations of inputs.
	integer i;
	initial begin
		KEY = 4'b0;
		SW[9] = 1'b0;
		SW[8] = 1'b0;
		for (i = 0; i < 256; i++) begin
			SW[7:0] = i; #10;
		end
	end
endmodule
```

##### Task 2.2 — Multi-level logic on the DE1 (Nordstrom UPC detector)
**Q:** Copy the folder (lab1-2.2). Nordstrom wants a return-desk detector. Six products, UPC code U P C, whether ever discounted, whether expensive (expensive items get a secret mark M when sold):

| Item | UPC | Discounted? | Expensive? |
| ---- | --- | ----------- | ---------- |
| Shoes | 000 | No | Yes |
| Costume Jewelry | 001 | No | No |
| Christmas Ornament | 011 | Yes | No |
| Business Suit | 100 | No | Yes |
| Winter Coat | 101 | Yes | Yes |
| Socks | 110 | Yes | No |

- Unused UPCs (010, 111) = don't care.
- **Discounted** light for discounted UPCs; **Stolen** light when an expensive item comes back **without** its mark (inexpensive + mark never happens → don't care).
- Design each output by hand with K-maps / Boolean algebra, write the Verilog, simulate, run on the board (SW9, SW8, SW7 = U, P, C; SW0 = M), then draw the schematic. Bonus: **fewest gates** (every gate counts 1, inverters included; only standard gates).

**Ans:**

| Stolen | UP=00 | UP=01 | UP=11 | UP=10 |
| ------ | ----- | ----- | ----- | ----- |
| CM=00  | 1 | X | 0 | 1 |
| CM=01  | 0 | X | X | 0 |
| CM=11  | X | X | X | 0 |
| CM=10  | 0 | 0 | X | 1 |
- Group the **0s** (POS): `M`, `P`, `U'C` → `Stolen = (M + P + U'C)' = NOR(M, P, U'C)`

| Discounted | UP=00 | UP=01 | UP=11 | UP=10 |
| ---------- | ----- | ----- | ----- | ----- |
| C=0        | 0 | X | 1 | 0 |
| C=1        | 0 | 1 | X | 1 |
- `Discounted = P + UC`
- Total **5 gates**: NOT, AND, NOR (Stolen) + AND, OR (Discounted).
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab1_2.2_schematic.png|550]]
```systemverilog
module DE1_SoC (HEX0, HEX1, HEX2, HEX3, HEX4, HEX5, KEY, LEDR, SW);
	output logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
	output logic [9:0] LEDR;
	input  logic [3:0] KEY;
	input  logic [9:0] SW;
	logic U, P, C, M;

	assign HEX0 = '1;
	assign HEX1 = '1;
	assign HEX2 = '1;
	assign HEX3 = '1;
	assign HEX4 = '1;
	assign HEX5 = '1;

	assign U = SW[9];
	assign P = SW[8];
	assign C = SW[7];
	assign M = SW[0];

	assign LEDR[1] = P | (U & C);          // Discounted
	assign LEDR[0] = ~(M | P | (~U & C));  // Stolen
	assign LEDR[9:2] = '0;
endmodule

module DE1_SoC_testbench();
	logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
	logic [9:0] LEDR;
	logic [3:0] KEY;
	logic [9:0] SW;

	DE1_SoC dut (.HEX0, .HEX1, .HEX2, .HEX3, .HEX4, .HEX5, .KEY, .LEDR, .SW);

	integer i;
	initial begin
		KEY = 4'b0;
		SW = 10'b0;
		for (i = 0; i < 16; i++) begin
			{SW[9], SW[8], SW[7], SW[0]} = i; #10;
		end
	end
endmodule
```

- K-map rules: groups of 1, 2, 4, 8, 16 cells, rectangles only, edges wrap, bigger is better, X can be 1 or 0, cells can be reused.

##### Task 3.1 — Seven-segment display
**Q:** Copy the folder (lab1-3.1). Enter the given RTL `seg7` module, then create a module that instantiates it twice: SW3–SW0 → HEX0, SW7–SW4 → HEX1.
**Ans:**
- `seg7` outputs 1 = segment on, but HEX is **active-low** → invert in the top level (`HEX0 = ~ones`), keep seg7 unchanged.
- Each digit: values 0–9 shown, 10–15 → `default: 7'bX` (don't care).
- Testbench: 16 values on SW[3:0] with tens = 0, then 16 values on SW[7:4] with ones = 0 (32 cases = demo).
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab1_seg7_map.png|260]]
```systemverilog
module seg7 (bcd, leds);
	input logic [3:0] bcd;
	output logic [6:0] leds;
	
	always_comb begin
		case (bcd)
			// Light: 6543210
			4'b0000: leds = 7'b0111111; // 0
			4'b0001: leds = 7'b0000110; // 1
			4'b0010: leds = 7'b1011011; // 2
			4'b0011: leds = 7'b1001111; // 3
			4'b0100: leds = 7'b1100110; // 4
			4'b0101: leds = 7'b1101101; // 5
			4'b0110: leds = 7'b1111101; // 6
			4'b0111: leds = 7'b0000111; // 7
			4'b1000: leds = 7'b1111111; // 8
			4'b1001: leds = 7'b1101111; // 9
			default: leds = 7'bX;
		endcase
	end
endmodule
```
```systemverilog
module DE1_SoC (HEX0, HEX1, HEX2, HEX3, HEX4, HEX5, KEY, LEDR, SW);
	output logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
	output logic [9:0] LEDR;
	input  logic [3:0] KEY;
	input  logic [9:0] SW;

	// HEX2-HEX5 off
	assign HEX2 = '1;
	assign HEX3 = '1;
	assign HEX4 = '1;
	assign HEX5 = '1;
	
	assign LEDR[9:0] = '0;

	// Two seg7 displays: SW[3:0] -> HEX0 (ones), SW[7:4] -> HEX1 (tens)
	logic [6:0] ones, tens;
	seg7 d0 (.bcd(SW[3:0]), .leds(ones));
	seg7 d1 (.bcd(SW[7:4]), .leds(tens));
	assign HEX0 = ~ones;   // active-low
	assign HEX1 = ~tens;
endmodule

module DE1_SoC_testbench();
	logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
	logic [9:0] LEDR;
	logic [3:0] KEY;
	logic [9:0] SW;

	DE1_SoC dut (.HEX0, .HEX1, .HEX2, .HEX3, .HEX4, .HEX5, .KEY, .LEDR, .SW);

	integer i;
	initial begin
		KEY = 4'b0;
		SW  = 10'b0;
		// ones digit: 16 values, tens digit = 0
		for (i = 0; i < 16; i++) begin
			SW[3:0] = i; #10;
		end
		SW[3:0] = 4'b0;
		// tens digit: 16 values, ones digit = 0
		for (i = 0; i < 16; i++) begin
			SW[7:4] = i; #10;
		end
	end
endmodule
```

##### Task 3.2 — UPC code to display (Fred's House of Useful Stuff)
**Q:** Copy the folder (lab1-3.2). Same UPC codes, on-sale and expensive markings as Task 2.2, but you choose 6 new products (expensive ones on "expensive" UPCs). Show a description of each product on HEX5–HEX0 so a swapped sticker is obvious. Write an RTL module (inputs U, P, C; up to six 7-bit outputs), simulate it, then a top level that instantiates the display and the Task 2.2 logic together. Unused UPCs → `default: … = 7'bx` (don't care); record what the board shows for them. Bonus: creative / readable display.
**Ans:**
- Products: SOFA 000, CUP 001, SOAP 011, OIL 100, FUEL 101, CAP 110.
- Same bit order as seg7 (bit 0 = top … bit 6 = middle), 1 = lit, top level inverts.
- "I" uses the two **left** vertical segments so it isn't read as "1".
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab1_3.2_upc_display.png|550]]
```systemverilog
module upc_display (U, P, C, h5, h4, h3, h2, h1, h0);
	input  logic U, P, C;
	output logic [6:0] h5, h4, h3, h2, h1, h0;

	always_comb begin
		case ({U, P, C})
			3'b000: {h5,h4,h3,h2,h1,h0} = {7'b1101101, 7'b0111111, 7'b1110001, 7'b1110111, 7'b0000000, 7'b0000000}; // SOFA
			3'b100: {h5,h4,h3,h2,h1,h0} = {7'b0111111, 7'b0110000, 7'b0111000, 7'b0000000, 7'b0000000, 7'b0000000}; // OIL
			3'b101: {h5,h4,h3,h2,h1,h0} = {7'b1110001, 7'b0111110, 7'b1111001, 7'b0111000, 7'b0000000, 7'b0000000}; // FUEL
			3'b001: {h5,h4,h3,h2,h1,h0} = {7'b0111001, 7'b0111110, 7'b1110011, 7'b0000000, 7'b0000000, 7'b0000000}; // CUP
			3'b011: {h5,h4,h3,h2,h1,h0} = {7'b1101101, 7'b0111111, 7'b1110111, 7'b1110011, 7'b0000000, 7'b0000000}; // SOAP
			3'b110: {h5,h4,h3,h2,h1,h0} = {7'b0111001, 7'b1110111, 7'b1110011, 7'b0000000, 7'b0000000, 7'b0000000}; // CAP
			default: {h5,h4,h3,h2,h1,h0} ={7'b0000000, 7'b0000000, 7'b0000000, 7'b0000000, 7'b0000000, 7'b0000000}; // 010, 111
		endcase
	end
endmodule

module upc_display_testbench();
	logic U, P, C;
	logic [6:0] h5, h4, h3, h2, h1, h0;

	upc_display dut (.U, .P, .C, .h5, .h4, .h3, .h2, .h1, .h0);

	integer i;
	initial begin
		for (i = 0; i < 8; i++) begin
			{U, P, C} = i; #10;
		end
	end
endmodule
```
> ⚠️ The handout asks for `default: ... = 'x` (don't care) for the unused UPCs 010 / 111.
```systemverilog
module DE1_SoC (HEX0, HEX1, HEX2, HEX3, HEX4, HEX5, KEY, LEDR, SW);
	output logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
	output logic [9:0] LEDR;
	input  logic [3:0] KEY;
	input  logic [9:0] SW;
	logic U, P, C, M;

	assign U = SW[9];
	assign P = SW[8];
	assign C = SW[7];
	assign M = SW[0];
	
	logic [6:0] h5, h4, h3, h2, h1, h0;
	upc_display disp (.U, .P, .C, .h5, .h4, .h3, .h2, .h1, .h0);

	assign HEX5 = ~h5;
	assign HEX4 = ~h4;
	assign HEX3 = ~h3;
	assign HEX2 = ~h2;
	assign HEX1 = ~h1;
	assign HEX0 = ~h0;
	
	assign LEDR[1] = P | (U & C);          // Discounted
	assign LEDR[0] = ~(M | P | (~U & C));  // Stolen
	assign LEDR[9:2] = '0;
endmodule

module DE1_SoC_testbench();
	logic [6:0] HEX0, HEX1, HEX2, HEX3, HEX4, HEX5;
	logic [9:0] LEDR;
	logic [3:0] KEY;
	logic [9:0] SW;

	DE1_SoC dut (.HEX0, .HEX1, .HEX2, .HEX3, .HEX4, .HEX5, .KEY, .LEDR, .SW);

	integer i;
	initial begin
		KEY = 4'b0;
		SW = 10'b0;
		for (i = 0; i < 16; i++) begin
			{SW[9], SW[8], SW[7], SW[0]} = i; #10;
		end
	end
endmodule
```
