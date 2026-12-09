## Online Test (2023 Fall, 11/04): Train Departure

> 3-hour on-site test (Vim / Gedit only). 2023 Fall 1de pass rate ~48 %. Grading: 1de = 100 %; take-home by next day noon = 50 %.

**Q:** A train of N carriages (3 ≤ N ≤ 10), numbered 1…N, arrives from direction A in order 1, 2, …, N. Each carriage may enter the station and later leave toward B. Once in the station it can't go back to A, and once it leaves toward B it can't come back. The station can hold all carriages. Given a required departure order, output `result = 1` if it is achievable, else 0.

| Signal | Width | Meaning |
|---|---|---|
| `in_valid` | 1 | 1st cycle: N; next N cycles: the required order |
| `data` | 4 | N, then carriage numbers |
| `out_valid`, `result` | 1, 1 | 1 cycle |

| Spec | Value |
|---|---|
| Top / file | `Train` / `Train.v` |
| Clock | 10 ns fixed |
| Latency | ≤ 1000 cycles |
| Rules | Async active-low reset; no latch; MET; no gate-sim timing violation; out_valid never during in_valid; next input 2–5 cycles after out_valid ↓ |

**Ans:** The station is a **stack** (last in, first out). The question is whether the order is a stack permutation of 1…N.

![NYCU_ICLAB_OT_train|800](Picture/NYCU_ICLAB_OT_train.png)

```
next = 1; stack = empty
for each target t in the order:
    while next <= t: push(next); next++
    if top != t: return 0
    pop()
return 1
```

| Order | Trace | Result |
|---|---|---|
| 4 3 2 5 1 | push 1–4, pop 4, 3, 2; push 5, pop 5; pop 1 | **1** |
| 2 4 1 3 6 5 | push 1, 2, pop 2; push 3, 4, pop 4; want 1 but top = 3 | **0** |
| 1 2 3 | push / pop each | **1** |
| 2 4 3 1 | push 1, 2, pop 2; push 3, 4, pop 4, 3, 1 | **1** |
| 4 2 3 5 1 | push 1–4, pop 4; want 2 but top = 3 | **0** |
(All five checked with a Python model against the spec's answers.)

**Hardware**
- Store the order in a 10 × 4-bit register file while `in_valid` is high.
- FSM with one target per cycle: a 10-entry × 4-bit stack + stack pointer + `next` counter. A target larger than `next` pushes several carriages at once (`next` jumps to t + 1, and the stack gets the run `next … t−1`). In hardware, keep a "still in station" bitmap and check that t is the **largest** carriage still in the station.
- Equivalent rule without a stack: the order fails exactly when there are positions i < j < k with **order[j] < order[k] < order[i]** (a "3-1-2" pattern, e.g. 4 … 2 … 3). Checked by brute force against the stack algorithm for every permutation with N = 3…7.

**Other semesters' OT:** CORDIC (2022 Spring), triangle area and angles (2023 Spring), infix → prefix conversion + evaluation (2024 Spring, 1de pass rate 2.36 %), Ramen (2024 Fall). They're usually a classic algorithm (stack, queue, geometry) mapped onto a small FSM. Practise writing a full design + quick testbench from scratch in under 3 hours.
