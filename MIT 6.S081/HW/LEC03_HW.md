# LEC03 HW — OS Organization and System Calls
- Reading: xv6 book ch. 2 "Operating system organization"; `kernel/proc.h`, `defs.h`, `entry.S`, `main.c`, `user/initcode.S`, `user/init.c`, skim `proc.c`, `exec.c`
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** What three things does an OS need to provide according to ch. 2?

**Ans:**
- **Multiplexing** (share CPU/memory among processes), **isolation** (one process's bug can't hurt others or the kernel), **interaction** (controlled sharing: pipes, files).

## Problem 2
**Q:** How does RISC-V hardware support isolation?

**Ans:**
- **Privilege modes**: machine, supervisor (kernel), user. Privileged instructions (e.g. writing `satp`, disabling interrupts) trap in user mode.
- **Page tables**: each process sees only its own address space.
- Controlled entry into the kernel: `ecall` jumps to a kernel-chosen address (`stvec`).

## Problem 3
**Q:** Monolithic vs microkernel — which is xv6 and what's the trade-off?

**Ans:**
- xv6 (like Linux) is **monolithic**: the whole OS runs in supervisor mode → fast, easy cooperation between subsystems, but a bug anywhere can crash the kernel.
- **Microkernel**: minimal kernel (IPC, address spaces, threads); FS, drivers as user-mode servers → smaller trusted code base, but more IPC/context switches.

## Problem 4
**Q:** Trace how xv6 boots up to the first user process.

**Ans:**
- `entry.S` (M-mode, sets up stack per CPU) → `start()` (switch to S-mode via `mret`, delegate interrupts, timer) → `main()` (init devices, `kinit`, `kvminit`, `procinit`, `trapinit`, `plicinit`, `binit`, `iinit`, ..., `userinit`) → `scheduler()`.
- `userinit` creates a process running `initcode.S`, which does `exec("/init")`; `init` opens the console and starts `sh`.

## Problem 5
**Q:** What does a process consist of in xv6?

**Ans:**
- An address space (page table: text, data, stack, trampoline, trapframe), a kernel stack, a **`struct proc`** (state, pid, pagetable, trapframe, context, open files, cwd), and a thread of execution that alternates between user and kernel.
