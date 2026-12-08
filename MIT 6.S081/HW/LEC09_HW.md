# LEC09 HW — Interrupts
- Reading: xv6 book ch. 5 "Interrupts and device drivers"; `kernel/kernelvec.S`, `plic.c`, `console.c`, `uart.c`, `printf.c`
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** How does a UART interrupt reach xv6?

**Ans:**
- UART → **PLIC** (routes to a core) → core traps if `SIE`/`SEIE` enabled → `devintr()` → `plic_claim()` gives IRQ → `uartintr()` → `plic_complete()`.

## Problem 2
**Q:** What are the top and bottom halves of the console driver?

**Ans:**
- **Top half**: runs in a process's kernel thread via `read`/`write` syscalls (`consoleread`, `uartputc`) — may sleep.
- **Bottom half**: the interrupt handler (`uartintr`, `consoleintr`) — moves bytes, wakes sleeping processes; must not sleep.

## Problem 3
**Q:** Why does `uartputc` use a buffer, and what happens when it's full?

**Ans:**
- The UART sends slowly; buffering lets `write` return without waiting per byte. When full, the writer **sleeps** until the UART interrupt (TX ready) drains it and calls `wakeup`.

## Problem 4
**Q:** Interrupts vs polling?

**Ans:**
- Interrupts: good when events are rare (no wasted CPU). Polling: better at very high rates (interrupt overhead per event dominates). High-speed NICs switch between them (see LEC21 livelock).
