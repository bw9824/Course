# Fabrication Process and Layout Basics

## Big Picture
- Our job: design **mask layouts** that the foundry (TSMC, GlobalFoundries…) turns into chips.
- Each layout **layer = one mask**; fabrication = repeat **deposit → photolithography → etch/implant**.
- **FEOL** builds transistors, **BEOL** builds metal wiring.
- Layout must pass **physical verification**: DRC, LVS, ERC, DFM.
- Layout method: **stick diagram + Euler path** → share diffusion, follow a pitch grid, standard-cell style rails.

---

## 1. Where This Fits
```
System → Architecture → Microarchitecture (RTL) → Netlist → Layout → Fabrication
                         └── EE 477 (HLS, synthesis, P&R) ──┘  └ EE 476 ┘
```
- Schematic (transistors) → **Layout** (polygons per layer) → masks.

## 2. Layout
- Multiple **layers**, each defined by many polygons (mostly rectangles, overlaps are additive).
- Typical layers: **n-well, diffusion (OD), poly (PO), p+ implant (PP), n+ implant (NP), contact, via, metal**.

## 3. Fabrication Flow
| Step | What |
|---|---|
| Wafer | Clean Si wafer with epitaxially grown, lightly doped **p-type** substrate |
| **FEOL** | Front-end-of-line: build transistors |
| **BEOL** | Back-end-of-line: metal layers + insulation |
| Dicing | Cut dies out of the wafer (singulation) |
| Packaging | Encapsulate dies — hot research area: chiplets, interposers, 3D-HI, TSV, RDL, optical interconnect, wafer-scale chips (Cerebras), microfluidic cooling |

## 4. Photolithography
- Coat **photoresist** → expose through **mask** with UV → develop (positive resist: exposed part softens and washes away) → etch / implant the exposed area → strip resist.
- Resolution limited by **diffraction & interference** ∝ wavelength.
  - State of the art: **EUV**, 13.5 nm wavelength, ~8 nm resolution.
  - How do we make "3nm" chips? **Resolution enhancement techniques**: optical proximity correction (OPC), double patterning.

## 5. CMOS Inverter: Simplified FEOL + BEOL
| # | Stage | Key steps | Mask |
|---|---|---|---|
| 1 | **N-well** | Grow oxide (dry O₂ = thin & high quality, wet O₂ = fast & thick) → resist → expose → etch oxide → implant n dopants + anneal → strip | NW |
| 2 | **Field oxide (isolation)** | Grow Si₃N₄ → pattern active areas → etch nitride → grow thick field oxide where nitride is gone → remove nitride | OD (diffusion) |
| 3 | **Poly gate** | Grow thin gate oxide (now high-K) → deposit poly (now metal) → pattern → etch | PO |
| 4 | **PMOS + substrate tap** | Implant **p+** | PP |
| 5 | **NMOS + well tap** | Implant **n+** | NP |
| 6 | **Contacts** | Deposit oxide → pattern contact holes → **CMP** to flatten → fill contact metal | CO |
| 7 | **M1** | Deposit metal → pattern → etch | M1 |
| 8 | Repeat oxide–via–metal for upper layers | | V1, M2, … |

> 💡 **Self-aligned gate**: S/D implant happens **after** the poly gate, so the gate itself masks the channel. That's why the layout draws **one** continuous diffusion rectangle and the poly crossing it automatically splits it into source and drain.

**Key process steps summary**
| Category | Examples |
|---|---|
| Deposit | Epitaxy (Si), CVD (vias/metal), diffusion / ion implant (dopants), SiO₂ (field oxide, gate oxide, implant barrier), Si₃N₄ (blocks oxidation) |
| Pattern | Lithography with photoresist + mask |
| Planarize | **Chemical Mechanical Polish (CMP)** |
| Etch | SiO₂, Si₃N₄, metal, resist (piranha etch)… |

## 6. Physical Verification (PV)
Not design verification (DV, at RTL level). PV = "is the layout manufacturable and equal to the schematic?"

| Check | Purpose |
|---|---|
| **DRC** (Design Rule Check) | Geometric constraints of the masks |
| **LVS** (Layout vs. Schematic) | Extracted netlist ≅ schematic (**graph isomorphism**) |
| **ERC** (Electrical Rule Check) | All transistors properly powered (VDD/GND/wells connected) |
| **DFM** (Design for Manufacturing) | Stricter extra rules to maximize yield |

**DRC examples**
- **Min spacing** (avoid shorts/leakage), **min width** (avoid pinch-off), **overlap/enclosure**.
- **Density** (local & global, for uniform etch/CMP), **via rules** (via stacking allowed?).
- **Antenna rules**: long metal collects charge during fab and can break through gate oxide / diffusion — nothing to do with RF.

## 7. Stick Diagram
Fast way to plan the layout of moderately complex gates.
```
──────────── M1  VDD ────────────
  [ p-diffusion  (PMOS) ]
- - - - n-well / p-sub boundary - -
  [ n-diffusion  (NMOS) ]
──────────── M1  GND ────────────
   │     │     vertical poly = inputs (gates)
         vertical metal/contacts = connections
```
- Horizontal (top → bottom): VDD rail, p-diff, well boundary, n-diff, GND rail.
- Vertical: **poly** for each input, **metal** for connections.
- A break in a diffusion line = separate diffusion region.

## 8. Euler Path → Diffusion Sharing
1. Draw PUN and PDN as **graphs**: transistors = **edges**, nodes = VDD / GND / output / internal S/D.
2. Find an **Euler path** (visits every edge exactly once) — use the **same input order** for PUN and PDN.
3. If it exists → **one continuous diffusion strip** per network. If not → split into sub-graphs, one strip each.
4. Connect VDD, GND, output with M1, and the common inputs with poly.

**Example: NAND4** `out = (ABCD)'`
```
PDN: out ─A─ ─B─ ─C─ ─D─ GND        (series chain → Euler path A B C D)
PUN: A, B, C, D all in parallel between VDD and out
     → walk VDD→out (A), out→VDD (B), VDD→out (C), out→VDD (D)
Stick (order D C B A):
  p-diff:  VDD | D | out | C | VDD | B | out | A | VDD   (alternating, shared contacts)
  n-diff:  GND | D |  •  | C |  •  | B |  •  | A | out   (one continuous strip)
```

**Exercise**: `F = ((A + B)·C)'` — PDN `(A ∥ B) – C`, PUN `(A – B) ∥ C`; find a common input order.

## 9. Drain Sharing & Multi-Finger
- **Share drains** rather than sources: drains have larger voltage swing, so less shared area = less switched capacitance.
- Shared terminal → lower **junction cap** (smaller area) and lower contact/wiring cap.
- **Multi-finger transistor**: a wide transistor split into parallel fingers sharing diffusion (S D S D…) → smaller area & parasitics; contacts can be dropped where not needed. Gates still independent.

## 10. Layout Good Practices
- **Pitch** = min center-to-center distance = **min width + min spacing**. Use an M1/M2 grid by pitch.
- Align the cell boundary to the grid with a **½-pitch offset** horizontally; height measured in tracks (e.g. **6T** = 6 tracks).
- Min-width **M1 VDD on top, GND on bottom**, centered on grid lines, spanning the full cell width.
- **N-well in the upper part** (typically not exactly 50%).
- Add **n-well taps and substrate taps** with good spacing.
- Follow the stick diagram. Local M1 can break the H/V routing rule but stay > ½ pitch from the boundary.

**Why this style (standard cell)**
| Advantage | Reason |
|---|---|
| Repeatable | Abutting cells auto-connect VDD, GND, n-well |
| Mirror-able | Flip vertically (MX) and abut → share rails |
| DRC-friendly | ½-pitch offset avoids spacing violations at cell edges |
| Easy routing | Upper metals route along grid lines |
