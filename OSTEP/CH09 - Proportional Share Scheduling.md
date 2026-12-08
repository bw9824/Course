# Scheduling: Proportional Share

> Context: MLFQ (CH08) optimizes turnaround and response. A **proportional-share** (fair-share) scheduler has a different goal: guarantee each job a **certain percentage of the CPU**. Three designs: **lottery** (random), **stride** (deterministic), and Linux **CFS** (virtual runtime).

## 1. Tickets Represent Your Share
- **Tickets** = a job's share of a resource. A has 75, B has 25 → A should get **75%**, B **25%**.
- **Lottery scheduling**: every time slice, draw a random winning ticket in [0, total); the holder runs.
- **Probabilistic**: correct only **on average**. E.g., over 20 slices B might win 4 times instead of the expected 5.

![OSTEP_CH09_lottery|650](Picture/OSTEP_CH09_lottery.png)

> 💡 **Use randomness**: avoids corner-case worst behavior (cf. LRU), needs almost no state per process, and is fast.

## 2. Ticket Mechanisms
| Mechanism | Meaning / example |
|---|---|
| **Ticket currency** | A user hands out tickets in their own currency; the system converts to global value. A (100 global) gives A1, A2 500 each of its 1000 → **50 global** each; B (100 global) gives B1 10 of its 10 → **100 global**; lottery runs over **200** global tickets |
| **Ticket transfer** | A client temporarily gives its tickets to a server so the server works faster on its behalf |
| **Ticket inflation** | A process raises/lowers its own tickets — only safe among processes that **trust** each other |

## 3. Implementation (Fig 9.1)
```c
// counter: used to track if we've found the winner yet
int counter = 0;
// winner: call some random number generator to get a value >= 0 and <= (totaltickets - 1)
int winner = getrandom(0, totaltickets);
// current: use this to walk through the list of jobs
node_t *current = head;
while (current) {
    counter = counter + current->tickets;
    if (counter > winner)
        break;                 // found the winner
    current = current->next;
}
// 'current' is the winner: schedule it...
```
- Only needs a good random number generator + a list. Sorting the list by **descending** tickets → fewer iterations on average.

## 4. Fairness Metric
- **Unfairness U** = (time the first job finishes) / (time the second job finishes), for two jobs with the same tickets and run time R. Perfect = **1**.
- R = 10: first done at 10, second at 20 → U = 0.5.
- Fig 9.2: short jobs → U well below 1; U → 1 only as jobs run long (randomness evens out).

## 5. How to Assign Tickets?
- Open problem ("ticket-assignment problem"). One option: let users decide how to split their tickets.

## 6. Stride Scheduling (deterministic)
- **stride = BIG_NUMBER / tickets**. With 10,000: A (100 tickets) → **100**, B (50) → **200**, C (250) → **40**.
- Each job has a **pass** value (starts at 0). Run the job with the **lowest pass**, then `pass += stride`.
```c
curr = remove_min(queue);     // pick client with min pass
schedule(curr);               // run for quantum
curr->pass += curr->stride;   // update pass using stride
insert(queue, curr);          // return curr to queue
```
| Pass(A) stride 100 | Pass(B) stride 200 | Pass(C) stride 40 | Who runs? |
|---|---|---|---|
| 0 | 0 | 0 | A |
| 100 | 0 | 0 | B |
| 100 | 200 | 0 | C |
| 100 | 200 | 40 | C |
| 100 | 200 | 80 | C |
| 100 | 200 | 120 | A |
| 200 | 200 | 120 | C |
| 200 | 200 | 160 | C |
| 200 | 200 | 200 | ... |
- Over one cycle: C 5×, A 2×, B 1× = exactly **250 : 100 : 50**.
- Downside: **global state** — what pass value should a new job get? (0 → it monopolizes the CPU.) Lottery has no such problem.

## 7. Linux Completely Fair Scheduler (CFS)
- Goal: divide the CPU fairly, **very efficiently** (scheduling uses ~5% of datacenter CPU time).
- Each job accumulates **vruntime** while running; CFS picks the job with the **lowest vruntime**.

| Parameter | Value | Role |
|---|---|---|
| **sched_latency** | 48 ms | time slice = sched_latency / n → n = 4 → **12 ms** |
| **min_granularity** | 6 ms | lower bound: n = 10 would give 4.8 ms → raised to **6 ms** |
| Timer interrupt | ~1 ms | CFS checks at each tick → slices may be slightly imprecise |

![OSTEP_CH09_cfs|750](Picture/OSTEP_CH09_cfs.png)

### Weighting (niceness)
- `nice` from **−20 to +19** (default 0); lower nice = higher priority. Mapped to **weights**:

| nice | −20 | −5 | 0 | 5 | 10 | 19 |
|---|---|---|---|---|---|---|
| weight | 88761 | 3121 | **1024** | 335 | 110 | 15 |
```
time_slice_k = (weight_k / Σ_i weight_i) × sched_latency          (Eq 9.1)
vruntime_i   = vruntime_i + (weight_0 / weight_i) × runtime_i      (Eq 9.2, weight_0 = 1024)
```
- A (nice −5) and B (nice 0): A gets 3121 / (3121 + 1024) ≈ 3/4 of 48 ms ≈ **36 ms**, B ≈ **12 ms**.
- The table keeps **ratios**: only the **difference** in nice values matters (A −5 vs B 0 gives the same split as A 5 vs B 10).
- Higher-priority jobs' vruntime grows **slower** → they are picked more often.

### Red-black trees
- Runnable jobs in a **red-black tree** keyed by vruntime → **O(log n)** insert/delete, minimum is the leftmost node (vs O(n) for a sorted list).
- **Sleeping** jobs are removed from the tree.

> 💡 **Use efficient data structures**: a list is fine for a few jobs, not for thousands on a server.

### I/O and sleeping processes
- A job that slept a long time would wake with a tiny vruntime and **monopolize** the CPU.
- Fix: on wake-up, set its vruntime to the **minimum vruntime in the tree**. Cost: jobs that sleep for short periods often may not get their fair share.
- Note: Linux 6.6+ replaced CFS with **EEVDF** as the default.

## 8. Summary
| | Lottery | Stride | CFS |
|---|---|---|---|
| Decision | Random | Deterministic | Lowest vruntime |
| Accuracy | On average | Exact each cycle | Weighted fair |
| Global state | None (new jobs easy) | Pass values | vruntime + RB tree |

> ⚠️ Proportional share doesn't mesh well with I/O, and ticket/priority assignment is hard → best where shares are easy to define (e.g., VM CPU shares in a datacenter; VMware also used tickets for **memory** shares).
