# Week 1 – BP1: Digital Logic Vocabulary Scavenger Hunt

> **Context.** Week 1 introduced what an FPGA is, logic gates, truth tables, and the difference between **combinational** circuits (output depends only on current inputs) and **sequential** circuits (output also depends on stored state). This bonus problem asks you to find real-world examples of each term.

## Q1. A device or product that contains an FPGA
**Ans:** 5G base stations and wireless routers use FPGAs for reconfigurable signal processing (AMD/Xilinx telecom products). FPGAs fit here because the standards keep changing and the hardware can be reprogrammed in the field.

## Q2. An everyday system that behaves like a logic gate
**Ans:** A washing machine runs only if the mode is set (A = 1) **AND** the door is locked (B = 1), so Run = A·B, an AND gate.

## Q3. A situation with a truth table
**Ans:** A two-key launch panel: the output fires only when both keys are turned.

| Key A | Key B | Fire |
|---|---|---|
| 0 | 0 | 0 |
| 0 | 1 | 0 |
| 1 | 0 | 0 |
| 1 | 1 | 1 |

## Q4. An example of sequential behavior
**Ans:** An SSD. What a read returns depends on data stored earlier (state), not only on the current command. That is the definition of sequential logic.

## Q5. A term from this week's slides that you had to look up
**Ans:** **Black-box testing**: verifying a system by looking only at its inputs and outputs, without seeing its internals. A testbench that drives a DUT and checks its outputs is black-box testing.

Reference: VentureBeat, "AMD launches high-performance adaptive 5G chips for telcos".
