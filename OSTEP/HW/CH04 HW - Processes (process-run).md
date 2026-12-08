# CH04 HW – Processes (`process-run.py`)

> **Context.** Homework for CH04 (The Abstraction: The Process). `process-run.py` simulates processes that either use the CPU or issue I/O, and shows how their states change (RUNNING, READY, BLOCKED, DONE). Options: `-l X:Y` = X instructions, each with a Y% chance of being CPU (else I/O); `-S` = when to switch (SWITCH_ON_IO / SWITCH_ON_END); `-I` = what to do when an I/O finishes (IO_RUN_LATER / IO_RUN_IMMEDIATE); `-c` shows answers, `-p` shows stats. Defaults: an I/O takes **5** ticks, and the "io_done" step costs **1** CPU tick.
>
> All answers below were checked by actually running the simulator with `-c -p` (repo: `ostep-homework/cpu-intro`).

## Problem 1
**Q:** Run `./process-run.py -l 5:100,5:100`. What should the CPU utilization be? Why?

**Ans:** **100%**. Both processes only use the CPU (100% CPU instructions), so the CPU is never idle: P0 runs 5 ticks, then P1 runs 5 ticks.
```
Stats: Total Time 10
Stats: CPU Busy 10 (100.00%)
Stats: IO Busy  0 (0.00%)
```

## Problem 2
**Q:** Run `./process-run.py -l 4:100,1:0`. How long does it take to complete both processes?

**Ans:** **11 ticks**. P0 runs 4 CPU ticks (1–4). Then P1 issues its I/O (tick 5), is BLOCKED for 5 ticks (6–10), and runs `io_done` (tick 11). Nothing else can run while P1 waits → CPU 54.55% busy.
```
Stats: Total Time 11
Stats: CPU Busy 6 (54.55%)
Stats: IO Busy  5 (45.45%)
```

## Problem 3
**Q:** Switch the order: `-l 1:0,4:100`. What happens now? Does switching the order matter?

**Ans:** **Yes — 7 ticks** instead of 11. P0 issues its I/O first (tick 1); while it is BLOCKED (2–6), P1 runs its 4 CPU ticks (2–5); at tick 7 P0 runs `io_done`. The CPU work **overlaps** the I/O.
```
Time    PID: 0      PID: 1     CPU   IOs
  1     RUN:io      READY       1
  2     BLOCKED     RUN:cpu     1     1
  3     BLOCKED     RUN:cpu     1     1
  4     BLOCKED     RUN:cpu     1     1
  5     BLOCKED     RUN:cpu     1     1
  6     BLOCKED     DONE              1
  7*    RUN:io_done DONE        1
Stats: Total Time 7, CPU Busy 6 (85.71%), IO Busy 5 (71.43%)
```

## Problem 4
**Q:** Same processes, with `-S SWITCH_ON_END` (don't switch when a process does I/O). What happens?

**Ans:** **11 ticks**, same as Problem 2. P0 issues its I/O, but the OS waits until P0 is **done** before running P1. P1 sits READY while the CPU is idle for 5 ticks. There is no overlap.

## Problem 5
**Q:** Same processes, with `-S SWITCH_ON_IO`. What happens?

**Ans:** **7 ticks**, same as Problem 3. When P0 blocks on I/O, the OS switches to P1. This is the default behavior.

## Problem 6
**Q:** Run `-l 3:0,5:100,5:100,5:100 -S SWITCH_ON_IO -I IO_RUN_LATER`. What happens? Are resources used effectively?

**Ans:** **No — 31 ticks**, CPU only 67.74% busy. When P0's first I/O completes, P0 does **not** run right away. P1, P2 and P3 keep the CPU until they finish (ticks 2–16). Only then does P0 issue its 2nd and 3rd I/Os, and the CPU sits **idle** during both of them.

![OSTEP_HW_CH04_io_run|800](../Picture/OSTEP_HW_CH04_io_run.png)

```
Stats: Total Time 31
Stats: CPU Busy 21 (67.74%)
Stats: IO Busy  15 (48.39%)
```

## Problem 7
**Q:** Now run the same with `-I IO_RUN_IMMEDIATE`. How does the behavior differ? Why might running a process that just completed I/O again be a good idea?

**Ans:** **21 ticks, CPU 100% busy.** As soon as P0's I/O finishes, P0 runs `io_done` and issues its next I/O right away. The CPU then runs P2 (or P3) **while** that I/O is in progress, so every I/O overlaps with CPU work.
- Why it's a good idea: a process that just finished I/O is probably **I/O-bound** and will issue another I/O soon. Running it immediately keeps the disk busy and lets the CPU-bound jobs fill the gaps. This is the same intuition as MLFQ keeping interactive jobs at high priority (CH08).
```
Stats: Total Time 21
Stats: CPU Busy 21 (100.00%)
Stats: IO Busy  15 (71.43%)
```

## Problem 8
**Q:** Run randomly generated processes: `-s 1 -l 3:50,3:50`, `-s 2 -l 3:50,3:50`, `-s 3 -l 3:50,3:50`. Predict the trace. What happens with `-I IO_RUN_IMMEDIATE` vs `IO_RUN_LATER`, and with `-S SWITCH_ON_IO` vs `SWITCH_ON_END`?

**Ans:** Total time (ticks):

| Seed | IMMEDIATE + ON_IO | IMMEDIATE + ON_END | LATER + ON_IO | LATER + ON_END |
|---|---|---|---|---|
| 1 | 15 | 18 | 15 | 18 |
| 2 | **16** | 30 | **16** | 30 |
| 3 | **17** | 24 | 18 | 24 |
- **SWITCH_ON_IO vs SWITCH_ON_END** has the biggest effect. Switching on I/O lets the other process use the CPU while one waits. With SWITCH_ON_END every I/O is pure idle time (seed 2: 30 vs 16).
- **IO_RUN_IMMEDIATE vs LATER** only matters when a process has **several** I/Os close together and another process is still runnable (seed 3: 17 vs 18). With only 2 short processes, the choice rarely changes the total.

> 💡 Takeaway: to use resources well, **switch on I/O** (overlap), and give the CPU back quickly to processes that just finished I/O.
