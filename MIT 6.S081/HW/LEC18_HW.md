# LEC18 HW — OS Organization
- Reading: Härtig et al., "The Performance of µ-Kernel-Based Systems" (L4Linux)
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** What is the main argument against microkernels, and the paper's reply?

**Ans:**
- Argument: IPC and extra context switches make them slow (Mach). Reply: a carefully designed microkernel (**L4**, fast IPC) runs Linux as a user-level server with only ~5–10% overhead.

## Problem 2
**Q:** How does L4Linux run Linux processes?

**Ans:**
- Linux kernel = one L4 task (server). Each Linux process = an L4 task; system calls become **IPC** to the Linux server; page faults go to the server as pager.

## Problem 3
**Q:** Why is L4 IPC fast?

**Ans:**
- Short messages in registers, combined send+receive in one call, direct process switch to the receiver, small cache footprint.

## Problem 4
**Q:** What can microkernels offer beyond running Linux?

**Ans:**
- Running specialized components next to Linux (real-time, small trusted parts), extending the OS from user space, better isolation of drivers.
