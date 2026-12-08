# CH28 HW – Locks (`x86.py`)

> **Context.** Homework for CH28 (Locks). The same `x86.py` simulator as CH26 runs lock implementations written in its assembly: `flag.s` (plain load/store flag), `test-and-set.s` (`xchg`), `peterson.s`, `ticket.s` (`fetchadd`), `yield.s` and `test-and-test-and-set.s`. Each one protects `count++` in a loop of `%bx` iterations. New flag: `-P` gives an exact schedule (e.g., `-P 0011` = 2 instructions of thread 0, then 2 of thread 1). Results were checked with `-c`. "Instructions" means the instructions actually executed, counted from the trace.

## Problem 1
**Q:** Read `flag.s`. Explain the assembly.

**Ans:** It tries to build a lock from a plain memory flag:
```asm
.acquire
mov  flag, %ax      # load flag
test $0, %ax        # is it 0 (free)?
jne  .acquire       # no → spin
mov  $1, flag       # yes → set it to 1 (take the lock)
mov  count, %ax     # critical section: count++
add  $1, %ax
mov  %ax, count
mov  $0, flag       # release
```
**Bug**: the test (`mov flag`) and the set (`mov $1, flag`) are **two separate instructions**. If an interrupt falls between them, both threads see 0 and both enter the critical section.

## Problem 2
**Q:** Run with defaults (`-M flag,count -R ax,bx -c`). Does it work? What is the final value of `flag`?

**Ans:** **Yes, here.** With the default interval (50), each thread finishes its single iteration without being interrupted. Final `flag = 0` (released), `count = 2`.

## Problem 3
**Q:** Change `%bx` with `-a bx=2,bx=2`. What happens?

**Ans:** Each thread loops twice, and it still works by luck: `count = 4`. With 22 instructions per thread and an interval of 50, no interrupt lands between test and set.

## Problem 4
**Q:** Set `bx` high (e.g., 100) and vary `-i`. Which intervals give good or bad results?

**Ans:** The correct answer is 200.

| `-i` | 1 | 2 | 3 | 4 | 5 | 6 | 9 | 10 | 11 | 20 | 50 | 100 | 1000 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| count | 100 | 100 | 133 | 167 | 175 | 183 | 188 | 193 | **200** | 179 | 185 | 181 | **200** |
- Almost every interval breaks **mutual exclusion**. Only intervals that happen to align with the 11-instruction loop body (11, 1000) give 200. That's luck, not correctness: **flag.s is not a lock**.

## Problem 5
**Q:** Read `test-and-set.s`. How do `xchg`-based acquire and release work?

**Ans:**
```asm
.acquire
mov  $1, %ax
xchg %ax, mutex     # atomically: old = mutex; mutex = 1; ax = old
test $0, %ax        # old value 0 → lock was free and now it's ours
jne  .acquire       # old value 1 → someone holds it, spin
...critical section...
mov  $0, mutex      # release: a plain store is enough
```
`xchg` does the **test and the set in one atomic instruction**, so two threads can't both see 0.

## Problem 6
**Q:** Run `test-and-set.s` with many `-i` values. Does it always work? When is the CPU used inefficiently? How would you quantify it?

**Ans:** **It always works**: `count = 200` for every interval tried (1, 2, 3, 4, 5, 7, 10, 13, 50, 100, 1000).
**Inefficiency** happens when the lock holder is preempted inside the critical section. The other thread then **spins for its whole time slice**. To quantify it, count the extra instructions compared with the no-contention ideal (200 iterations × 11 instructions + 2 halts = **2202**):

| `-i` | Instructions executed | Failed `xchg` | Overhead |
|---|---|---|---|
| 1 | 3002 | 200 | 36% |
| 10 | 2986 | 196 | 36% |
| 50 | 3354 | 288 | **52%** |
Longer slices → longer spinning per preemption.

## Problem 7
**Q:** Use `-P` to build specific schedules, e.g., one thread acquires the lock and then the other tries. What else should you test?

**Ans:** `-P 0000011111111110000000 -a bx=1,bx=1`: thread 0 takes the lock and is preempted **inside** the critical section. Thread 1 then spins (`xchg` returns 1, three times) until thread 0 runs again and releases:
```
mutex count   Thread 0              Thread 1
    1     0   xchg %ax, mutex   ← acquired
    1     0   mov count, %ax
    1     0   --- Interrupt ---
    1     0                         xchg %ax, mutex   ← returns 1, spin
    1     0                         xchg %ax, mutex   ← spin
    1     0   --- Interrupt ---
    1     1   mov %ax, count
    0     1   mov $0, mutex     ← released
```
Other cases worth testing: a switch **between** `xchg` and `test` (must still be safe); a switch right **after release** (the other thread should get the lock); both threads trying at the same time (exactly one must win); and fairness (can one thread win again and again?).

## Problem 8
**Q:** Read `peterson.s`. Explain how it works.

**Ans:** Peterson's algorithm uses only loads and stores (no atomic instructions):
```c
flag[self] = 1;            // "I want in"
turn = 1 - self;           // "but you go first"
while (flag[1-self] == 1 && turn == 1-self)
    ;                      // spin while the other wants in AND it's their turn
// critical section
flag[self] = 0;
```
If both threads want in, `turn` breaks the tie. **Whoever wrote `turn` last** waits. In the assembly, `%bx` = self, `%cx` = 1 − self, and `0(%fx,%bx,4)` indexes `flag[]`.

## Problem 9
**Q:** Run `peterson.s` with different `-i` (thread IDs `-a bx=0,bx=1`). What do you see?

**Ans:** `count = 2` (correct) for every interval (1–50) and for random intervals with several seeds. Only the **cost** changes:

| `-i` | 1 | 2 | 4 | 5 | 7 | 15 | 50 |
|---|---|---|---|---|---|---|---|
| Instructions | 45 | 45 | 36 | 54 | 33 | 30 | 30 |
At `-i ≥ 15` there's no contention (30 instructions = straight through). Small intervals make the threads spin in `.spin1`/`.spin2`.

## Problem 10
**Q:** Use `-P` to show that Peterson gives mutual exclusion and avoids deadlock. Which cases must you check?

**Ans:** The critical case is **both threads in the entry protocol at the same time**:
```
-P 000000111111110000011111  (-a bx=0,bx=1 -M flag,turn,count)
T0: flag[0]=1, turn=1            ← T0 wants in, defers to T1
T1: flag[1]=1, turn=0            ← T1 wants in, defers to T0 (wrote turn LAST)
T1: flag[0]==1 && turn==0 → spin
T0: flag[1]==1 but turn==0 ≠ 1 → T0 ENTERS, count = 1, flag[0] = 0
T1: flag[0]==0 → T1 enters
```
- **Mutual exclusion**: both threads can't pass, because `turn` holds a single value and the thread that wrote it last waits.
- **No deadlock**: the same single `turn` value always lets one of them through.
- Also check: only one thread wants in (it enters immediately, since `flag[other] = 0`), and a thread re-entering right after releasing.

## Problem 11
**Q:** Compare `ticket.s` with the chapter's ticket lock. Run with `-a bx=1000,bx=1000`. Do threads spin a lot?

**Ans:** It matches the chapter: `myturn = fetchadd(ticket)`, spin `while (turn != myturn)`, release with `fetchadd(turn)`. Result: `count = 2000` (correct). But there is **lots of spinning**:
```
instructions executed: 99,463
  of which turn checks:  26,487 spin iterations (× 3 instructions ≈ 79,000)
useful work ≈ 2000 × 13 ≈ 26,000 → ~73% of the CPU wasted
```
A waiter can't do anything until the holder runs again, so it spins through its whole slice.

## Problem 12
**Q:** How does the code behave as you add threads?

**Ans:** (`bx=100` each)

| Threads | Instructions | Spin checks | count |
|---|---|---|---|
| 2 | 9,463 | 2,487 | 200 |
| 3 | 14,424 | 3,807 | 300 |
| 4 | 19,286 | 5,094 | 400 |
| 6 | 29,010 | 7,668 | 600 |
Still **correct and fair** (strict FIFO order), but the waste grows with the thread count. With N threads, up to N − 1 of them spin through their time slices while one holder waits to be scheduled. Spinning doesn't scale on one CPU.

## Problem 13
**Q:** Find a case where `test-and-set.s` wastes cycles spinning but `yield.s` doesn't. How many instructions are saved? When does it happen?

**Ans:** The case: the lock holder is **preempted inside the critical section** (Problem 7). TAS spins until its slice ends. `yield.s` gives up the CPU after **one** failed `xchg`, so the holder runs again right away. (`bx=100`, `-i 50`)

| Threads | test-and-set.s | yield.s | Saved |
|---|---|---|---|
| 2 | 3,354 | 2,334 | 1,020 (30%) |
| 3 | 7,287 | 3,699 | 3,588 (49%) |
| 4 | 11,856 | 5,196 | 6,660 (56%) |

![OSTEP_HW_CH28_lock_cost|750](../Picture/OSTEP_HW_CH28_lock_cost.png)
The saving grows with **thread count and slice length**: every waiter that would have spun a full slice now costs only ~5 instructions.

## Problem 14
**Q:** What does `test-and-test-and-set.s` do? What does it save over `test-and-set.s`?

**Ans:** It **reads** the lock with a normal load first and only tries the atomic `xchg` when the lock looks free:
```asm
.acquire
mov  mutex, %ax     # plain read: spin here while locked
test $0, %ax
jne .acquire
mov  $1, %ax
xchg %ax, mutex     # only now try the atomic swap
test $0, %ax
jne .acquire
```
- On **real multiprocessors** it saves **cache-coherence traffic**. Spinning on a plain load hits in the local cache (shared state). Each `xchg` is a write, so spinning on `xchg` keeps bouncing the cache line between cores.
- In this **single-CPU simulator** there is no cache, so it **doesn't** save instructions. It actually runs more (4,257 vs 3,354 for 2 threads) because each attempt is longer.
