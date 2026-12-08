# CH26 HW – Concurrency: An Introduction (`x86.py`)

> **Context.** Homework for CH26 (Concurrency: Introduction). `x86.py` simulates threads running tiny x86-like assembly programs on one CPU, with an interrupt every `-i` instructions (`-r` = random interval). Flags: `-p` program, `-t` threads, `-a` per-thread register init (e.g., `dx=3,dx=3`), `-R` registers to trace, `-M` memory addresses to trace, `-s` seed, `-c` answers. Every answer below was checked with `-c`.

Programs used:
```asm
# loop.s                     # looping-race-nolock.s            # wait-for-me.s
.main                        .main                              .main
.top                         .top                               test $1, %ax     # 1 = signaller, 0 = waiter
sub  $1,%dx                  mov 2000, %ax  # load  ┐ critical  je .signaller
test $0,%dx                  add $1, %ax    # add   │ section   .waiter
jgte .top                    mov %ax, 2000  # store ┘           mov  2000, %cx
halt                         sub  $1, %bx                       test $1, %cx
                             test $0, %bx                       jne .waiter
                             jgt .top                           halt
                             halt                               .signaller
                                                                mov  $1, 2000
                                                                halt
```

## Problem 1
**Q:** `./x86.py -t 1 -p loop.s -i 100 -R dx`. What value is in `%dx` during the run?

**Ans:** `%dx` starts at **0**. `sub` makes it **−1**, `test $0,%dx` / `jgte` sees −1 < 0 and doesn't loop, then `halt`. So `%dx` = −1 for the rest of the run.

## Problem 2
**Q:** `./x86.py -p loop.s -t 2 -i 100 -a dx=3,dx=3 -R dx`. What does `%dx` look like? Does the second thread change things? Is there a race?

**Ans:** Each thread counts its **own** `%dx` 3 → 2 → 1 → 0 → −1 and halts (4 iterations = 13 instructions, less than the 100-instruction interval). Thread 0 runs to completion, then thread 1 does the same. **No race**: registers are **per-thread** (saved and restored on every switch) and `loop.s` touches no shared memory.

## Problem 3
**Q:** `./x86.py -p loop.s -t 2 -i 3 -r -R dx -a dx=3,dx=3` (with several seeds). Does the interrupt frequency change anything?

**Ans:** The **interleaving** changes (the threads switch every 1–3 instructions), but the **result doesn't**: both threads still end with `%dx = −1`. Interrupts only matter for **shared state**, and here there is none.

## Problem 4
**Q:** `./x86.py -p looping-race-nolock.s -t 1 -M 2000`. What is the value at address 2000 during the run?

**Ans:** `bx` defaults to 0, so the loop body runs **once**: address 2000 goes **0 → 1** at the `mov %ax, 2000` store and stays 1.

## Problem 5
**Q:** `./x86.py -p looping-race-nolock.s -t 2 -a bx=3 -M 2000`. Why does each thread loop three times? What is the final value?

**Ans:** `-a bx=3` gives **every** thread `%bx = 3`, and the loop runs until `bx` reaches 0 → 3 iterations each. The default interval (50) is longer than a whole thread (3 × 6 + 1 = 19 instructions), so the threads never overlap → final value **6** (correct).

## Problem 6
**Q:** `./x86.py -p looping-race-nolock.s -t 2 -M 2000 -i 4 -r -s 0` (and other seeds). Can you predict the final value from the interleaving? Where can an interrupt safely happen? Where is the critical section?

**Ans:** Each thread does 1 increment (bx = 0), so the correct answer is 2.

| Seed | 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| Final value | 2 | **1** | 2 | **1** | **1** | 2 |
- The **critical section** is the three instructions `mov 2000,%ax` → `add $1,%ax` → `mov %ax,2000`.
- An interrupt is **unsafe** between the load and the store: the other thread reads the old value, and one update is **lost** (final 1).
- It is **safe** anywhere else (before the load, or after the store). Seed 0 switches right after the store, so the answer is correct:
```
 2000   Thread 0          Thread 1
    0   mov 2000, %ax
    0   add $1, %ax
    1   mov %ax, 2000
    1   sub  $1, %bx
    1   --- Interrupt ---
    1                     mov 2000, %ax    ← reads the updated 1
    2                     mov %ax, 2000    ← 2, correct
```

## Problem 7
**Q:** `./x86.py -p looping-race-nolock.s -a bx=1 -t 2 -M 2000 -i 1` (then `-i 2`, `-i 3`, …). Final value? Which intervals give the correct answer?

**Ans:**
| `-i` | 1 | 2 | 3 | 4 | 5+ |
|---|---|---|---|---|---|
| Final | **1** | **1** | 2 | 2 | 2 |
- `-i 1` and `-i 2`: thread 1 loads 2000 **before** thread 0 stores, so one increment is lost.
- `-i ≥ 3`: thread 0 finishes its load–add–store before the first switch, so the answer is correct.

## Problem 8
**Q:** Same with `-a bx=100`. Which intervals give correct results? Which are surprising?

**Ans:** The correct answer is 200.

![OSTEP_HW_CH26_interval|700](../Picture/OSTEP_HW_CH26_interval.png)

| `-i` | 1, 2 | **3, 6, 9, 12, 15, 18, 24, 30, 300** | 4 | 5 | 7 | 8 | 10 | 50 | 100 | 400 |
|---|---|---|---|---|---|---|---|---|---|---|
| Final | 100 | **200** | 150 | 160 | 157 | 150 | 160 | 164 | 166 | 200 |
- **Multiples of 3 are always correct.** The loop body is 6 instructions with the critical section in the first 3. When the interval is a multiple of 3, every switch falls exactly between two 3-instruction halves, never in the middle of load–add–store.
- **Surprising**: small intervals (1, 2) are **always** wrong. They lose exactly half of the updates, because the two threads move in lock-step: both load, both add, both store.
- Large intervals that aren't multiples of 3 (50, 100) lose only a few updates: switches are rare, but some still land inside the critical section. `-i 400` happens to land each switch at a safe point → correct by luck.

## Problem 9
**Q:** `./x86.py -p wait-for-me.s -a ax=1,ax=0 -R ax -M 2000`. How should the code behave? How is location 2000 used? Final value?

**Ans:** Thread 0 (`ax=1`) is the **signaller**: it writes **1** to address 2000 and halts. Thread 1 (`ax=0`) is the **waiter**: it spins reading 2000 until it is 1. Here the signaller runs first, so the waiter sees 1 on its first check and halts right away. Final value of 2000 = **1**. Location 2000 acts as a **flag** for signalling between the threads.

## Problem 10
**Q:** Swap the inputs: `-a ax=0,ax=1`. What happens? What is thread 0 doing? How does `-i 1000` change it? Is the CPU used efficiently?

**Ans:** Now thread 0 is the **waiter** and runs first. 2000 is still 0, so it **spin-waits**: `mov`/`test`/`jne` over and over (16 useless loops) until the interrupt at instruction 50. Then thread 1 sets the flag and thread 0 exits on its next check.

| Interval | Spin iterations wasted |
|---|---|
| default `-i 50` | 16 (+1 final successful check) |
| `-i 1000` | **333** |
- **Not efficient**: the waiter burns its **whole time slice** doing nothing useful, and the longer the slice, the more is wasted. That's the motivation for **condition variables** (CH30): sleep instead of spin.
