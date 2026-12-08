# LEC11 HW — Thread Switching
- Reading: xv6 book ch. 7 "Scheduling" §7.1–7.4; `kernel/proc.c`, `swtch.S`
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** Walk through a switch from process A to process B.

**Ans:**
![MIT6S081_LEC11_switch_path|600](Picture/MIT6S081_LEC11_switch_path.png)
- Timer interrupt → `usertrap` → `yield()` (acquire `p->lock`, state RUNNABLE) → `sched()` → `swtch(&p->context, &c->context)` → CPU's **scheduler thread** → finds B → `swtch(&c->context, &B->context)` → B returns from its own earlier `sched` → releases B's `p->lock` → back to user.

## Problem 2
**Q:** Why does `swtch` only save callee-saved registers?

**Ans:**
- `swtch` is called as a normal C function; caller-saved registers were already saved by the compiler at the call site. Saving `ra`, `sp`, `s0–s11` suffices.

## Problem 3
**Q:** Why is `p->lock` held across `swtch`?

**Ans:**
- So no other CPU picks up the process (state RUNNABLE) while it's still running on this CPU's stack. The lock is released by the **other** side after the switch.

## Problem 4
**Q:** Why can't a process hold any lock other than `p->lock` when calling `sched`?

**Ans:**
- Another process scheduled on this CPU might try to acquire it → with interrupts off it spins forever. `sched` checks `noff == 1`.
