# CH09 HW – Proportional Share (`lottery.py`)

> **Context.** Homework for CH09 (Lottery / stride / CFS). `lottery.py` simulates lottery scheduling. Flags: `-s` seed, `-j` number of random jobs, `-l len:tickets,…` explicit jobs, `-q` quantum, `-c` answers. Each tick: winner = random number % total tickets, then walk the job list (Fig 9.1). **Unfairness U** = (finish time of the first job) / (finish time of the second job); U = 1 is perfectly fair. Numbers below come from running the simulator (30–200 seeds per experiment).

## Problem 1
**Q:** Compute the solutions for 3 jobs with seeds 1, 2 and 3.

**Ans:**
| Seed | Jobs (length, tickets) | Finish order and time |
|---|---|---|
| 1 | J0 (1, 84), J1 (7, 25), J2 (4, 44) | J0 @2, J2 @6, J1 @12 |
| 2 | J0 (9, 94), J1 (8, 73), J2 (6, 30) | J0 @14, J1 @22, J2 @23 |
| 3 | J0 (2, 54), J1 (3, 60), J2 (6, 6) | J1 @4, J0 @5, J2 @11 |
- How to compute each tick: `winner = random % total_tickets`. Walk the jobs in order, adding up tickets, until `counter > winner`. A finished job's tickets are removed from the total.
- Seed 3: J2 has only 6 of 120 tickets, so it barely runs until J0 and J1 finish.

## Problem 2
**Q:** Two jobs of length 10: job 0 with 1 ticket, job 1 with 100 (`-l 10:1,10:100`). Will job 0 ever run before job 1 finishes? How often?

**Ans:** **Rarely.** Job 0 wins each draw with probability 1/101. It runs at least once during job 1's 10 ticks with probability 1 − (100/101)^10 ≈ **9.4%**. Measured: **20 of 200 seeds (10%)**.
- A large ticket imbalance makes lottery act like **strict priority**: the low-ticket job is effectively starved until the rich job finishes.

## Problem 3
**Q:** Two jobs of length 100 with 100 tickets each (`-l 100:100,100:100`). How unfair is the scheduler?

**Ans:** Fairly fair. Over 30 seeds: mean **U = 0.94**, worst U = 0.875. The first job finishes on average only ~6% earlier than the second. Over 200 draws, the randomness mostly averages out.

## Problem 4
**Q:** How does that change as the quantum `-q` grows?

**Ans:** Unfairness **gets worse**. A bigger quantum means **fewer** lottery draws in the same amount of work, so there is less averaging.

![OSTEP_HW_CH09_unfairness|650](../Picture/OSTEP_HW_CH09_unfairness.png)

| Quantum | Draws needed | Mean U (30 seeds) | Worst U |
|---|---|---|---|
| 1 | 200 | 0.944 | 0.875 |
| 10 | 20 | 0.847 | 0.650 |
| 50 | 4 | 0.633 | 0.500 |

## Problem 5
**Q:** Make a version of the chapter's fairness graph (Fig 9.2). What else is worth exploring? What would it look like with a stride scheduler?

**Ans:**
- **Lottery (Fig 9.2)**: x = job length (1 → 1000), y = mean U. U starts low (~0.5) for very short jobs and climbs toward 1 as jobs get longer. You only get fairness **in the long run**.
- **Stride scheduler**: deterministic, so U is ~**1 for any job length**. The two jobs alternate exactly. At worst one job finishes one quantum earlier: U = (2L − 1)/2L for jobs of length L, which is ≈ 1 even for small L. The curve would be a flat line at the top.
- Other things to explore: unequal tickets (does the share match the ticket ratio?), many jobs, the effect of the quantum (Problem 4), and new jobs arriving mid-run.
