# Lab 2 — Sequential Logic: Hazard Lights, Tug of War, CyberWar
Due Sun 11/1/2026 (report PDF + zip of all code on Canvas), demo by 11/7.
- Every FSM = 3 parts: `enum` states + `always_comb` next state, output (`assign` / `always_comb`), `always_ff` with **synchronous reset**.
- Clock: `clock_divider` = 32-bit counter, `div_clk[i] = 50 MHz / 2^(i+1)` (`[25]` ≈ 0.75 Hz, `[15]` ≈ 763 Hz).
- `clkSelect`: `CLOCK_50` for **ModelSim**, `div_clk[whichClock]` for **board** → switch the comment every time !!!
- Size = (DE1_SoC ALUTs + registers) − (clock_divider ALUTs + registers), from *Analysis & Synthesis → Resource Utilization by Entity*.
- KEY buttons are **active-low** (1 = released) → invert once in the top level: `reset = ~KEY[0]`, `~KEY[3]`.

##### Task 1.1 — Simple FSM (practice)
- Copy the handout's `simple` FSM (`none → got_one → got_two`, out = 1 after two 1s in a row), `clock_divider`, `DE1_SoC` + testbench; simulate on `CLOCK_50`.
- Gives the 3-part FSM template used in every later task.

##### Task 1.2 — Hazard Lights
**Q:** Wind indicators for Sea-Tac runways. Inputs SW[1:0] = wind, 3 LEDs show a repeating pattern, reset while KEY[0] is held.

| SW[1:0] | Meaning | LEDR[2:0] (repeats) |
| ------- | ------- | ------------------- |
| 00 | Calm | 101 → 010 |
| 01 | Right to left | 001 → 010 → 100 |
| 10 | Left to right | 100 → 010 → 001 |

Requirements: switches never both true, may change mid-pattern; RTL with `if` / `case`; FSM in `hazard_lights.sv`; bonus = smallest circuit.
**Ans:**
- Only 4 patterns ever appear → **state = LED pattern** (OUT 101, CENTER 010, RIGHT 001, LEFT 100) → `lights = ps`, no output logic, only 3 DFFs.
- Every state needs an arrow for every switch setting (switches change mid-pattern). Reset → CENTER.
- Size = (30 + 29) − (26 + 26) = **7** (4 ALUTs + 3 registers).
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab2_hazard_state.png|550]]
```systemverilog
module hazard_lights (clk, reset, wind, lights);
	input  logic       clk, reset;
	input  logic [1:0] wind;
	output logic [2:0] lights;

	// State variables: encoding = LED pattern
	enum logic [2:0] { OUT    = 3'b101,   // outer two lights on
	                   CENTER = 3'b010,   // center light on
	                   RIGHT  = 3'b001,   // right light on
	                   LEFT   = 3'b100    // left light on
	                 } ps, ns;

	// Next-state logic
	always_comb begin
		case (wind)
			2'b01: begin                     // right to left: 001 -> 010 -> 100
				case (ps)
					RIGHT:   ns = CENTER;
					CENTER:  ns = LEFT;
					LEFT:    ns = RIGHT;
					default: ns = RIGHT;     // from OUT, start the R->L pattern
				endcase
			end
			2'b10: begin                     // left to right: 100 -> 010 -> 001
				case (ps)
					LEFT:    ns = CENTER;
					CENTER:  ns = RIGHT;
					RIGHT:   ns = LEFT;
					default: ns = LEFT;      // from OUT, start the L->R pattern
				endcase
			end
			default: begin                   // calm (00, and the impossible 11)
				if (ps == CENTER) ns = OUT;  // 010 -> 101
				else              ns = CENTER; // 101, 001, 100 -> 010
			end
		endcase
	end

	// Output logic: the state is the pattern
	assign lights = ps;

	// DFFs (synchronous reset; holding reset keeps the FSM in CENTER)
	always_ff @(posedge clk) begin
		if (reset)
			ps <= CENTER;
		else
			ps <= ns;
	end
endmodule

```

##### Task 2.1 — Tug of War
**Q:** 2-player game on LEDR9…LEDR1 (LEDR0 unused). Start: only LEDR5 lit, HEX0 blank. KEY[0] (player 1) moves the light right, KEY[3] (player 2) moves it left. Light pushed off an end → that player wins, HEX0 shows 1 / 2, game freezes until SW9 reset.
Requirements: run directly on `CLOCK_50`; light moves **once per press**, right when pressed; **metastability: 2 DFFs in series** on each KEY; don't build one big FSM.
**Ans:** Break into small FSMs:

| Module | Type | # | Role |
| ------ | ---- | - | ---- |
| synchronizer | 2 DFFs | 2 | metastability fix for ~KEY[0], ~KEY[3] |
| userInput | FSM, 2 states | 2 | one-cycle pulse per press (edge detector) |
| normalLight | FSM, 2 states | 8 | one LED, resets OFF |
| centerLight | FSM, 2 states | 1 | LEDR5, resets ON |
| victory | FSM, 3 states | 1 | detect win, freeze, drive HEX0 |
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab2_tug_block.png|750]]
- synchronizer: first DFF may go metastable, second gives it a full clock period to settle.
```systemverilog
module synchronizer (clk, in, out);
	input  logic clk, in;
	output logic out;

	logic q1; // output of the first DFF (may be metastable)

	always_ff @(posedge clk) begin
		q1  <= in;  // DFF 1
		out <= q1;  // DFF 2
	end
endmodule

```
- userInput: `out = (ps == RELEASED) & in` → 1 only in the first cycle of a press.
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab2_userInput_state.png|400]]
```systemverilog
module userInput (clk, reset, in, out);
	input  logic clk, reset;
	input  logic in;   // synchronized button, 1 = pressed
	output logic out;  // 1 for one cycle per press

	// State variables
	enum logic { RELEASED, HELD } ps, ns;

	// Next-state logic
	always_comb begin
		case (ps)
			RELEASED: if (in) ns = HELD;
			          else    ns = RELEASED;
			HELD:     if (in) ns = HELD;
			          else    ns = RELEASED;
			default:          ns = RELEASED;
		endcase
	end

	// Output logic: only the first cycle of a press
	assign out = (ps == RELEASED) & in;

	// DFFs
	always_ff @(posedge clk) begin
		if (reset)
			ps <= RELEASED;
		else
			ps <= ns;
	end
endmodule

```
- normalLight / centerLight: arrive `NR·L·R' + NL·R·L'`, leave `L ⊕ R` (both pressed = cancel). End lights tie the missing neighbor to 0 → after a win all lights are OFF and stay OFF (frozen).
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab2_light_state.png|550]]
```systemverilog
module normalLight (Clock, Reset, L, R, NL, NR, lightOn);
	input logic Clock, Reset;

	// L is true when left key is pressed, R is true when the right key
	// is pressed, NL is true when the light on the left is on, and NR
	// is true when the light on the right is on.
	input logic L, R, NL, NR;

	// when lightOn is true, the normal light should be on.
	output logic lightOn;

	// State variables
	enum logic { OFF, ON } ps, ns;

	// Next-state logic
	always_comb begin
		case (ps)
			// The light leaves me when exactly one player presses.
			// (Both pressing at once cancels out.)
			ON:  if (L ^ R) ns = OFF;
			     else       ns = ON;
			// The light arrives from my right neighbor when L is pressed,
			// or from my left neighbor when R is pressed.
			OFF: if ((NR & L & ~R) | (NL & R & ~L)) ns = ON;
			     else                               ns = OFF;
			default: ns = OFF;
		endcase
	end

	// Output logic
	assign lightOn = (ps == ON);

	// DFFs
	always_ff @(posedge Clock) begin
		if (Reset)
			ps <= OFF;   // normal lights start off
		else
			ps <= ns;
	end
endmodule

```
- victory: P1 wins = `LEDR[1] & R & ~L`, P2 wins = `LEDR[9] & L & ~R`; P1WIN / P2WIN loop to themselves.
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab2_victory_state.png|400]]
```systemverilog
module victory (clk, reset, L, R, leftEnd, rightEnd, hex);
	input  logic       clk, reset;
	input  logic       L, R;       // one-cycle button presses
	input  logic       leftEnd;    // LEDR[9] is lit
	input  logic       rightEnd;   // LEDR[1] is lit
	output logic [6:0] hex;        // HEX0, active-low

	// State variables
	enum logic [1:0] { NONE, P1WIN, P2WIN } ps, ns;

	// Next-state logic
	always_comb begin
		case (ps)
			NONE: if (rightEnd & R & ~L)     ns = P1WIN;
			      else if (leftEnd & L & ~R) ns = P2WIN;
			      else                       ns = NONE;
			P1WIN:   ns = P1WIN;   // game frozen until reset
			P2WIN:   ns = P2WIN;
			default: ns = NONE;
		endcase
	end

	// Output logic (7-segment, active-low: 0 = segment on)
	always_comb begin
		case (ps)
			P1WIN:   hex = 7'b1111001; // "1"
			P2WIN:   hex = 7'b0100100; // "2"
			default: hex = 7'b1111111; // blank
		endcase
	end

	// DFFs
	always_ff @(posedge clk) begin
		if (reset)
			ps <= NONE;
		else
			ps <= ns;
	end
endmodule

```
- Top level: `~KEY → synchronizer → userInput → R / L`; 9 lights chained with NL / NR; `victory(.leftEnd(LEDR[9]), .rightEnd(LEDR[1]))`; `reset = SW[9]`.
- Size (no clock divider) = 18 ALUTs + 17 registers = **35**.

##### Task 3.1 — CyberWar
**Q:**
1. **Point counters:** replace "winner" with a 3-bit counter per player (0..7, +1 per win) driving a 7-seg per player; a win restarts only the playfield, SW9 resets playfield + scores.
2. **LFSR:** N DFFs in a chain, DFF1 input = XNOR of 2+ outputs; never enters all-1s. Draw the state diagrams of the 3-bit and 4-bit LFSRs, then build a 10-bit LFSR using the Appendix B taps.
3. **Comparator:** 10-bit unsigned, TRUE if A > B.
4. **CyberPlayer:** computer plays KEY[3]; run everything on `divided_clocks[15]` (~768 Hz); press when `{0, SW[8:0]} > LFSR`; computer press bypasses synchronizer + userInput (already synchronous), user KEY[0] still goes through both.

**Ans:**
- counter3 saturates at 7 (a finished game can't look like a reset).
```systemverilog
module counter3 (clk, reset, inc, count);
	input  logic       clk, reset;
	input  logic       inc;     // one-cycle "this player won a point"
	output logic [2:0] count;   // current score

	always_ff @(posedge clk) begin
		if (reset)
			count <= 3'd0;
		else if (inc && count != 3'd7)
			count <= count + 3'd1;
	end
endmodule

```
```systemverilog
module scoreDisplay (score, hex);
	input  logic [2:0] score;
	output logic [6:0] hex;

	always_comb begin
		case (score)
			3'd0: hex = 7'b1000000;
			3'd1: hex = 7'b1111001;
			3'd2: hex = 7'b0100100;
			3'd3: hex = 7'b0110000;
			3'd4: hex = 7'b0011001;
			3'd5: hex = 7'b0010010;
			3'd6: hex = 7'b0000010;
			3'd7: hex = 7'b1111000;
			default: hex = 7'b1111111;
		endcase
	end
endmodule

```
- 3-bit LFSR `Q1 ← XNOR(Q2,Q3)`: 000 → 100 → 110 → 011 → 101 → 010 → 001 → 000 (7 states); 111 → 111 (lock-up).
- 4-bit LFSR `Q1 ← XNOR(Q3,Q4)`: 15 states from 0000, 1111 locks up. → N-bit LFSR period = **2^N − 1** (10-bit: 1023).
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab2_lfsr3_state.png|350]]
![[personal_note/美國留學 & 生活/UW/課程/EEP 535 A/Picture/EEP535_Lab2_lfsr4_state.png|400]]
```systemverilog
module lfsr10 (clk, reset, q);
	input  logic        clk, reset;
	output logic [10:1] q;   // q[1] = Q1 ... q[10] = Q10

	logic feedback;
	assign feedback = ~(q[10] ^ q[7]);   // XNOR of taps 10 and 7

	always_ff @(posedge clk) begin
		if (reset)
			q <= '0;
		else
			q <= {q[9:1], feedback};     // shift: Q(i+1) <= Q(i), Q1 <= feedback
	end
endmodule


module comparator10 (A, B, out);
	input  logic [9:0] A, B;
	output logic       out;

	assign out = (A > B);
endmodule

```
- Top level changes:
```systemverilog
assign clkSelect = div_clk[whichClock];   // whichClock = 15, ~763 Hz (CLOCK_50 in ModelSim)
lfsr10       rng (.clk(clkSelect), .reset(reset), .q(lfsr_out));
comparator10 cmp (.A({1'b0, SW[8:0]}), .B(lfsr_out), .out(L));   // computer = L, no sync / userInput
assign p1Point    = LEDR[1] & R & ~L;    // you push it off the right end
assign p2Point    = LEDR[9] & L & ~R;    // computer pushes it off the left end
assign fieldReset = reset | p1Point | p2Point;   // a point restarts only the playfield
counter3 cnt1 (.clk(clkSelect), .reset(reset), .inc(p1Point), .count(score1));   // HEX0
counter3 cnt2 (.clk(clkSelect), .reset(reset), .inc(p2Point), .count(score2));   // HEX5
```
- Difficulty: computer presses ≈ SW[8:0] / 1024 of cycles ≈ **0.75 × SW[8:0] per second** (SW0 → 0.75/s, SW4 → 12/s).
- Size = (99 + 44) − (16 + 16) = **111** (clock divider keeps only 16 bits: Quartus removes unused bits above `[15]`).

##### Lessons
- ModelSim "Combine Signals" reverses bit order if selected LSB first → select MSB first or `add wave {LEDR[2:0]}`.
- Grid offset 50 / period 100 → tick lines on rising edges; toggle leaf names for short signal names.
- Forgetting `clkSelect` → flat waveform in ModelSim, or lights too fast to see on the board.
- Draw the state diagram first: each circle → a `case` branch, each arrow → an `if`.
