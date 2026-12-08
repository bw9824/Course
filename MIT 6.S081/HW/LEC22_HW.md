# LEC22 HW — Meltdown
- Reading: Lipp et al., "Meltdown: Reading Kernel Memory from User Space"
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** Why could the kernel's memory be attacked from user space?

**Ans:**
- Kernels mapped themselves into every process's page table (marked non-U) for fast traps. CPUs **speculatively** executed loads of such addresses before the permission check took effect, leaving traces in the cache.

## Problem 2
**Q:** What is a cache side channel in general terms?

**Ans:**
- Speculative work is rolled back architecturally, but its effect on which lines are cached is not; timing memory accesses later can reveal what was touched.

## Problem 3
**Q:** What was the main fix?

**Ans:**
- **KPTI**: user page tables no longer map the kernel (except the small trap entry code), so there is nothing to speculatively read. Cost: page-table switch on every trap (mitigated with PCID). Newer CPUs fix it in hardware.

## Problem 4
**Q:** Why is xv6 not vulnerable in this way?

**Ans:**
- xv6 already uses a separate kernel page table; user page tables only contain the trampoline and trapframe.
