# CH10 HW – Multiprocessor Scheduling (`multi.py`)

> **Context.** Homework for CH10 (Multi-CPU Scheduling). `multi.py` simulates CPUs with **caches**. A job `name:runtime:working-set` runs **2× faster** (`-r` warm rate) once its working set is in that CPU's cache. The cache warms after `-w` = 10 ticks, and the cache size is `-M`. Flags: `-n` CPUs, `-L` jobs, `-A` affinity, `-p` per-CPU queues, `-P` peek interval for work stealing, `-t`/`-T`/`-C` tracing, `-c` answers. All times below are from `./multi.py … -c`.

## Problem 1
**Q:** `./multi.py -n 1 -L a:30:200`: one job, runtime 30, working set 200. How long does it take?

**Ans:** **30 ticks.** The default cache (100) is smaller than the working set (200), so the cache never becomes warm. Job `a` runs at normal speed, 1 unit per tick.

## Problem 2
**Q:** Make the working set fit: `-M 300`. Predict, then check.

**Ans:** **20 ticks.** The first 10 ticks run cold and do 10 units of work while the cache warms up. Then the cache is warm, so the job runs at 2 units/tick: the remaining 20 units take 10 more ticks. Total = 10 + 10 = **20**.

## Problem 3
**Q:** Rerun Problem 1 with `-T` (time left). How does the second column go down?

**Ans:** By **1 per tick** for the whole run (30 → 0), because the cache is never warm. With `-M 300` it would go down by 1 per tick for 10 ticks, then by **2** per tick.

## Problem 4
**Q:** Use `-C` to show cache status. When does `a`'s cache become warm? How does `-w` change it?

**Ans:** With `-M 300`, the cache shows `w` (warm) from tick **10**, the default warmup time. `-w 5` makes it warm at tick 5, so the job finishes sooner (5 + 25/2 → ~18 ticks). A large `-w` (e.g., 30) means it never gets warm before the job ends.

## Problem 5
**Q:** `./multi.py -n 2 -L a:100:100,b:100:50,c:100:50` with a central round-robin scheduler. Predict, check, and inspect with `-t -C`.

**Ans:** **150 ticks.** That's 300 units of work on 2 CPUs with **no cache benefit**. One shared queue means each job keeps moving to whichever CPU is free. Every time a job lands on a CPU, that cache holds someone else's data, so the job never runs warm long enough to speed up. → **poor cache affinity** (SQMS problem from CH10).

## Problem 6
**Q:** Pin jobs with `-A a:0,b:1,c:1`. Predict and explain. Would other placements be better or worse?

**Ans:** **110 ticks** (vs 150).
- CPU 0 runs only `a` (ws 100 = fits the 100-unit cache): 10 ticks cold + 45 ticks warm → done at 55.
- CPU 1 runs `b` and `c` (50 + 50 = 100 → **both fit together**): after warming, each runs 2× faster → done at **110**.

| Placement | Time | Why |
|---|---|---|
| a:0, b:1, c:1 | **110** | Each CPU's combined working set fits its cache |
| a:0, b:0, c:1 | 200 | `a` + `b` = 150 > 100 on CPU 0 → CPU 0's cache never warms, 200 units run cold |
| central RR | 150 | No affinity at all |

![OSTEP_HW_CH10_affinity|750](../Picture/OSTEP_HW_CH10_affinity.png)

## Problem 7
**Q:** Jobs `a:100:100,b:100:100,c:100:100`. Use `-M 50` on 1, 2, 3 CPUs, then repeat with `-M 100`. What happens as CPUs scale?

**Ans:**
| CPUs | Cache 50 | Cache 100 |
|---|---|---|
| 1 | 300 | 300 |
| 2 | 150 | 150 |
| 3 | 100 | **55** |
- Cache 50: no job ever fits → linear speed-up only (300/n).
- Cache 100 on 3 CPUs: each job gets **its own CPU** and its working set fits → 10 cold ticks + 45 warm ticks = 55. That's **super-linear speed-up** (5.5× with 3 CPUs), because the total cache grows with the number of CPUs.
- On 1–2 CPUs with cache 100, jobs still share CPUs and keep evicting each other, so there's no warm benefit.

## Problem 8
**Q:** Same workload as Problem 5 with per-CPU queues (`-p`). Compare to hand-set affinity. How does the peek interval `-P` matter? How does it scale?

**Ans:**
| Setup | Time |
|---|---|
| central RR | 150 |
| hand affinity (`-A a:0,b:1,c:1`) | 110 |
| `-p` (default peek) | 100 |
| `-p -P 5` | **90** |
| `-p -P 30` | 100 |
| `-p -P 100` | 130 |
| `-p`, 3 CPUs | 55 |
- Per-CPU queues keep jobs on one CPU (affinity), and **work stealing** fixes load imbalance (e.g., when CPU 0 finishes `a` early, it steals from CPU 1).
- **Peek interval**: frequent peeking (`-P 5`) balances load quickly → best time. Rare peeking (`-P 100`) leaves a CPU idle or overloaded for a long time. (In a real system each peek also costs overhead.)
- It **scales well**: with 3 CPUs each job gets its own queue and warm cache → 55.

## Problem 9
**Q:** Generate random workloads and predict their performance across CPU counts, cache sizes and scheduling options.

**Ans:** Rules of thumb that predicted all the runs above:
1. **No cache fit** → time ≈ total work / CPUs.
2. **Working sets on each CPU fit its cache** → each job runs `warmup` ticks cold, then the rest at 2× speed.
3. A **single shared queue** throws away cache affinity. **Affinity / per-CPU queues** keep it.
4. **Work stealing** fixes imbalance. Peek often enough to avoid idle CPUs, but not so often that the overhead dominates.
5. More CPUs = more total cache → speed-up can be **super-linear**.
