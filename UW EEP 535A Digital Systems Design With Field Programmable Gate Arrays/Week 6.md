# Decoders, Encoders, Priority Encoders, Multiplexers

## 0. Midterm
- **Tuesday, Nov 24, in class**. Open books, open notes, **no electronics**.
- Covers everything **through Thursday, Nov 19**.

## 1. Standard Building Blocks
- **Multiplexer (MUX):** combine N sources onto 1 wire (select one input).
- **Encoder:** tell **which** input is active → binary ID.
- **Decoder:** binary → **one-of-N** wires (one-hot).

## 2. Decoder
- N inputs → **2^N outputs**, exactly **one** output is true (n-to-m, N:M, n x m decoder). e.g. 3:8 decoder: S2S1S0 = ABC → D0…D7.
- Each output is one **minterm** of the select bits:

| S1 S0 | D3 D2 D1 D0 |
| ----- | ----------- |
| 0 0   | 0 0 0 1 |
| 0 1   | 0 0 1 0 |
| 1 0   | 0 1 0 0 |
| 1 1   | 1 0 0 0 |
- `D0 = S1'S0'`, `D1 = S1'S0`, `D2 = S1S0'`, `D3 = S1S0`

![EEP535_W6_decoder_2to4|550](HW/Picture/EEP535_W6_decoder_2to4.png)
- **Enable (active high):** En = 0 → all outputs 0; En = 1 → normal decoder → `Di = En · mi`.
```systemverilog
module enDecoder2_4 (out, in, enable);
  output logic [3:0] out;
  input  logic [1:0] in;
  input  logic       enable;

  always_comb begin
    out = 4'b0000;             // default: nothing selected
    if (enable)
      out[in] = 1'b1;          // one-hot: bit "in" is 1
  end
endmodule
```

### Decoder expansion (4:16 from 2:4)
- First 2:4 decoder (S3S2) picks **which** second-level decoder is enabled; four 2:4 decoders (S1S0) pick the output inside the group → **5 decoders**.
![EEP535_W6_decoder_4to16|500](HW/Picture/EEP535_W6_decoder_4to16.png)

### Decoder as general logic
- A decoder already makes **every minterm** → `F = OR of the outputs where F = 1` (decoder + one OR gate = any function).
- Slide: `F = WXZ + YZ` with a 4:16 decoder (S3 S2 S1 S0 = W X Y Z).
  > ⚠️ The overbars in Week6-WEB.pdf are misplaced; worked below **as printed** — redo with the bars from class.
  - `WXZ` → 1101 (13), 1111 (15); `YZ` → 0011 (3), 0111 (7), 1011 (11), 1111 (15)
  - `F = D3 + D7 + D11 + D13 + D15` (one 5-input OR)

## 3. Encoder
- Inverse of a decoder: 2^N inputs (only **one** asserted) → N-bit ID of the active input.
- 4:2 encoder:

| D3 D2 D1 D0 | A1 A0 |
| ----------- | ----- |
| 0 0 0 1 | 0 0 |
| 0 0 1 0 | 0 1 |
| 0 1 0 0 | 1 0 |
| 1 0 0 0 | 1 1 |
- `A1 = D3 + D2`, `A0 = D3 + D1` (other input patterns never happen → don't care)
```systemverilog
module basicEncoder4_2 (out, in);
  output logic [1:0] out;
  input  logic [3:0] in;

  always_comb begin            // simulation check: input must be one-hot
    assert(in == 4'b0001 || in == 4'b0010
           || in == 4'b0100 || in == 4'b1000);
  end

  always_comb begin
    case (in)
      4'b0001: out = 2'd0;
      4'b0010: out = 2'd1;
      4'b0100: out = 2'd2;
      4'b1000: out = 2'd3;
      default: out = 2'bxx;    // illegal input → don't care
    endcase
  end
endmodule
```

### Priority encoder
- Two or more inputs active → **highest ID wins**; add **Valid** = at least one input active.

| D3 D2 D1 D0 | A1 A0 | Valid |
| ----------- | ----- | ----- |
| 0 0 0 0 | X X | 0 |
| 0 0 0 1 | 0 0 | 1 |
| 0 0 1 X | 0 1 | 1 |
| 0 1 X X | 1 0 | 1 |
| 1 X X X | 1 1 | 1 |
- `A1 = D3 + D2`
- `A0 = D3 + D2'·D1` (D1 only counts if D2 is off)
- `Valid = D3 + D2 + D1 + D0`

![EEP535_W6_priority_encoder|550](HW/Picture/EEP535_W6_priority_encoder.png)
```systemverilog
module priorityEncoder4_2 (out, in, valid);
  output logic [1:0] out;
  input  logic [3:0] in;
  output logic       valid;

  always_comb begin
    valid = 1'b1;
    if      (in[3]) out = 2'd3;   // highest priority first
    else if (in[2]) out = 2'd2;
    else if (in[1]) out = 2'd1;
    else if (in[0]) out = 2'd0;
    else begin
      out   = 2'bxx;              // nothing active
      valid = 1'b0;
    end
  end
endmodule
```
- `if / else if` order = priority. A plain `case` (basic encoder) has **no** priority.

## 4. Multiplexer (MUX)
- 2^N data inputs + N select lines → output = the **one** selected input.
- 4:1 MUX:

| S1 S0 | F |
| ----- | - |
| 0 0 | D0 |
| 0 1 | D1 |
| 1 0 | D2 |
| 1 1 | D3 |
- `F = S1'S0'·D0 + S1'S0·D1 + S1S0'·D2 + S1S0·D3` (decoder minterms AND data, then OR)

![EEP535_W6_mux_4to1|600](HW/Picture/EEP535_W6_mux_4to1.png)
```systemverilog
assign F = D[S];      // logic [3:0] D; logic [1:0] S;
```

### MUX expansion (16:1 from 4:1)
- Four 4:1 MUXes (S1S0) pick inside each group of 4, one 4:1 MUX (S3S2) picks the group → **5 MUXes**.
![EEP535_W6_mux_16to1|450](HW/Picture/EEP535_W6_mux_16to1.png)

### MUX as general logic
- **2^N:1 MUX, N variables on the selects:** data input i = F's value for minterm i (0 or 1) → the truth table is wired in.
- **2^(N−1):1 MUX:** put N−1 variables on the selects; each data input is a function of the last variable: **0, 1, Z or Z'**.
- Slide: `F = XYZ + YZ` with an 8:1 MUX (S2 S1 S0 = X Y Z), then with a 4:1 MUX (S1 S0 = X Y).
  > ⚠️ Overbars misplaced in the PDF; worked **as printed** (`XYZ + YZ = YZ`) — redo with the bars from class.
  - 8:1: inputs 3 (011) and 7 (111) = 1, all others = 0
  - 4:1: XY = 00 → `0`, 01 → `Z`, 10 → `0`, 11 → `Z`
  - Method for each XY pair: look at the two rows (Z = 0, Z = 1) → `00 → 0`, `11 → 1`, `01 → Z`, `10 → Z'`.
- Professor's version in class (handwritten): since `XYZ + YZ = YZ`, put **Y Z on the 4:1 selects** and the data inputs are just `0, 0, 0, 1` → F = YZ. The 8:1 version is exactly a **LUT** (look-up table) — this is how an FPGA implements any function.

![EEP535_W6_mux_logic|650](HW/Picture/EEP535_W6_mux_logic.png)

> 💡 Decoder = "which one" → one-hot. Encoder = one-hot → "which one". MUX = select one data line. Decoder + OR or a MUX alone can build **any** function.
