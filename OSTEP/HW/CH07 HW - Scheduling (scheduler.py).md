# CH07 HW – Scheduling Introduction (`scheduler.py`)

> **Context.** Homework for CH07 (Scheduling: Introduction). `scheduler.py` runs FIFO, SJF or RR on jobs that all arrive at time 0. Flags: `-p` policy, `-l` job lengths, `-q` RR quantum, `-c` answers. Metrics: **response** = first run − arrival; **turnaround** = completion − arrival. All numbers below were produced by `./scheduler.py … -c`.

## Problem 1
**Q:** Compute response and turnaround time for three jobs of length 200 under SJF and FIFO.

**Ans:** With equal lengths, SJF and FIFO pick the **same order**, so the results are identical.

| Job | Response | Turnaround |
|---|---|---|
| 0 | 0 | 200 |
| 1 | 200 | 400 |
| 2 | 400 | 600 |
| **Average** | **200** | **400** |

## Problem 2
**Q:** Same, with jobs of length 100, 200, 300.

**Ans:** The jobs are already in shortest-first order, so SJF = FIFO again.

| Job | Response | Turnaround |
|---|---|---|
| 0 (100) | 0 | 100 |
| 1 (200) | 100 | 300 |
| 2 (300) | 300 | 600 |
| **Average** | **133.33** | **333.33** |
- With `-l 300,200,100`, FIFO would become worse (convoy effect), while SJF would reorder the jobs and stay at 133.33 / 333.33.

## Problem 3
**Q:** Same, but also with RR and a time slice of 1.

**Ans:**
| Job | Response | Turnaround |
|---|---|---|
| 0 (100) | 0 | 298 |
| 1 (200) | 1 | 499 |
| 2 (300) | 2 | 600 |
| **Average** | **1.00** | **465.67** |

![OSTEP_HW_CH07_rr_vs_sjf|750](../Picture/OSTEP_HW_CH07_rr_vs_sjf.png)
- RR gives excellent **response** time (1 vs 133) but the worst **turnaround** (466 vs 333), because every job is stretched out to near the end.
- J0 finishes at 298: for the first 300 ticks the three jobs share the CPU, so J0's 100th tick is at about 3 × 100 = 300 (exactly 298).

## Problem 4
**Q:** For what workloads does SJF give the same turnaround times as FIFO?

**Ans:** When the jobs **arrive in order of non-decreasing length** (shortest first), or all jobs have **equal length**. Then SJF's sort doesn't change FIFO's order.

## Problem 5
**Q:** For what workloads and quantum lengths does SJF give the same response times as RR?

**Ans:** When all jobs have the **same length** and the RR **quantum ≥ the job length**. Each job then runs to completion in one quantum, so RR behaves like FIFO = SJF. Check: `-p RR -q 100 -l 100,100,100` and `-p SJF -l 100,100,100` both give average response **100**, turnaround **200**.

## Problem 6
**Q:** What happens to SJF's response time as job lengths increase? Show the trend.

**Ans:** It grows **linearly** with job length, because each job waits for all the shorter ones in front of it.

| Lengths (3 equal jobs) | Avg response |
|---|---|
| 100 | 100 |
| 200 | 200 |
| 400 | 400 |

## Problem 7
**Q:** What happens to RR's response time as the quantum grows? Write the worst-case response time for N jobs.

**Ans:** Average response grows with the quantum q (3 jobs of 50: q=1 → 1, q=5 → 5, q=10 → 10, q=20 → 20). The **last** of N jobs waits for N − 1 quanta before it first runs:
```
worst-case response = (N − 1) × q
average response    = q × (0 + 1 + … + (N−1)) / N = q × (N − 1) / 2   (all jobs ≥ q long)
```
- Example: N = 3, q = 10 → worst case 20, average 10 ✓.
