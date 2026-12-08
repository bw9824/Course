# CH08 HW – Multi-Level Feedback Queue (`mlfq.py`)

> **Context.** Homework for CH08 (MLFQ). `mlfq.py` simulates an MLFQ scheduler. Flags: `-n` number of queues, `-q` quantum, `-a` allotment, `-Q`/`-A` per-queue quantum/allotment lists, `-j`/`-m`/`-M` random jobs (count, max length, max I/O frequency), `-l start,run,ioFreq:…` explicit jobs, `-i` I/O time, `-B` boost period, `-S` old Rules 4a/4b (keep priority if you give up the CPU), `-I` put a job that finished I/O at the **front** of its queue, `-c` answers. Results below were measured by running the simulator and counting ticks in its trace.

## Problem 1
**Q:** Run a few random problems with two jobs and two queues, with no I/O and limited job lengths. Compute the MLFQ trace.

**Ans:** `./mlfq.py -n 2 -j 2 -m 20 -M 0 -s 1 -c` → Job 0: run time 3, Job 1: run time 15, quantum 10.

| Time | Q1 (high) | Q0 (low) | Runs |
|---|---|---|---|
| 0–2 | J0, J1 | | J0 runs 3 ticks and **finishes** |
| 3–12 | J1 | | J1 uses its full 10-tick quantum → **demoted** |
| 13–17 | | J1 | J1 runs its last 5 ticks |
- J0: response 0, turnaround 3. J1: response 3, turnaround 18. Average response 1.5, turnaround 10.5.
- With no I/O, MLFQ acts like "run each job at the top for one quantum, then let the long ones sink".

## Problem 2
**Q:** How would you run the scheduler to reproduce the chapter's examples?

**Ans:**
| Chapter example | Command |
|---|---|
| Fig 8.2: one long job sinks | `-n 3 -q 10 -l 0,200,0 -c` |
| Fig 8.3 left: short job arrives at 100 | `-n 3 -q 10 -l 0,200,0:100,20,0 -c` |
| Fig 8.3 right: interactive job doing I/O | `-n 3 -q 10 -l 0,200,0:50,25,1 -i 5 -S -c` |
| Fig 8.4: starvation without / with boost | `-n 3 -q 10 -l 0,200,0:100,50,5:100,50,5 -i 5 -S [-B 50] -c` |
| Fig 8.5: gaming without / with better accounting | `-n 3 -q 10 -l 0,200,0:80,100,9 -i 1 [-S] -c` |
| Fig 8.6: lower priority, longer quanta | `-n 3 -Q 10,20,40 -a 2 -l 0,200,0:0,200,0 -c` |

## Problem 3
**Q:** How would you configure the scheduler to behave like round-robin?

**Ans:** Use **one queue** (`-n 1`). Every job then shares one priority level, and Rule 2 (equal priority → RR with the quantum) is all that's left. `./mlfq.py -n 1 -q 10 -l 0,30,0:0,30,0 -c` → J0 response 0 / turnaround 50, J1 response 10 / turnaround 60: they alternate in 10-tick slices.

## Problem 4
**Q:** Craft a workload with two jobs where one uses the old Rules 4a/4b (`-S`) to game the scheduler and get 99% of the CPU over some interval.

**Ans:** Quantum 100. The gaming job runs 99 ticks and then issues a 1-tick I/O, just before its quantum ends. With `-S` its allotment resets, so it never leaves the top queue. The CPU-bound job only runs during the 1-tick I/Os.
```
./mlfq.py -n 3 -q 100 -l 0,1000,0:0,1000,99 -i 1 -S -c
```
| Interval (ticks 200–999) | Job 0 (CPU-bound) | Job 1 (gaming) |
|---|---|---|
| CPU ticks | 8 | **792 (99%)** |
- Without `-S` (better accounting, Rule 4), the gaming job is demoted after using its allotment no matter how often it does I/O. Example: with `-q 10 … 0,200,9 -i 1`, the gamer drops from 171/200 ticks (with `-S`) to 70/200 (without).

## Problem 5
**Q:** With a 10 ms quantum in the highest queue, how often must you boost (`-B`) to guarantee a long-running job at least 5% of the CPU?

**Ans:** After each boost the long job gets **one quantum (10 ms)** at the top before it is demoted again. Everything else can starve it until the next boost. So:
```
share = 10 ms / B ≥ 5%   →   B ≤ 200 ms
```
Experiment: long job + 2 jobs that game the top queue (`-n 3 -q 10 -l 0,2000,0:0,2000,9:0,2000,9 -i 1 -S -B B -c`), measured over 1000 ticks:

![OSTEP_HW_CH08_boost|650](../Picture/OSTEP_HW_CH08_boost.png)

| Boost B | Long job's share |
|---|---|
| none | 0% (starves) |
| 50 ms | 20% |
| **200 ms** | **5%** ✓ |
| 400 ms | 2% |

## Problem 6
**Q:** Which end of the queue should a job that finished I/O go to? Play with `-I`.

**Ans:** `-I` puts a job that just finished I/O at the **front** of its queue, so it runs next. Default: at the back. Workload: one CPU job + two interactive jobs (`-n 2 -q 10 -l 0,50,0:0,50,5:0,50,5 -i 5`):

| Flag | Avg response | Avg turnaround |
|---|---|---|
| default (back of queue) | 8.33 | 131.67 |
| `-I` (front of queue) | 8.33 | **121.67** |
- Putting I/O-bound jobs at the front lets them issue their next I/O sooner. This overlaps more I/O with CPU work and lowers turnaround (same idea as `IO_RUN_IMMEDIATE` in CH04 HW).
