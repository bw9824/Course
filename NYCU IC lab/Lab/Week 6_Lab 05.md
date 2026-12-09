# Week 6 – Lab 05: Matrix Convolution, Max Pooling, Transposed Convolution (CAD)

> **Context.** The memory lab (★★★★; 2023 Fall 1de pass rate ~49 %, the lowest of the regular labs). 16 images + 16 kernels don't fit in registers at reasonable area, so you **must** generate SRAM with the memory compiler (Lecture 05). FOM = **Area² × Total latency**, so area counts twice. This circuit is also reused for the APR lab (Lab12), so a clean SRAM interface pays off later.
> Sources: 2023 Fall Lab05 spec; HsuChiChen's 2023 Fall log; BoooC's 2024 Fall SRAM tips.

---

## 1. The assignment

### 1.1 Rules
| Item | Requirement |
|---|---|
| Top / file | `CAD` / `CAD.v` |
| Reset | Async active-low, given once |
| Clock | Your choice, ≤ 20 ns |
| Memory | **Must** use self-generated SRAM (any number / shape); macro area must be > 0 in `CAD.area` |
| Area | Total cell area ≤ 30,000,000 µm²; synthesis < 5 h |
| Latency | ≤ 100,000 cycles (in_valid2 ↓ → out_valid ↑) |
| Grading | Function 70 % + **Area² × cycle time × (latency + 1)** 30 % |
| Also | No latch; no timing violation in gate-sim; English-only comments; `//synopsys` directives only for DesignWare |
| Submit | `CAD_iclabXXX.v`, `<clock>_iclabXXX.txt`, every `MEM_iclabXXX.v` + `.db`, `file_list_iclabXXX.f` (a missing file = fail) |

### 1.2 Protocol
| Phase | Signals | Content |
|---|---|---|
| Load (once per pattern) | `in_valid`, `matrix_size` (1st cycle), `matrix[7:0]` | 16 images (N×N, N = 8/16/32) then 16 kernels (5×5), raster order, signed 8-bit |
| Request (16× per pattern) | `in_valid2` (2 cycles), `mode` (1st), `matrix_idx[3:0]` (image idx, then kernel idx) | One operation |
| Answer | `out_valid`, `out_value` (1 bit) | Every result = **20 bits, serial, LSB first**, raster order |
- First request comes 1–3 cycles after `in_valid` ↓; later ones 1–3 cycles after `out_valid` ↓; next pattern 1–5 cycles after the 16th answer.
- Load phase length = 16·N² + 16·25 cycles (up to 16,784 cycles for N = 32).

## 2. The two operations

![NYCU_ICLAB_Lab05_conv|850](../HW/Picture/NYCU_ICLAB_Lab05_conv.png)

| mode | Operation | Output size (N = 8 / 16 / 32) | Output bits |
|---|---|---|---|
| 0 | 5×5 conv (valid, stride 1) → 2×2 max-pool | 2×2 / 6×6 / 14×14 | ×20 serial |
| 1 | Transposed conv (stride 1) | 12×12 / 20×20 / 36×36 | ×20 serial |
- 20 bits: 25 products of two signed 8-bit numbers need at most |128·128·25| = 409,600 < 2¹⁹ → 20-bit signed.
- **Identity (checked in Python):** transposed conv = normal conv over the image zero-padded by 4 with the kernel rotated 180°. One MAC array can serve both modes; only the addressing changes.

## 3. Architecture ideas
| Part | Option |
|---|---|
| Storage | SRAM for images (16 × N² × 8 bit = up to 128 kbit). Kernels (16 × 25 × 8 bit) can be a second small SRAM or registers |
| Word width | Store several pixels per word (e.g. 4 pixels = 32 bits) to read a whole window row in fewer cycles |
| Compute | 5 (or 25) multipliers + adder tree; a line buffer / shift register holds the current window |
| Output | The output is serial (20 cycles per value), so you have **20 cycles to compute each next value**. A small, slow datapath can keep up |

**Key insight:** because each value is output over 20 cycles, the datapath only needs ~1 result per 20 cycles. The real latency is just the time to the **first** output bit. The rest overlaps with output.

**Tips from past students**
- Fix the SRAM plan (width, depth, count) before coding. Later changes mean a rewrite.
- Register SRAM outputs (and ideally inputs); otherwise the APR lab will fail timing.
- Draw a cycle-by-cycle SRAM schedule in a spreadsheet first.
- Fold small operations into the last step instead of giving them extra passes.
- One 2024 Fall student re-wrote the SRAM access to read 32 bits per access instead of 8: cycle time 9.1 → 3.8 ns, rank 23 → 1.

**HsuChiChen's log (2023 Fall)**
| Version | Change | Area (µm²) | Latency | Clock |
|---|---|---|---|---|
| v1 | Working | ~1.23 M | 45 | 5.2 ns |
| v2 | Shorter mode-1 latency, merged conditions | 1,183,740 | 45 / 5 | 5.4 ns |
| v3 | Fix image-address overflow (compare `addr + 4` first) | 1,178,681 | 45 / 5 | 5.5 ns |

## 4. Lab05 in other semesters
| Semester | Title |
|---|---|
| 2021 Spring | Matrix Computation |
| 2022 Spring / 2024 Fall | Template Matching with Image Processing (TMIP) |
| 2023 Spring | Matrix Multiplication to find Trace |
| 2023 Fall / 2024 Spring | This lab (conv + max-pool + transposed conv) |

## 5. Takeaways
- With `Area²` in the FOM, a slower but smaller datapath usually wins. Let the serial output hide the latency.
- Treat SRAM like a pipeline stage: address in cycle t, data in cycle t+1, registered in t+2.
- Check `syn.log` and `CAD.area` for macro area > 0 and no width-mismatch warnings.
