# The Abstraction: The Process

> Context: CH02 showed four `./cpu` programs sharing one CPU. This chapter defines the **process** (a running program) and the OS structures behind it. Crux: how to give the **illusion of many CPUs** when there are only a few? → **time sharing** the CPU.

## 1. Time Sharing and Mechanism vs Policy
- **Time sharing**: run one process, stop it, run another → many processes appear to run at once (cost: each runs slower).
- **Space sharing**: divide a resource in space (e.g., disk blocks given to files).
| Layer | Question | Example |
|---|---|---|
| **Mechanism** | *How* is it done? (low-level) | Context switch |
| **Policy** | *Which* one? (decision) | Scheduling policy |

> 💡 **Separate policy and mechanism**: you can change the policy without rethinking the mechanism.

## 2. Machine State of a Process
| Part | Contents |
|---|---|
| Memory (**address space**) | Instructions + data the program reads/writes |
| Registers | General registers, **PC / IP** (next instruction), **stack pointer**, frame pointer |
| I/O information | List of **open files** |

## 3. Process API (any modern OS)
| Call | Meaning |
|---|---|
| **Create** | Run a new program |
| **Destroy** | Kill a process (e.g., a runaway one) |
| **Wait** | Wait until a process stops |
| **Miscellaneous control** | Suspend / resume |
| **Status** | How long it ran, what state it is in |

## 4. Process Creation
![OSTEP_CH04_program_to_process|650](Picture/OSTEP_CH04_program_to_process.png)
1. **Load** code + static data from the executable on disk into the address space.
   - Old OSes: **eagerly** (all at once). Modern: **lazily** (pieces when needed → paging/swapping, CH21).
2. Allocate the **run-time stack** (locals, parameters, return addresses) and fill in `argc` / `argv` for `main()`.
3. Allocate some **heap** (for `malloc()`/`free()`; grows on demand).
4. I/O setup: UNIX opens three file descriptors — **0 stdin, 1 stdout, 2 stderr**.
5. Jump to the entry point `main()` → the OS hands the CPU to the new process.

## 5. Process States
![OSTEP_CH04_process_states|600](Picture/OSTEP_CH04_process_states.png)

| State | Meaning |
|---|---|
| **Running** | Executing instructions on a CPU |
| **Ready** | Could run, but the OS chose not to right now |
| **Blocked** | Waiting for an event (e.g., disk I/O); another process can use the CPU |
| Initial | Being created |
| Final (**zombie**) | Exited but not yet cleaned up → parent reads the return code with `wait()` |

### Trace 1: CPU only (Fig 4.3)
| Time | Process0 | Process1 | Notes |
|---|---|---|---|
| 1–4 | Running | Ready | |
| 4 | | | Process0 now done |
| 5–8 | – | Running | Process1 now done at 8 |

### Trace 2: CPU and I/O (Fig 4.4)
| Time | Process0 | Process1 | Notes |
|---|---|---|---|
| 1–3 | Running | Ready | Process0 initiates I/O at 3 |
| 4 | **Blocked** | Running | Process0 is blocked → Process1 runs |
| 5–6 | Blocked | Running | |
| 7 | Ready | Running | I/O done |
| 8 | Ready | Running | Process1 now done |
| 9–10 | Running | – | Process0 now done |
- Two **policy** decisions hidden here: switch to Process1 when Process0 blocks? (yes → better CPU use) Resume Process0 right away when its I/O finishes? (here: no).

## 6. Data Structures
- **Process list** (task list): one entry per process (ready, running, blocked ones).
- **PCB (Process Control Block)** — a C struct per process. xv6 version (Fig 4.5):
```c
// the registers xv6 will save and restore to stop and subsequently restart a process
struct context {
    int eip; int esp;
    int ebx; int ecx; int edx; int esi; int edi; int ebp;
};
// the different states a process can be in
enum proc_state { UNUSED, EMBRYO, SLEEPING, RUNNABLE, RUNNING, ZOMBIE };
// the information xv6 tracks about each process
struct proc {
    char *mem;                   // start of process memory
    uint sz;                     // size of process memory
    char *kstack;                // bottom of kernel stack for this process
    enum proc_state state;       // process state
    int pid;                     // process ID
    struct proc *parent;         // parent process
    void *chan;                  // if !zero, sleeping on chan
    int killed;                  // if !zero, has been killed
    struct file *ofile[NOFILE];  // open files
    struct inode *cwd;           // current directory
    struct context context;      // switch here to run process
    struct trapframe *tf;        // trap frame for the current interrupt
};
```
- **Register context**: when a process stops, its registers are saved here; restoring them resumes it → the **context switch** (CH06).

> 💡 Key terms: **process** (running program), **process API**, **process states**, **process list**, **PCB**.
