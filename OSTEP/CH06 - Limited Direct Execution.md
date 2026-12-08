# Mechanism: Limited Direct Execution

> Context: To time-share the CPU (CH04), the OS needs **performance** (no big overhead) and **control** (a process can't take over the machine). Answer: **Limited Direct Execution (LDE)** — run the program directly on the CPU, but with hardware support: **user/kernel mode**, **traps**, and a **timer interrupt**.

## 1. Plain Direct Execution (Fig 6.1)
| OS | Program |
|---|---|
| Create entry for process list; allocate memory; load program; set up stack with argc/argv; clear registers; execute **call main()** | |
| | Run `main()`; execute **return** from main |
| Free memory of process; remove from process list | |
- Fast, but no limits: (1) how does the OS stop the program from doing bad things? (2) how does the OS **stop it at all** to switch processes?

## 2. Problem #1: Restricted Operations
| Mode | Can do |
|---|---|
| **User mode** | Restricted — e.g., can't issue I/O. Trying → exception → OS likely kills the process |
| **Kernel mode** | Everything (the OS runs here) |
- **System call**: the program executes a **trap** instruction → jump into the kernel and raise privilege → OS does the work → **return-from-trap** lowers privilege and returns.
- On a trap, hardware saves PC, flags and some registers on the per-process **kernel stack**; return-from-trap pops them.
- **Trap table**: set up at **boot** (kernel mode) — tells hardware where the **trap handlers** live. Installing it is a **privileged** instruction.
- **System-call number**: user code puts it in a register; the OS checks it and runs the matching handler → user code can't jump to arbitrary kernel addresses.
- Modern OSes have hundreds of system calls (early UNIX: about 20).

![OSTEP_CH06_trap|650](Picture/OSTEP_CH06_trap.png)

> 💡 Why do system calls look like procedure calls? `open()` in libc is a **wrapper**: it puts the arguments and the syscall number in known places, then executes the trap instruction (hand-written assembly).

### LDE protocol (Fig 6.2)
| OS @ boot (kernel mode) | Hardware |
|---|---|
| Initialize trap table | Remember address of syscall handler |

| OS @ run (kernel mode) | Hardware | Program (user mode) |
|---|---|---|
| Create process entry; allocate memory; load program; set up user stack with argv; fill kernel stack with reg/PC; **return-from-trap** | | |
| | Restore regs from kernel stack; move to user mode; jump to `main` | |
| | | Run `main()` ... call system call; **trap** into OS |
| | Save regs to kernel stack; move to kernel mode; jump to trap handler | |
| Handle trap: do work of syscall; **return-from-trap** | | |
| | Restore regs from kernel stack; move to user mode; jump to PC after trap | |
| | | ... return from `main`; **trap** (via `exit()`) |
| Free memory of process; remove from process list | | |

> ⚠️ **Be wary of user inputs**: the OS must check syscall arguments — e.g., a `write()` buffer address must not point into kernel memory, or a user could read kernel data.

## 3. Problem #2: Switching Between Processes
- While a process runs, the OS is **not running** → how does it get control back?

| Approach | How the OS regains control | Problem |
|---|---|---|
| **Cooperative** (early Mac OS, Xerox Alto) | Wait for a syscall, an explicit `yield()`, or an illegal operation (divide by zero → trap) | Infinite loop → only fix is **reboot** |
| **Non-cooperative** | **Timer interrupt** every few ms → hardware stops the process and runs the OS's **interrupt handler** | — |
- Starting the timer is **privileged** (done at boot). On an interrupt, hardware saves enough state so return-from-trap can resume the process.

### Context switch
- The **scheduler** decides whether to switch. A switch = save the current process's registers (PC, kernel stack pointer, ...) and restore the next one's.
- Two different register saves:
  1. **Hardware** saves the **user** registers on the process's kernel stack (on the interrupt).
  2. **OS** saves the **kernel** registers into the process structure (`proc_t`) in `switch()`.

![OSTEP_CH06_context_switch|700](Picture/OSTEP_CH06_context_switch.png)

```asm
# void swtch(struct context **old, struct context *new);   (xv6, Fig 6.4)
# Save current register context in old and then load register context from new.
.globl swtch
swtch:
    # Save old registers
    movl 4(%esp), %eax      # put old ptr into eax
    popl 0(%eax)            # save the old IP
    movl %esp, 4(%eax)      # and stack
    movl %ebx, 8(%eax)      # and other registers
    movl %ecx, 12(%eax)
    movl %edx, 16(%eax)
    movl %esi, 20(%eax)
    movl %edi, 24(%eax)
    movl %ebp, 28(%eax)
    # Load new registers
    movl 4(%esp), %eax      # put new ptr into eax
    movl 28(%eax), %ebp     # restore other registers
    movl 24(%eax), %edi
    movl 20(%eax), %esi
    movl 16(%eax), %edx
    movl 12(%eax), %ecx
    movl 8(%eax), %ebx
    movl 4(%eax), %esp      # stack is switched here
    pushl 0(%eax)           # return addr put in place
    ret                     # finally return into new ctxt
```

## 4. Worried About Concurrency?
- Timer interrupt **during** a syscall or another interrupt? → OS may **disable interrupts** while handling one (not for long — interrupts get lost), and uses **locks** for kernel data structures (Part 2: Concurrency).

## 5. How Long Do These Take?
| Year / machine | System call | Context switch |
|---|---|---|
| 1996, Linux 1.3.37, 200-MHz P6 (lmbench) | ~4 µs | ~6 µs |
| Modern (2–3 GHz) | sub-microsecond | sub-microsecond |
- OS operations don't speed up as fast as CPUs: many are **memory-bound**.

> 💡 **Reboot is useful**: it puts software back into a known, well-tested state and reclaims leaked resources.

> 💡 Key terms: **user / kernel mode**, **trap**, **return-from-trap**, **trap table**, **timer interrupt**, **context switch**. The OS "baby-proofs" the CPU: let the program run, but set up the hardware so the OS can always step in.
