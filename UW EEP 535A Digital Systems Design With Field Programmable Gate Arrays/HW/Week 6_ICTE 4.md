## Problem 1
**Q:** Highway onramps have lights to meter cars entering the highway. Design the FSM for this, assuming we have a separate timer.
**Ans:** Inputs: **C** = car waiting at the light, **T** = timer expired. Outputs: light (**R** / **G**), **ST** = start (restart) timer. Same idea as the traffic light: ST only on arrows that change state.
- RED: stay red until a car is waiting **and** the red interval is over (`C·T`) → GREEN, restart timer.
- GREEN: stay green for one short interval (one car) → when `T`, back to RED, restart timer.
- The red interval sets the metering rate (one car per red + green time).

**Submitted answer (timer only, no car sensor):** input `In` = timer expired, label = input / light.

| PS | In | NS | Light |
|---|---|---|---|
| S0 (red) | 0 | S0 | R |
| S0 (red) | 1 | S1 | G |
| S1 (green) | 0 | S1 | G |
| S1 (green) | 1 | S0 | R |
- The light just alternates red ↔ green each time the timer expires; adding the car sensor C (above) keeps the light red when no car is waiting.
![EEP535_ICTE4_P1_ramp_meter|550](Picture/EEP535_ICTE4_P1_ramp_meter.png)

## Problem 2
**Q:** In class we said we shouldn't put a logic gate on the clock input of a flipflop because of glitches. Does this fix the problem?
![EEP535_ICTE4_P2_circuit_q|400](Picture/EEP535_ICTE4_P2_circuit_q.png)
**Ans:** **No.** Enable is registered on the rising edge, so `T` changes **Clk→Q after the rising edge — while Clock is still 1** (AND gate open).
- T rises → C rises late (Clk→Q after the real edge) → **clock skew**.
- T falls → C = Clock·T gives a **narrow glitch pulse** (an extra edge even though Enable is already off).
- Only the first edge after Enable changes goes wrong; while T is steady, C = Clock.

**Fix (clock-gating cell): replace the DFF with a latch that is open when Clock = 0.**
![EEP535_ICTE4_P2_fix2_latch|550](Picture/EEP535_ICTE4_P2_fix2_latch.png)
- Clock = 0 → latch open, T may change, but `C = 0·T = 0` → the change can't reach C.
- Clock = 1 → latch closed, T is frozen → `C = Clock` exactly (no late edge, no glitch).
- Even if Enable changes in the middle of Clock = 1, the latch waits until Clock = 0 to pass it on.
- Result: DFF2 only gets the edges where Enable = 1, but now on time and clean. It also saves power (DFF2 gets no clock at all when disabled).

| | Original (DFF) | Fix (latch, open when Clock = 0) |
| --- | --- | --- |
| T changes when | after the rising edge (Clock = 1) ✗ | while Clock = 0 ✓ |
| Edge after Enable rises | late (skew) | on time |
| Edge after Enable falls | narrow glitch | no pulse |

![EEP535_ICTE4_P2_orig_vs_fix2|650](Picture/EEP535_ICTE4_P2_orig_vs_fix2.png)

## Problem 3
**Q:** If gate delays are 1.0 ns each, Tsetup=0.5, Thold=1.5, Clk->Q=0.0, what is the best clock period for this computation?
![EEP535_ICTE4_P3_circuit_q|500](Picture/EEP535_ICTE4_P3_circuit_q.png)
**Ans:** Longest path X / Y → 3 ANDs → D:
```
T ≥ Clk→Q + 3 × Tgate + Tsetup = 0.0 + 3.0 + 0.5 = 3.5 ns
```
- ⚠️ Hold check: the shortest path W → 1 AND → D is only **1.0 ns < Thold = 1.5 ns** → if W comes from a flipflop on the same clock, this is a **hold violation**. Changing the clock period can't fix hold; you must add delay on the short path.

## Problem 4
**Q:** Which of the following numbers represents the largest value? `(10011)₂`, `(23)₈`, `(13)₁₆`
**Ans:** **All equal (19).**
- `10011₂ = 16 + 2 + 1 = 19`
- `23₈ = 2·8 + 3 = 19`
- `13₁₆ = 1·16 + 3 = 19`

## Problem 5
**Q:** Convert the following value to binary: `(1000)₁₀`
**Ans:** `1111101000₂`
- `1000 = 512 + 256 + 128 + 64 + 32 + 8` → bits 9, 8, 7, 6, 5, 3
- (or divide by 2 repeatedly and read the remainders bottom-up)

## Problem 6
**Q:** Perform the following binary computations: `10110 + 00111`, `1001 − 0011`, `111 × 011`
**Ans:**
```
  10110 (22)        1001 (9)            111 (7)
+ 00111  (7)      − 0011 (3)          × 011 (3)
-------           ------              ------
  11101 (29)        0110 (6)            111
                                       111
                                      -----
                                      10101 (21)
```
- Subtraction as add the negation: `1001 + 1101 (−3) = 1 0110` → drop carry → `0110`.

## Problem 7
**Q:** If all gates have a delay of 1ns, how long does a 4-bit adder take to compute?
![EEP535_ICTE4_P7_adder_q|550](Picture/EEP535_ICTE4_P7_adder_q.png)
**Ans:** **7 ns** (ripple carry). Full adder: `S = A ⊕ B ⊕ CI` (1 gate, 1 ns), `CO = AB + A·CI + B·CI` (AND → OR, 2 ns).

| Signal                         | Ready at |
| ------------------------------ | -------- |
| C1                             | 2 ns     |
| C2                             | 4 ns     |
| C3                             | 6 ns     |
| S3 = XOR(A3, B3, C3)           | **7 ns** |
| carry-out of bit 3 (if needed) | 8 ns     |
- Critical path = the carry chain: each stage adds 2 ns → n-bit ripple adder ≈ 2n ns.

## Optional
**Q:** An office building has an automatic lighting system based on motion sensors. An individual office light should be on if motion has been detected in the office within the last 5 minutes. Hallway lights should be on if any office lights on that hallway have been on, or any motion in the hallway detected, during the last 10 minutes. Design the system.
![EEP535_ICTE4_opt_building_q|350](Picture/EEP535_ICTE4_opt_building_q.png)
**Ans:** Break it into small FSMs + timers (like Problem 1):
- **5 office FSMs** (A–E), each with its own 5-min timer: motion → light on + restart timer; light off only when the timer expires with no motion.
- **1 hallway FSM** with a 10-min timer, triggered by `H = hallway motion + LightA + … + LightE` (office lights count while they are on).
![EEP535_ICTE4_opt_office|500](Picture/EEP535_ICTE4_opt_office.png)
![EEP535_ICTE4_opt_hallway|550](Picture/EEP535_ICTE4_opt_hallway.png)
