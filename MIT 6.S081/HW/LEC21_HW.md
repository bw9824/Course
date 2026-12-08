# LEC21 HW — Networking
- Reading: Mogul & Ramakrishnan, "Eliminating Receive Livelock in an Interrupt-driven Kernel"
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** What is receive livelock?

**Ans:**
![MIT6S081_LEC21_livelock|600](Picture/MIT6S081_LEC21_livelock.png)
- Under high packet rates the CPU spends all its time in receive **interrupts** (high priority), so the threads that actually consume packets never run → throughput drops to ~0 even though packets keep arriving.

## Problem 2
**Q:** What does the paper propose?

**Ans:**
- On an interrupt, **disable** further interrupts and schedule a polling thread; poll with a quota of packets per round; re-enable interrupts when the queue is empty. Drop packets early (at the NIC) when overloaded.

## Problem 3
**Q:** Why does this help?

**Ans:**
- Work is done only up to the point packets can be completed; CPU time is shared with the consumers; throughput stays at the maximum instead of collapsing.

## Problem 4
**Q:** Relation to modern systems?

**Ans:**
- Linux **NAPI** does exactly this: interrupt → switch to polling until the ring is empty.
