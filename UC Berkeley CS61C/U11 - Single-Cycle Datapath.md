# U11 - Single-Cycle Datapath

## Big Picture
- **Processor = datapath + control.** Datapath holds/moves data; control tells it what to do.
- **Single-cycle CPU**: each instruction completes in **one (long) clock cycle**.
- Build it **incrementally**: support `add`, then extend for `addi`, `lw`, `sw`, branches, jumps, `lui`/`auipc`.

---

## 1. Five Phases of Execution
| # | Phase | What happens | Hardware |
|---|---|---|---|
| 1 | **IF** – Instruction Fetch | inst = IMEM[PC]; PC + 4 | PC reg, IMEM, adder |
| 2 | **ID** – Decode / Register Read | read rs1, rs2; generate immediate | RegFile, ImmGen, Control |
| 3 | **EX** – Execute | ALU op / address calc / branch compare | ALU, Branch Comp |
| 4 | **MEM** – Memory | load / store | DMEM |
| 5 | **WB** – Write Back | write result to rd | RegFile write port |
- Not every instruction uses every phase (e.g., `add` skips MEM; `sw` skips WB) — but in single-cycle, the clock must fit the **slowest** (`lw`).

## 2. State Elements
| Element | Read | Write |
|---|---|---|
| PC | combinational | rising edge |
| RegFile (32×32, 2R1W) | combinational (`rs1`, `rs2` → `R[rs1]`, `R[rs2]`) | edge, when `RegWEn` |
| IMEM | combinational (ROM-like) | — |
| DMEM | combinational read | edge, when `MemRW = Write` |
- Idealized memories (single-cycle access) — real ones are caches (→ [[U14 - Caches I Direct-Mapped]]).

## 3. Building Up the Datapath
### Step 1: R-type (`add rd, rs1, rs2`)
```
PC ─► IMEM ─inst─► RegFile (rs1, rs2) ─► ALU ─► RegFile[rd]
 └─► +4 ─► PC
```
- Control: `RegWEn = 1`, `ALUSel = add/sub/...` (from funct3 + inst[30]).

### Step 2: I-type arithmetic (`addi`)
- Add **ImmGen** (inst[31:20] sign-extended) and a mux on ALU input B: **`BSel`** (Reg / Imm).

### Step 3: Loads (`lw`)
- ALU computes address `R[rs1] + imm` → DMEM → need write-back mux **`WBSel`** (ALU / Mem).
- Byte/half loads need an extra unit to select and sign/zero-extend.

### Step 4: Stores (`sw`)
- ImmGen gains S-format (`ImmSel`). DMEM write data = `R[rs2]`. `MemRW = Write`, `RegWEn = 0`.

### Step 5: Branches (`beq`, `blt`, …)
- Need **Branch Comparator**: inputs `R[rs1]`, `R[rs2]`, `BrUn` → outputs `BrEq`, `BrLT`.
- Target = `PC + imm` → ALU input A needs a mux **`ASel`** (Reg / PC).
- PC mux **`PCSel`**: PC + 4 or ALU result.

### Step 6: Jumps (`jalr`, `jal`)
- `rd = PC + 4` → WBSel gains a third input: **PC + 4**.
- `jalr`: PC = R[rs1] + imm (ALU, ASel = Reg). `jal`: PC = PC + imm (ASel = PC, J-format imm).

### Step 7: Upper immediates
- `lui`: ALU passes B through (`ALUSel = B`). `auipc`: A = PC, B = imm, add.

## 4. Final Datapath (CS61C version)
```
          ┌──────────────── PCSel ───────────────┐
          ▼                                       │
  ┌──►[MUX]──► PC ──► IMEM ──inst──┬────► Control Logic ──► all *Sel / *En signals
  │      ▲      │                  │
  │    PC+4 ◄─[+4]                 ├─► RegFile ─ R[rs1] ─┬─►[ASel MUX]─┐
  │                                │    ▲        R[rs2] ─┼─►[BSel MUX]─┼─► ALU ─┬─► DMEM addr
  │                                │    │                │      ▲      │        │
  │                                └─► ImmGen ───────────┼──────┘      │        │  R[rs2] ─► DMEM wdata
  │                                     (ImmSel)         └─► Branch Comp ─► BrEq, BrLT
  │                                     │                                │
  │                         [WBSel MUX] ◄── DMEM rdata / ALU / PC+4 ◄────┘
  │                                     └──► RegFile write (rd, RegWEn)
  └───────────────────────── ALU result (branch / jump target) ──────────┘
```
| Signal | Purpose |
|---|---|
| `PCSel` | PC+4 / ALU |
| `ImmSel` | I / S / B / U / J |
| `RegWEn` | write rd? |
| `BrUn` | unsigned compare |
| `BrEq`, `BrLT` | comparator outputs → control |
| `ASel` | R[rs1] / PC |
| `BSel` | R[rs2] / imm |
| `ALUSel` | add, sub, and, or, …, pass-B |
| `MemRW` | read / write DMEM |
| `WBSel` | Mem / ALU / PC+4 |
- Control values per instruction → [[U12 - Control Logic]].

## 5. Timing
Example delays: t_clk-q = 30 ps, IMEM = 200, RegFile read = 100, ALU = 200, DMEM = 200, mux / setup ≈ 20–30.

| Instr | IF | ID | EX | MEM | WB | Total (≈) |
|---|---|---|---|---|---|---|
| add | 200 | 100 | 200 | — | 100 | 600 ps |
| beq | 200 | 100 | 200 | — | — | 500 ps |
| **lw** | 200 | 100 | 200 | 200 | 100 | **800 ps** ← critical path |
| sw | 200 | 100 | 200 | 200 | — | 700 ps |
- Clock must be ≥ 800 ps (+ overhead) → **f ≈ 1.25 GHz max**, and every instruction pays it. Wasteful → pipelining ([[U13 - Pipelining and Hazards]]).

## 6. Performance: Iron Law
**Time / Program = (Instructions / Program) × (Cycles / Instruction) × (Time / Cycle)**
| Factor | Affected by |
|---|---|
| Instructions / Program | algorithm, compiler, ISA |
| CPI | microarchitecture (pipeline, stalls, superscalar) |
| Time / Cycle | critical path, technology, pipeline depth |
- Single-cycle: CPI = 1 but long cycle. Pipelined: CPI ≈ 1 (+ stalls) with a much shorter cycle.

> 💡 Proj 3: build each block (ALU, RegFile, ImmGen, Branch Comp) as Logisim subcircuits first; test with the provided harness; then wire the datapath; then control. Writing the same CPU later in SystemVerilog is a great resume project.
