# Scheduling: Introduction

> Context: CH06 gave the **mechanism** (context switch); now the **policy** — which process runs next? Start from unrealistic **workload assumptions**, relax them one by one, and judge each policy by a **metric**. Two metrics pull against each other: **turnaround time** and **response time**.

## 1. Workload Assumptions (relaxed one by one)
1. Each job runs for the **same amount of time**.
2. All jobs **arrive at the same time**.
3. Once started, each job **runs to completion**.
4. All jobs **only use the CPU** (no I/O).
5. The **run-time** of each job is **known**.

## 2. Metrics
| Metric | Formula | Type |
|---|---|---|
| **Turnaround time** | `T_turnaround = T_completion − T_arrival` | Performance |
| **Response time** | `T_response = T_firstrun − T_arrival` | Interactivity |
- **Fairness** (e.g., Jain's Fairness Index) is another metric; performance and fairness often conflict.

## 3. Policies for Turnaround Time
![OSTEP_CH07_fifo_sjf_stcf|750](Picture/OSTEP_CH07_fifo_sjf_stcf.png)

| Policy | Idea | Example result |
|---|---|---|
| **FIFO / FCFS** | Run in arrival order | A, B, C = 10 s each → finish 10, 20, 30 → avg **20** (Fig 7.1) |
| FIFO, relax (1) | A = 100 s, B = C = 10 s | finish 100, 110, 120 → avg **110** (Fig 7.2) → **convoy effect** |
| **SJF** (Shortest Job First) | Run the shortest job first | B, C, A → 10, 20, 120 → avg **50** (Fig 7.3); **optimal** if all arrive together |
| SJF, relax (2) | A at t=0, B, C at t=10 | A already running (**non-preemptive**) → (100 + 100 + 110)/3 = **103.33** (Fig 7.4) |
| **STCF / PSJF** (Shortest Time-to-Completion First) | Relax (3): **preempt** — on each arrival run the job with least time left | A 0–10, B 10–20, C 20–30, A 30–120 → (120 + 10 + 20)/3 = **50** (Fig 7.5) |
- **Convoy effect**: short jobs stuck behind one heavyweight job (one cart with a full load in a grocery line).

> 💡 **Preemptive schedulers**: modern schedulers stop one job to run another (via the timer interrupt + context switch). Batch-era schedulers were non-preemptive.

> 💡 **Principle of SJF**: "shortest job first" helps average turnaround anywhere there's a queue (e.g., "10 items or less" checkout lanes).

## 4. Response Time and Round Robin
- Time-shared users want **interactivity** → STCF is bad here (C waits for A and B). STCF example response: (0 + 5 + 10)/3 = **3.33**.
- **Round Robin (RR)**: run each job for a **time slice** (**scheduling quantum**), then switch to the next in the queue. The slice must be a **multiple of the timer-interrupt period**.

![OSTEP_CH07_rr_and_io|750](Picture/OSTEP_CH07_rr_and_io.png)

- A, B, C = 5 s each, 1 s slice: avg response **1** (RR) vs **5** (SJF) (Figs 7.6, 7.7).
- But RR turnaround: A, B, C finish at 13, 14, 15 → avg **14** — among the **worst**, because it stretches every job out.

### Time slice length
| Shorter slice | Longer slice |
|---|---|
| Better response time | Amortizes switch cost |
| **Context-switch cost** dominates (save/restore registers + lost cache, TLB, branch-predictor state) | Less responsive |

> 💡 **Amortization**: 10 ms slice with a 1 ms switch → ~10% wasted; 100 ms slice → < 1%.

| Policy | Turnaround | Response | Fair? |
|---|---|---|---|
| SJF / STCF | ✅ Good | ❌ Bad | ❌ |
| RR | ❌ Bad | ✅ Good | ✅ |
- An inherent trade-off: you can't have both — **fair policies hurt turnaround**.

## 5. Incorporating I/O
- Relax (4): a job that issues I/O **blocks** (can't use the CPU); the scheduler runs another job; when the I/O completes (interrupt), the job becomes **ready** again.
- Example: A = 50 ms of CPU in five 10 ms bursts with 10 ms I/O between; B = 50 ms CPU-only.
  - Treat each 10 ms burst of A as an **independent job** → under STCF, A's burst runs, then B runs while A waits for I/O → **overlap** (Fig 7.9).

> 💡 **Overlap enables higher utilization**: start one operation, then switch to other work (also disk I/O, remote messages).

## 6. No More Oracle
- Assumption (5) is the worst: the OS usually **doesn't know** how long a job will run.
- Next chapter: **MLFQ** uses the **recent past to predict the future** → good turnaround *and* response without an oracle.
