# CH30 HW – Condition Variables (producer/consumer code)

> **Context.** Homework for CH30 (Condition Variables). Real C producer/consumer programs from `ostep-homework/threads-cv`:
> - `main-two-cvs-while.c`: correct (2 CVs + `while`)
> - `main-one-cv-while.c`: one CV
> - `main-two-cvs-if.c`: `if` instead of `while`
> - `main-two-cvs-while-extra-unlock.c`: releases the lock around `put`/`get`
>
> Flags: `-p`/`-c` number of producers/consumers, `-m` buffer size, `-l` items per producer, `-P`/`-C` **sleep strings** (sleep 1 s at point `p0..p6` / `c0..c6`, one `:`-separated string per thread), `-v` trace, `-t` total time. `main` adds one END-OF-STREAM (EOS) per consumer at the end. The trace columns are `NF` (num_full), the buffer (`*` = use_ptr), and the point each thread just reached. All runs below are real.

Instrumented consumer (p0–p6 are the matching points in the producer):
```c
while (tmp != END_OF_STREAM) { c0;
    Mutex_lock(&m);            c1;
    while (num_full == 0) {    c2;
        Cond_wait(&fill, &m);  c3;
    }
    tmp = do_get();            c4;
    Cond_signal(&empty);       c5;
    Mutex_unlock(&m);          c6;
}
```

## Problem 1
**Q:** Study `main-two-cvs-while.c`. What should happen when it runs?

**Ans:** It is the chapter's **correct** bounded buffer. Producers wait on `empty` while the buffer is full, and consumers wait on `fill` while it is empty. Each side signals the **other** CV, and every wait is re-checked in a `while`. Every item is consumed exactly once, and every consumer finally gets an EOS and exits.

## Problem 2
**Q:** One producer and one consumer, a few values. Start with buffer size 1, then increase it. Predict `num_full` with `-m 10 -l 100` when the consumer sleep string changes from the default to `-C 0,0,0,0,0,0,1`.

**Ans:**
- `-m 1`: strict **ping-pong**. NF goes 0 → 1 → 0 → 1… (p4 fills, c4 empties).
- `-m 3`: the producer can run ahead, so NF climbs as high as the scheduler allows.
- Distribution of NF values seen in the trace, `-m 10 -l 100`:

| Consumer sleep | NF seen (count of trace lines) |
|---|---|
| default (no sleep) | NF=0: 530, NF=1: 478 → the consumer keeps up; the buffer stays almost empty |
| `-C 0,0,0,0,0,0,1` (sleep 1 s after each get) | NF=**10**: 720, NF=9: 369, others ≈ 10 each → the buffer is almost always **full** |
With a slow consumer, the producer fills all 10 slots and then waits on `empty`. Each time the consumer takes one item, the producer refills it right away.

## Problem 3
**Q:** If possible, run on different systems (e.g., Mac and Linux). Does the behaviour differ?

**Ans:** The **result** is the same everywhere (every item consumed once). The **interleavings** differ: each OS schedules threads differently, and macOS doesn't offer the same wake-up order for `pthread_cond_signal`. The NF distribution and which consumer gets which item will vary. (Measured here on Linux only.)

## Problem 4
**Q:** Predict the total time of `./main-two-cvs-while -p 1 -c 3 -m 1 -C 0,0,0,1,0,0,0:0,0,0,1,0,0,0:0,0,0,1,0,0,0 -l 10 -v -t`.

**Ans:** **≈ 13 s (measured 13.01 s).** Each consumer sleeps 1 s at `c3`, right after waking from `cond_wait`, **while holding the lock**. There are 10 items + 3 EOS = 13 gets. With a 1-slot buffer, each get is preceded by one wake-up-and-sleep, all **serialised** by the lock → ~13 × 1 s.

## Problem 5
**Q:** Change the buffer size to 3 (`-m 3`). Does the total time change?

**Ans:** **Barely: 12.01 s.** The sleep still happens **inside** the lock, so consumers can't overlap. A bigger buffer only lets a consumer sometimes find an item without waiting (one fewer sleep).

## Problem 6
**Q:** Move the sleep to `c6`: `-C 0,0,0,0,0,0,1:…` with `-m 1`. Predict the time.

**Ans:** **≈ 5 s (measured 5.00 s).** `c6` comes **after** `Mutex_unlock`, so the 3 consumers sleep **in parallel**. 13 gets across 3 consumers → ⌈13/3⌉ ≈ 5 rounds of 1 s.

## Problem 7
**Q:** Same with `-m 3`. Predict.

**Ans:** **5.00 s** again. The bottleneck is the consumers' sleeps (in parallel, outside the lock), not the buffer size. 💡 Doing slow work **outside** the critical section is what gives you parallelism.

## Problem 8
**Q:** `main-one-cv-while.c`: with 1 producer, 1 consumer and buffer size 1, find a sleep string that causes a problem.

**Ans:** **You can't.** With exactly one producer and one consumer, whoever is sleeping on the single CV is always "the other side", so every `signal` wakes the right thread. Tested, e.g., `-P 0,0,0,0,0,0,1 -l 5`: it finishes normally.

## Problem 9
**Q:** Now with **two consumers**. Build sleep strings that cause a problem.

**Ans:** `./main-one-cv-while -p 1 -c 2 -m 1 -l 3 -P 0,0,0,0,0,0,1` **hangs** (killed by `timeout`, exit code 124). The end of the trace:
```
  1 [*EOS ] [main: added end-of-stream marker]   ← EOS #1; main now waits to add EOS #2 (buffer full)
  1 [*EOS ]       c3     ← C1 wakes
  0 [*--- ]       c4     ← C1 takes EOS #1
  0 [*--- ]       c5     ← C1 signals the ONE cv … and wakes C0, not main!
  0 [*--- ]       c6     ← C1 exits
  0 [*--- ]    c3        ← C0 wakes
  0 [*--- ]    c2        ← buffer empty → C0 waits again.  main and C0 both asleep forever
```

![OSTEP_HW_CH30_onecv|750](../Picture/OSTEP_HW_CH30_onecv.png)
A consumer's signal can wake **another consumer** instead of the producer. **Fix**: use two CVs, so consumers signal `empty` (only producers wait there) and producers signal `fill`.

## Problem 10
**Q:** `main-two-cvs-if.c`: cause a problem with one consumer, then with more than one.

**Ans:**
- **One consumer: no problem.** When the only consumer wakes, nobody else could have taken the item.
- **Two consumers**: `./main-two-cvs-if -p 1 -c 2 -m 1 -l 3 -C 0,0,0,1,0,0,0:0,0,0,0,0,0,0` → **`error: tried to get an empty buffer`** (exit 1). C0 is woken by the producer, but it sleeps at `c3` before it can reacquire the lock. Meanwhile C1 (which never waited) grabs the item. C0 then wakes and, because of the `if`, **doesn't re-check** → `do_get()` on an empty buffer.
- **Mesa semantics**: a wake-up is only a **hint** that the condition may be true. Always re-check in a `while`.

## Problem 11
**Q:** `main-two-cvs-while-extra-unlock.c` releases the lock before `put`/`get`. What problem does that cause? Can you trigger it reliably with sleep strings? What goes wrong?

**Ans:** `do_fill()`/`do_get()` update `buffer[]`, `fill_ptr`/`use_ptr` and `num_full` **without the lock**. Two consumers (or two producers) can then read the same `use_ptr`, take the same slot, or lose a `num_full++`/`--`.
- **Sleep strings can't trigger it reliably.** The sleep points are around the lock calls, but the race window is **inside** `do_get()` (a few instructions between reading `use_ptr` and updating it). With 2 consumers and sleeps at `c4`, runs still finished correctly.
- **Stress test** (`-p 4 -c 4 -m 4 -l 200000`, 5 runs) triggered it every time:

| Run | Outcome |
|---|---|
| 1, 3 | **hang** (a lost `num_full` update leaves everyone waiting) |
| 2, 4 | `error: tried to get an empty buffer` |
| 5 | `error: tried to fill a non-empty buffer` |
So the bad outcomes are **duplicate or lost items, corrupted counts and deadlock**. The lock must cover the **whole** check-and-modify of the shared buffer.
