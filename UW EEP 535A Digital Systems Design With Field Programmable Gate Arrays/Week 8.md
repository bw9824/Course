# Memories: ROM, RAM, Register File, FIFO

> Context: Week 7 introduced the **datapath / control** split. Almost every datapath needs storage that is bigger than a few registers, so Week 8 looks at the memory blocks an FPGA design uses and how to write them in SystemVerilog. The midterm (Tue Nov 24, 4:30–6:20, open book/notes) was announced at the start of this lecture.

## 1. Motivation: RAM Example
Goal: play a programmable **32-picture animation** on one 7-segment display.
- A **5-bit up counter** (enabled by Start, stepping on a slow clock) produces the address 0…31.
- A **32 × 7 memory** stores one picture per word (7 bits = segments L0…L6).
- The memory output drives the display, so each clock shows the next picture. Changing the animation = changing the memory contents, not the logic.

![EEP535_W8_ram_animation|650](HW/Picture/EEP535_W8_ram_animation.png)

## 2. Describing Memory in SystemVerilog
```systemverilog
module memory16x6 (data_out, data_in, addr, we, clk);
  output logic [5:0] data_out;
  input  logic [5:0] data_in;
  input  logic [3:0] addr;          // 16 words → 4 address bits
  input  logic       we, clk;
  logic [5:0] mem [15:0];           // 16 words, each 6 bits wide
  always_ff @(posedge clk) begin
    data_out <= mem[addr];          // synchronous read
    if (we) mem[addr] <= data_in;   // synchronous write
  end
endmodule
```
- `logic [5:0] mem [15:0]`: the **packed** dimension `[5:0]` is the word width, the **unpacked** dimension `[15:0]` is the number of words.
- Because the read is inside `always_ff`, `data_out` appears **one clock after** the address (this is why Lab 3's binary search needed a WAIT state).

## 3. Memory Module Characteristics
| Property | Meaning |
|---|---|
| **Width (W)** | bits per word |
| **Depth (D)** | number of words → needs log₂D address bits |
| **Ports** | how many independent read/write "channels" |
| **Synchronicity** | is a port's read/write controlled by the clock? |
| **Address independence** | do read and write use the same or separate addresses? |
- Notation **D × W**, e.g. a "32 × 4 RAM" = 32 words of 4 bits, 5-bit address.

## 4. Memory Type #1: ROM
- **Read-only**, purely **combinational**: output depends only on the address.
- FPGAs have no real ROM; it is emulated by combinational logic (LUTs) or by a RAM with write disabled. Only practical for **small tables**.
```systemverilog
module ROM_case (addr, data);            // 7-segment decoder as a ROM
  input  logic [3:0] addr;
  output logic [6:0] data;
  always_comb
    case (addr)        //   L6543210
      4'h0: data = 7'b1000000;
      4'h1: data = 7'b1111001;
      4'h2: data = 7'b0100100;
      // ...
      4'hF: data = 7'b0001110;
    endcase
endmodule
```
### Reading contents from a file
- `$readmemb("file.txt", array)` (binary) / `$readmemh` (hex) load whitespace-separated values into an array, so you can change the table without editing the code.
```systemverilog
logic [6:0] ROM [0:15];                  // (!) unpacked dimension order = file order
initial $readmemb("seg7decode.txt", ROM); // 1st value → ROM[0], 2nd → ROM[1], …
assign data = ROM[addr];
```
- Watch the **array dimensions** and the **order** of values in the file (professor's note: the first value in the file goes to index 0).

## 5. Memory Type #2: RAM
- **Random-access**: read or write any address directly (vs sequential like a tape/disk).
- **SRAM** stores bits in flip-flops (fast, expensive) — CPU registers, caches. **DRAM** uses capacitors that must be refreshed (dense, cheap) — main memory (SDRAM).

### Synchronous single-port RAM
One address for both read and write.
```systemverilog
module RAM_single #(parameter A, D) (clk, wren, addr, din, dout);
  input  logic clk, wren;
  input  logic [A-1:0] addr;
  input  logic [D-1:0] din;
  output logic [D-1:0] dout;
  logic [D-1:0] RAM [0:2**A-1];
  always_ff @(posedge clk) begin
    if (wren) begin
      RAM[addr] <= din;
      dout      <= din;          // write-through: show what was written
    end else
      dout      <= RAM[addr];
  end
endmodule
```

### Simplified synchronous dual-port RAM (1 write port + 1 read port)
Separate `addr_w` and `addr_r` (this is the Lab 3 Task 1.4 IP RAM).
```systemverilog
always_ff @(posedge clk) begin
  if (wren) begin
    RAM[addr_w] <= din_w;
    dout_r <= (addr_r == addr_w) ? din_w : RAM[addr_r];   // read-during-write bypass
  end else
    dout_r <= RAM[addr_r];
end
```
- Professor's note: when reading and writing the **same** address in one clock, forward `din_w` so the read sees the new data.

### True synchronous dual-port RAM
Two full ports (`wren_a/addr_a/din_a/dout_a` and `…_b`); each can read **or** write. Bonus BP4: write its SystemVerilog (see `RAM_dual_port.sv` and BP4 in the HW folder: both ports can write; on a same-address collision port A wins, and each port's `dout` forwards the newest data written to its address).

## 6. Memory Type #3: Register File
- A small array of registers: **1 write port**, **1+ read ports**, addresses select the targets, plus a write enable. Used in CPUs (e.g. 16 × 64-bit with RW, RA, RB, busW, busA, busB).
- Hardware for a 4 × 8-bit register file with 1 read port (professor redrew this in class):
  - **Write:** a decoder/demux on `w_addr` (gated by `w_en`) enables exactly one register; `w_data` goes to every register's D.
  - **Read:** a 4:1 mux on `r_addr` picks one register → `r_data` (combinational = **asynchronous read**).

![EEP535_W8_register_file|600](HW/Picture/EEP535_W8_register_file.png)
```systemverilog
logic [7:0] regs [0:3];
always_ff @(posedge clk) if (w_en) regs[w_addr] <= w_data;
assign r_data = regs[r_addr];                       // async read
```
- **2 read ports:** add a second mux and `r_addr1` → `assign r_data1 = regs[r_addr1];`.
- **Synchronous read:** register the output (`always_ff … r_data <= regs[r_addr];`) — hardware adds a DFF after the mux; data appears one clock later (professor: "`assign` → move into `always_ff`").

## 7. Memory Type #4: FIFO Buffer
- **First-In First-Out**: elements are read in the order they were written; limited capacity → **full** / **empty** flags. Used for synchronization and communication buffers (UART, disk, network).
- Interface: `wr` + `w_data` write to the **tail**; `rd` reads from the **head** onto `r_data`; status `empty`, `full`. A FIFO has **no visible address**.
- It is a **controller (FSM) + datapath (register file)** — the Week 7 split again.

### Read configurations
| | FWFT (First Word Fall Through) | Standard |
|---|---|---|
| Read | asynchronous — head word is always on `r_data` | synchronous — head word appears the clock **after** `rd` |
| `rd` acts like | "remove" | "request" |
- FWFT → standard: put a register (enabled by `rd`) on the output.

![EEP535_W8_fwft_to_standard|550](HW/Picture/EEP535_W8_fwft_to_standard.png)

### Circular queue implementation
- `rd_ptr` = head (first valid word), advances on `rd`; `wr_ptr` = tail (first empty slot), advances on `wr`. Both wrap around.
- **Empty and full both have `rd_ptr == wr_ptr`**, so two extra flip-flops (`empty`, `full`) are needed to tell them apart.

![EEP535_W8_fifo_circular|750](HW/Picture/EEP535_W8_fifo_circular.png)

### FIFO controller next-state logic (professor's filled-in table)
| rd wr | rd_ptr | wr_ptr | empty | full |
|---|---|---|---|---|
| 0 0 | no change | no change | no change | no change |
| 0 1 (write) | — | +1 if not full | 0 | 1 if new wr_ptr == rd_ptr |
| 1 0 (read) | +1 if not empty | — | 1 if new rd_ptr == wr_ptr | 0 |
| 1 1 | +1 | +1 | no change | no change |
```systemverilog
always_comb begin
  rd_ptr_next = rd_ptr; wr_ptr_next = wr_ptr;          // defaults = keep
  empty_next  = empty;  full_next   = full;
  case ({rd, wr})
    2'b11: begin rd_ptr_next = rd_ptr + 1'b1; wr_ptr_next = wr_ptr + 1'b1; end
    2'b10: if (~empty) begin
             rd_ptr_next = rd_ptr + 1'b1; full_next = 0;
             if (rd_ptr_next == wr_ptr) empty_next = 1;
           end
    2'b01: if (~full) begin
             wr_ptr_next = wr_ptr + 1'b1; empty_next = 0;
             if (wr_ptr_next == rd_ptr) full_next = 1;
           end
    2'b00: ;                                             // no change
  endcase
end
// reset: wr_ptr = rd_ptr = 0, full = 0, empty = 1
```
### Top level
```systemverilog
assign w_en = wr & (~full | rd);       // only write when not full (or a read frees a slot)
fifo_ctrl #(A_WIDTH)          control (.*);
reg_file  #(D_WIDTH, A_WIDTH) mem     (.*);   // w_addr = wr_ptr, r_addr = rd_ptr
```

> 💡 Summary: ROM = constant table (combinational). RAM = read/write storage, usually synchronous (1-clock read latency). Register file = small, fast, async read, multiple read ports. FIFO = RAM/register file + pointer controller, no addresses exposed.
