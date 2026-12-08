# LEC13 HW — Sleep and Wakeup
- Reading: xv6 book ch. 7 "Scheduling" §7.5–7.10; `kernel/proc.c` (sleep, wakeup, wait, exit, kill), `pipe.c`
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** What is the lost-wakeup problem?

**Ans:**
![MIT6S081_LEC13_lost_wakeup|600](Picture/MIT6S081_LEC13_lost_wakeup.png)
- A thread checks a condition (e.g. buffer empty), then — before it actually sleeps — another CPU makes the condition true and calls `wakeup`, which finds nobody sleeping. The first thread then sleeps forever.

## Problem 2
**Q:** How does `sleep(chan, lk)` avoid it?

**Ans:**
- The caller holds the condition lock `lk`. `sleep` acquires `p->lock` **before** releasing `lk`, then marks SLEEPING and calls `sched`. `wakeup` must acquire each `p->lock` → it can't run between the check and the sleep.

## Problem 3
**Q:** Why must sleep be called in a loop?

**Ans:**
- Several sleepers may be woken for one event, or the condition may already be consumed by someone else → re-check after waking: `while(!cond) sleep(chan, lk);`.

## Problem 4
**Q:** How does `exit` + `wait` free a process?

**Ans:**
- `exit` can't free its own kernel stack while running on it → sets state ZOMBIE, reparents children to `init`, wakes the parent. The parent's `wait` finds the zombie and `freeproc`s it.

## Problem 5
**Q:** How does `kill` work?

**Ans:**
- Only sets `p->killed` (and wakes it if sleeping). The victim exits itself the next time it crosses the user/kernel boundary (checks in `usertrap`) — avoids killing it while holding locks.
