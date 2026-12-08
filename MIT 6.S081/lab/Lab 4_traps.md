# Lab 4 — Traps (traps)
- Goal: understand how traps work — warm up with RISC-V assembly and stacks, then build a **user-level trap handler** (alarm).
- Reading: xv6 book ch. 4; `kernel/trampoline.S`, `kernel/trap.c`.
- Debug with one CPU: `make CPUS=1 qemu-gdb`.

##### Task 1 — RISC-V assembly (easy)
**Q:** Read `user/call.asm` (built from `user/call.c`) and answer in `answers-traps.txt`:
```c
int g(int x) { return x+3; }
int f(int x) { return g(x); }
void main(void) {
  printf("%d %d\n", f(8)+1, 13);
  exit(0);
}
```

**Ans:**

| Question                                                                | Answer                                                                                                                                                                  |
| ----------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Which registers hold function arguments? Which holds 13?                | **a0–a7** (a0, a1 also return values). `printf`'s args: a0 = format string, a1 = `f(8)+1`, **a2 = 13** (`li a2,13`).                                                    |
| Where are the calls to `f` and `g`?                                     | **Nowhere** — the compiler **inlined** them and constant-folded `f(8)+1` → `li a1,12`. (`g` is also inlined inside `f`'s own code.)                                     |
| Address of `printf`?                                                    | Read it from the `jalr` in `main`: `auipc ra,0x0` + `jalr <off>(ra)` → target = PC of `auipc` + offset; `call.asm` labels it (e.g. `# 630 <printf>` in the 2020 build). |
| `ra` just after the `jalr` to `printf`?                                 | The address of the **instruction after the `jalr`** (return address), e.g. `0x38` in that build.                                                                        |
| Output of `unsigned int i = 0x00646c72; printf("H%x Wo%s", 57616, &i);` | **`He110 World`** — 57616 = `0xe110`; little-endian bytes of `i` are `72 6c 64 00` = `"rld\0"`.                                                                         |
| Big-endian: what `i`? change 57616?                                     | `i = 0x726c6400` (bytes must be `72 6c 64 00` in memory). **57616 unchanged** — `%x` prints the value, not bytes.                                                       |
| `printf("x=%d y=%d", 3);` prints what after `y=`?                       | **Whatever happens to be in `a2`** — `printf` reads the 2nd int argument from a2 regardless; the caller never set it → garbage.                                         |

##### Task 2 — Backtrace (moderate)
**Q:** Implement `backtrace()` in `kernel/printf.c`: print the saved **return address** of each stack frame. Call it from `sys_sleep` (test: `bttest`) and from `panic`. Then `addr2line -e kernel/kernel` turns the addresses into `file:line`.
```
backtrace:
0x0000000080002cda
0x0000000080002bb6
0x0000000080002898
```

**Ans:**
![MIT6S081_LEC05_stack_frames|450](../HW/Picture/MIT6S081_LEC05_stack_frames.png)
- GCC keeps the current **frame pointer in `s0`**. Return address at **fp − 8**, caller's fp at **fp − 16**.
- Each kernel stack is **one page** → stop when fp leaves that page.
- `kernel/riscv.h`:
```c
static inline uint64
r_fp()
{
  uint64 x;
  asm volatile("mv %0, s0" : "=r" (x) );
  return x;
}
```
- `kernel/printf.c`:
```c
void
backtrace(void)
{
  uint64 fp = r_fp();
  uint64 top = PGROUNDUP(fp);         // this kernel stack page's end
  printf("backtrace:\n");
  while(fp < top && fp > top - PGSIZE){
    uint64 ra = *(uint64 *)(fp - 8);
    printf("%p\n", ra);
    fp = *(uint64 *)(fp - 16);        // caller's frame
  }
}
```
- `kernel/defs.h`: `void backtrace(void);` → call it at the top of `sys_sleep()`, and inside `panic()` before spinning.
- `addr2line` output for `bttest`: `sysproc.c` (sys_sleep) → `syscall.c` (syscall) → `trap.c` (usertrap).

##### Task 3 — Alarm (hard)
**Q:** Add `sigalarm(n, fn)`: after every `n` ticks of **CPU time the process consumes**, the kernel makes the process call `fn`; when `fn` returns (it must call `sigreturn()`), the program resumes **exactly where it was interrupted**. `sigalarm(0, 0)` stops alarms. Pass `alarmtest` (test0/1/2) and `usertests`.

**Ans:**
![MIT6S081_Lab4_alarm|750](../HW/Picture/MIT6S081_Lab4_alarm.png)
- **Plumbing**: `Makefile` `$U/_alarmtest`; `user/user.h`:
```c
int sigalarm(int ticks, void (*handler)());
int sigreturn(void);
```
	`user/usys.pl` `entry("sigalarm"); entry("sigreturn");`, `kernel/syscall.h` (`SYS_sigalarm 22`, `SYS_sigreturn 23`), `kernel/syscall.c` table.
- **State** in `struct proc` (`kernel/proc.h`):
```c
  int alarm_interval;              // n ticks; 0 = off
  uint64 alarm_handler;            // user VA of fn (may be 0!)
  int alarm_ticks;                 // ticks since last call
  int alarm_in_handler;            // 1 while fn runs (no re-entry)
  struct trapframe *alarm_tf;      // registers at the interrupt
```
- `allocproc()`: allocate `alarm_tf` with `kalloc()` (one page, like the trapframe) and zero the counters; `freeproc()`: `kfree` it.
- **Syscalls** (`kernel/sysproc.c`):
```c
uint64
sys_sigalarm(void)
{
  int n;
  uint64 handler;
  if(argint(0, &n) < 0 || argaddr(1, &handler) < 0)
    return -1;
  struct proc *p = myproc();
  p->alarm_interval = n;
  p->alarm_handler = handler;
  p->alarm_ticks = 0;
  return 0;
}

uint64
sys_sigreturn(void)
{
  struct proc *p = myproc();
  *p->trapframe = *p->alarm_tf;    // restore ALL user registers + epc
  p->alarm_in_handler = 0;
  return p->trapframe->a0;         // syscall() writes this into a0 → keep a0 intact
}
```
- **Timer tick** in `usertrap()` (`kernel/trap.c`), replace the yield part:
```c
  // give up the CPU if this is a timer interrupt.
  if(which_dev == 2){
    if(p->alarm_interval > 0 && !p->alarm_in_handler){
      p->alarm_ticks++;
      if(p->alarm_ticks >= p->alarm_interval){
        p->alarm_ticks = 0;
        *p->alarm_tf = *p->trapframe;      // save the interrupted state
        p->trapframe->epc = p->alarm_handler; // sret will "return" into fn
        p->alarm_in_handler = 1;
      }
    }
    yield();
  }
```
- Key points:
	- *What decides where user code resumes after a trap?* **`sepc`**, which `usertrapret` loads from **`trapframe->epc`** → set `epc` to the handler.
	- The handler clobbers **caller-saved registers** of the interrupted code → save the **whole trapframe** and restore it in `sigreturn` (test1).
	- `alarm_in_handler` stops a second alarm firing while `fn` still runs (test2).
	- `handler` can legally be **address 0** (`periodic` is at 0 in `alarmtest.asm`) → check `interval > 0`, never `handler != 0`.
	- Only count **timer** interrupts (`which_dev == 2`) that arrive **from user mode** — that is CPU time the process used.

##### Optional challenges
- Print function names and line numbers in `backtrace()` instead of raw addresses.
