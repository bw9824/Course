# Scheduling: The Multi-Level Feedback Queue

> Context: CH07 left two goals: good **turnaround** (needs SJF, which needs job lengths) and good **response** (RR). **MLFQ** (Corbató, CTSS 1962 — Turing Award) gets both **without knowing job lengths** by **learning from history**: it watches how each job behaves and adjusts its priority.

## 1. Basic Rules
- Several **queues**, each with a different **priority level**. A ready job is in exactly one queue.
- **Rule 1**: If Priority(A) > Priority(B), A runs (B doesn't).
- **Rule 2**: If Priority(A) = Priority(B), A & B run in **RR**.
- Priority comes from **observed behavior**: gives up the CPU often (waiting for keyboard) → stays high; uses the CPU intensively for long → drops.

![OSTEP_CH08_mlfq_queues|550](Picture/OSTEP_CH08_mlfq_queues.png)

## 2. Attempt #1: How to Change Priority
- **Allotment**: how much time a job may spend at one level before its priority drops (here: one time slice).
- **Rule 3**: A new job enters at the **highest** priority (topmost queue).
- **Rule 4a**: Uses up a whole allotment → priority **reduced** (moves down one queue).
- **Rule 4b**: Gives up the CPU before the allotment ends (e.g., I/O) → **stays** at the same priority.

![OSTEP_CH08_mlfq_behaviour|800](Picture/OSTEP_CH08_mlfq_behaviour.png)

| Example | What happens |
|---|---|
| 1. Single long-running job (Fig 8.2) | Starts at Q2, drops one level each 10 ms slice, ends in Q0 |
| 2. Short job arrives (Fig 8.3 left) | B enters at the top, finishes in two slices before reaching the bottom → MLFQ **approximates SJF** |
| 3. Interactive job (Fig 8.3 right) | B runs 1 ms then does I/O → stays at top priority → quick response |
- Idea: MLFQ doesn't know if a job is short, so it **assumes it is**; long jobs sink slowly.

### Problems with Attempt #1
1. **Starvation**: many interactive jobs → long-running jobs never get the CPU.
2. **Gaming the scheduler**: issue an I/O just before the slice ends → keep top priority and monopolize the CPU.
3. **Changing behavior**: a CPU-bound job that becomes interactive stays stuck at the bottom.

> 💡 **Scheduling must be secure from attack**: a scheduler is a security policy; a bad policy lets one process deny service to others.

## 3. Attempt #2: The Priority Boost
- **Rule 5**: After some time period **S**, move **all** jobs to the topmost queue.
- Fixes starvation (everyone gets RR at the top) and changing behavior.
- Fig 8.4: without boost the long job starves; with a boost every 100 ms it runs periodically.
- **S** is a **voo-doo constant** (Ousterhout's Law — avoid them): too high → starvation; too low → interactive jobs lose their share.

## 4. Attempt #3: Better Accounting
- Replace Rules 4a/4b with:
- **Rule 4**: Once a job uses up its **time allotment** at a level (**regardless of how many times it has given up the CPU**), its priority is reduced.
- Fig 8.5: with this rule the gaming job steadily drops through the queues anyway.

## 5. Tuning MLFQ and Other Issues
- How many queues? Slice size per queue? Allotment? How often to boost?
- Common: **high-priority queues → short slices** (interactive, ~10 ms); **low-priority queues → long slices** (CPU-bound, 100s of ms). Fig 8.6: 10 ms / 20 ms / 40 ms.

| System | Approach |
|---|---|
| **Solaris TS** class | **Table-driven**: ~60 queues, slices from ~20 ms (top) to a few hundred ms (bottom), boost about every 1 s; admins can edit the table |
| **FreeBSD** (4.3) | **Formula**: priority from how much CPU the job has used, with usage **decayed** over time |
| Others | Reserve top priorities for OS work; user **advice** via `nice` |

> 💡 **Use advice where possible**: the OS rarely knows everything; hints help (`nice` for scheduling, `madvise` for memory, informed prefetching for files).

## 6. Final MLFQ Rules
| Rule | Statement |
|---|---|
| 1 | Priority(A) > Priority(B) → A runs (B doesn't) |
| 2 | Priority(A) = Priority(B) → A & B run in RR using the queue's time slice (quantum) |
| 3 | A new job is placed at the highest priority (topmost queue) |
| 4 | Once a job uses up its time allotment at a level (regardless of how many times it gave up the CPU), its priority is reduced |
| 5 | After some period S, move all jobs to the topmost queue |
- Used (with variants) in BSD UNIX, Solaris, Windows NT and later Windows.
