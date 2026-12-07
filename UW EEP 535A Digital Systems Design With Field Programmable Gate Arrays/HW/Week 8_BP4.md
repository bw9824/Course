# Week 8 – BP4: True Dual-Port RAM in SystemVerilog

> **Context.** Week 8 covered memories: ROM, single-port RAM, **simplified dual-port** RAM (one write port + one read port), register files and FIFOs. A **true dual-port** RAM has two complete ports, A and B. Each port has its own address, write enable, write data and read data, and both can read or write in the same clock. FPGA block RAM (M10K on the DE1-SoC) supports this mode.

## Question
Write a parameterized true dual-port RAM (address width A = 4, data width D = 8) with registered (synchronous) reads. Define what happens when both ports access the same address in the same clock.

## Answer

### Collision policy (must be decided explicitly)
| Same-clock case | Memory gets | dout_a | dout_b |
|---|---|---|---|
| A writes, B writes, same address | **din_a** (A wins) | din_a | din_a |
| A writes, B reads same address | din_a | din_a | din_a (write-through) |
| B writes, A reads same address | din_b | din_b (write-through) | din_b |
| Different addresses | each port independent | | |

A read during a write returns the **new** data ("write-first" / bypass), the same bypass idea as the simplified dual-port RAM in lecture.

### Code
```systemverilog
module RAM_dual_port #(parameter A = 4, D = 8)
                     (clk, we_a, addr_a, din_a, dout_a,
                           we_b, addr_b, din_b, dout_b);
    input  logic         clk;
    input  logic         we_a, we_b;          // write enables
    input  logic [A-1:0] addr_a, addr_b;      // one address per port
    input  logic [D-1:0] din_a, din_b;        // write data per port
    output logic [D-1:0] dout_a, dout_b;      // registered read data per port

    logic [D-1:0] RAM [0:2**A-1];

    always_ff @(posedge clk) begin
        // ---------------- writes ----------------
        if (we_b) RAM[addr_b] <= din_b;
        if (we_a) RAM[addr_a] <= din_a;       // written last: A wins on a collision

        // ---------------- port A read ----------------
        if (we_a)                              dout_a <= din_a;        // own write
        else if (we_b && (addr_b == addr_a))   dout_a <= din_b;        // B writes A's address
        else                                   dout_a <= RAM[addr_a];

        // ---------------- port B read ----------------
        if (we_a && (addr_a == addr_b))        dout_b <= din_a;        // A wins the collision
        else if (we_b)                         dout_b <= din_b;        // own write
        else                                   dout_b <= RAM[addr_b];
    end  // always_ff
endmodule
```

### How it works
- `RAM [0:2**A-1]` = 16 words × 8 bits.
- **Two non-blocking writes to the same element in one `always_ff`:** the later assignment wins. Writing port A **after** port B is what makes A win a collision.
- `dout_a` / `dout_b` are assigned inside `always_ff`, so reads are **synchronous**: data appears one clock after the address. This matches block RAM, so Quartus can map it to M10K.
- The `if / else if` chains implement the bypass table above. Without them a read in the same clock as a write would return the **old** data, because `RAM[...]` updates only at the end of the time step.

### Test ideas
1. Write different addresses on A and B in the same clock, then read both back.
2. A and B write the same address → memory and both outputs = din_a.
3. A writes while B reads the same address → dout_b = din_a in the next clock.
