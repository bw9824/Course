# Fabrication Process and Layout Basics

## 1. What Is Our Job?
- Design **mask layouts** for the foundries (TSMC, GlobalFoundries, …): what masks are, and how to design layouts (the theory, not the practice).
- Logic spec → symbol (optional) → **schematic** → **layout**.

![EE476_L05_design_flow|800](Picture/EE476_L05_design_flow.png)
- EE 477 covers high-level synthesis, logical synthesis and place-and-route; EE 476 = schematic/netlist → layout by hand.

## 2. Layout
- Multiple **layers**, each corresponding to a **mask**.
- Each layer is defined by many **polygons** (mostly rectangles; overlapping is additive).
- Typical layers: well, diffusion, poly, via, metal, etc.

## 3. Fabrication Process Overview
| Step | What |
|---|---|
| Start | Clean silicon wafer with an epitaxially-grown, lightly doped **p-type substrate** |
| **FEOL** | Front-end-of-line: fabricate **transistors** on the wafer |
| **BEOL** | Back-end-of-line: layers of **metal wiring** and insulation over the wafer |
| Dicing (singulation) | Cut "dies" out of the wafer |
| Packaging (encapsulation) | Encapsulate dies in metal/ceramic packages — hot research area: chiplets & interposers, 3D-HI, optical interconnects, microfluidic cooling, wafer-scale chips (Cerebras), TSV, RDL |

## 4. Photolithography
![EE476_L05_photolitho|750](Picture/EE476_L05_photolitho.png)
- Photomask (just "mask") = chrome pattern on quartz glass; UV floods the back of the mask.
- Positive photoresist: exposed part softens → washed away by the developer.
- Resolution limited by **diffraction & interference** (∝ wavelength): state of the art = **EUV**, 13.5 nm wavelength, ~8 nm resolution.
- "But we can already make 3nm chips?" → **Resolution enhancement techniques (RET)**: optical proximity correction (**OPC**), **double patterning**.

## 5. CMOS Inverter: Simplified FEOL + BEOL
![EE476_L05_fab_steps|850](Picture/EE476_L05_fab_steps.png)

| # | Stage | Key steps | Mask |
|---|---|---|---|
| 1 | **N-well** | Grow oxide barrier (thermal oxidation: dry O₂ = thin, high quality; wet O₂ = fast, thick) → deposit positive resist → expose → wash softened resist → etch exposed oxide → deposit n-type dopants + heat anneal → strip resist & oxide | NW |
| 2 | **Field oxide** (isolation between S/D/contact areas) | Grow Si₃N₄ → resist → pattern active areas → etch exposed nitride → strip resist → grow thick field oxide where the substrate is exposed → etch away nitride | OD (diffusion) |
| 3 | **Poly gate** | Grow thin oxide (gate capacitor; now high-K) → deposit polysilicon (conducts; now metal again) → pattern → etch → strip | PO |
| 4 | **PMOS + substrate contact** | Resist → pattern → diffuse/ion-implant **p+** | PP |
| 5 | **NMOS + n-well contact** | Resist → pattern → diffuse/ion-implant **n+** → FEOL done | NP |
| 6 | **Contacts** | Deposit oxide → resist → pattern contact holes → deposit contact metal → **polish** to even out the oxide (CMP) | CO |
| 7 | **M1** | Deposit metal → resist → pattern → etch → wash | M1 |
| 8 | Repeat oxide–via–metal until BEOL is done | | V1, M2, … |

> 💡 **Self-aligned gate**: S/D diffusion happens **after** the gate, so the gate puts itself exactly where needed → the layout draws only **one big diffusion region** for both source and drain; the poly crossing it splits it.

**Summary: key fabrication steps**
| Category | Examples |
|---|---|
| Deposit material | Epitaxial growth (Si); CVD (vias/metals); diffusion / ion implantation (dopants for N-well, N+, P+); reaction: SiO₂ (field oxide, gate oxide, implant barrier), Si₃N₄ (inert; prevents oxidation during field-oxide growth) |
| Patterning (lithography) | Apply photoresist → mask selectively softens → remove softened resist → deposit/etch → remove remaining resist (piranha etch) |
| Planarize | **Chemical Mechanical Polish (CMP)** to keep topography even |
| Etching | SiO₂, Si₃N₄, metal, photoresist, … |

## 6. Physical Verification (PV)
Not to be confused with **design verification (DV)** at netlist/RTL level. PV = is the layout **manufacturable** and **functionally correct**?

| Check | Purpose |
|---|---|
| **DRC** (Design Rule Check) | Geometric constraints on masks (optical limits: diffraction, interference, …) |
| **LVS** (Layout vs. Schematic) | Extracted netlist ≅ schematic — a **graph isomorphism** check |
| **ERC** (Electrical Rule Check) | All transistors properly powered: VDD/GNDs all connected |
| **DFM** (Design for Manufacturing) | Stricter additional DRCs to maximize yield |

**DRC examples**
- The three basic checks: **width** (avoid "pinch-offs"), **spacing** (avoid shorts/leak paths), **enclosure/overlap** (ensure sufficient intersection).
- **Density**: local and global, for good etching/CMP.
- **Via rules**: e.g. are via towers allowed?
- **Antenna rules**: nothing to do with RF — long metal collects charge during fabrication and can break through substrate/diffusion.

## 7. Stick Diagram
Widely adopted for designing moderately complex gates.

![EE476_L05_stick_inverter|700](Picture/EE476_L05_stick_inverter.png)
- **Horizontal lines, top → bottom**: M1 VDD; p-diffusion for PMOS (segments = separate regions; recall self-aligned gates); n-well (above) / p-substrate (below) boundary; n-diffusion for NMOS; M1 GND.
- **Vertical lines** for connections: metal-to-contact, **poly for input-to-gate**.

## 8. Find an Euler Path → One Diffusion Strip
1. Simplify PUN/PDN into **graphs**: transistors = **edges**; VDD/GND/output and drain/source terminals = **nodes**.
2. **Euler path**: a traversal that visits **every edge exactly once**, with the **same input order** in PUN and PDN.
   - If yes → a single diffusion region per network is sufficient.
   - If not → break into sub-graphs, each with an Euler path → each needs one diffusion region.
3. Connect M1 VDD, GND, output, and common inputs.

**Example: NAND4** `out = (ABCD)'`

![EE476_L05_euler_nand4|850](Picture/EE476_L05_euler_nand4.png)
```
p-diff:  VDD | D | out | C | VDD | B | out | A | VDD    (4 parallel PMOS, shared contacts)
n-diff:  GND | D |  •  | C |  •  | B |  •  | A | out    (series chain, no inner contacts)
```

**Exercise** `F = ((A + B)·C)'` — PUN `(A–B) ∥ C`, PDN `(A ∥ B) – C`, order **A B C**:

![EE476_L05_exercise_aobc|850](Picture/EE476_L05_exercise_aobc.png)
- The two n-diff contacts of the A∥B node are tied by a local M1 strap.

## 9. Drain Sharing & Multi-Finger Transistors
![EE476_L05_drain_sharing|800](Picture/EE476_L05_drain_sharing.png)
- **Drain sharing** is typically better than source sharing, because drains usually have a **higher voltage swing**.
- Shared terminals have **lower junction capacitance** (smaller area) and lower contact/wiring capacitance (shared contact and metal routing).

**Multi-finger transistor**
- Contacts can be removed if not needed.
- **Merged diffusion** minimizes area and parasitic capacitance (isolated → shared → merged diffusion).
- Gates are still independent.

## 10. Layout Good Practices
- Use an **M1/M2 grid** defined by pitch: **pitch = min centerline distance = min spacing + min width**.
- Align the gate (cell) boundary with the grid, **½-pitch offset horizontally**; height in tracks, e.g. **6T** = 6 tracks.
- **Min-width M1 VDD on top, GND on bottom**, vertically centered on gridlines, spanning the full gate width.
- **N-well in the upper part** (typically not exactly 50%!). Add n-well and substrate contacts with good spacing.
- Follow the stick diagram. Local M1 can break the horizontal–vertical routing rules but stays **> ½ pitch away from the boundaries**.

![EE476_L05_std_cell|750](Picture/EE476_L05_std_cell.png)
- "What is this gate?" → PMOS A ∥ B (contacts VDD | Z | VDD), NMOS A–B in series (GND … Z) → **NAND2**.

| Advantage | Why |
|---|---|
| #1 Repeatable | Abutting gates automatically connect VDD, GND and n-well |
| #2 Mirror-able | Flip vertically (MX) then abut → automatically overlap VDD/GND |
| #3 DRC-friendly | ½-pitch offset & spacing avoid spacing DRCs at cell edges (real DRCs are much more complex, but a good start) |
| #4 Easy routing | Route along gridlines beyond M1 |
