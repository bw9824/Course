# LEC20 HW — Kernels and HLL
- Reading: Cutler et al., "The benefits and costs of writing a POSIX kernel in a high-level language" (Biscuit)
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** Why write a kernel in Go?

**Ans:**
- Memory safety (no buffer overflows / use-after-free), garbage collection, closures, goroutines, maps → fewer bugs, especially security bugs.

## Problem 2
**Q:** What are the costs measured?

**Ans:**
- GC pauses and CPU overhead, safety checks (bounds, nil), and less control over memory layout. Biscuit's overall cost vs. Linux C code: roughly 5–15% on the benchmarks.

## Problem 3
**Q:** How does Biscuit handle running out of kernel heap memory?

**Ans:**
- Each syscall **reserves** a statically computed maximum amount of heap before starting; if not available, it waits (no failure in the middle of a syscall, no deadlock in allocation).

## Problem 4
**Q:** Conclusion?

**Ans:**
- An HLL kernel is practical when its benefits (safety) outweigh a modest performance loss; C is still preferable when every cycle/byte matters.
