# Introduction to Operating System Security

> Context: Part 4 (**Security**, by Peter Reiher). Almost all software runs on an OS, so an insecure OS makes every app above it insecure ("building a house on sand"). Crux: with many possibly concurrent, interacting processes, how can the OS ensure each process accesses **exactly** the resources it should, in **exactly** the permitted ways — and which OS primitives and hardware mechanisms are needed?

![OSTEP_CH53_goals_and_enforcement|800](Picture/OSTEP_CH53_goals_and_enforcement.png)

## 1. Why OS Security Is Hard
| Reason | Meaning |
|---|---|
| Foundation for everything | Few OS choices, millions of users → one OS flaw affects many programs |
| **Complexity** | Modern OSes are huge; more code and complex algorithms → more flaws; most security failures come from flaws |
| **Many processes** | The OS must isolate processes and protect shared hardware; not all code deserves equal trust (a script from an unknown website shouldn't wipe your disk or send spam) |
| Apps rely on OS abstractions | File systems, virtual memory, scheduling come with security behavior; if the OS can't be trusted, apps often can't meet their own goals |

## 2. What Are We Protecting?
- **Everything** on the machine — a typical OS controls nearly all hardware. A compromised OS can:
  - Read or alter **any process's memory**; read, write, delete or corrupt **any file** on writable storage.
  - Change scheduling or **halt** processes; send altered messages; enable/disable peripherals.
  - Give a process access to another's resources; **revoke** any resource; return **false answers** to system calls.
- Processes can't defend themselves against a malicious OS. A flaw that lets a malicious process **manipulate** the OS is almost as bad → **patching OS security flaws** is vital.

> 💡 **Security enclaves**: since the 1990s, hardware isolates some functions even from the OS — the **TPM** (Trusted Platform Module) verified the boot image; newer enclaves protect secrets (often crypto keys) even from privileged code, useful in clouds. They give less isolation than hoped, but attacks usually already need privileged code → still a useful barrier.

## 3. Security Goals and Policies
| Goal | Meaning | OS example |
|---|---|---|
| **Confidentiality** | Keep secrets hidden from unauthorized parties | One process's memory can't be arbitrarily read by another |
| **Integrity** | No unauthorized changes to data or system state (includes **authenticity**: who created the data) | A record written by one user can't be changed by another without permission |
| **Availability** | Authorized users can always get service; attackers can't block it | One process can't monopolize the CPU and starve others |
- **Controlled sharing**: all three goals involve deciding *who* may do *what* → identity matters.
- **Non-repudiation**: a party can't later deny having performed an action → accountability.
- **Policies**: goals must become precise, machine-enforceable rules — e.g., "users A and B may write file X; no other user may."
- The OS provides **general mechanisms**; they only work if someone specifies the policy correctly. Some defaults (private address spaces) are built in.

> 💡 **Security vs fault tolerance**: virtualization protects processes from **accidental** interference and from deliberate **attacks**, but it isn't bulletproof — it works best when nobody tries to subvert it; legitimate sharing channels (file systems, IPC) can be abused; and the OS doesn't control all hardware.

## 4. Designing Secure Systems — Saltzer & Schroeder (1975)
| Principle | Meaning |
|---|---|
| **Economy of mechanism** | Keep the system small and simple → fewer bugs, easier to reason about |
| **Fail-safe defaults** | Default to the secure (restrictive) setting |
| **Complete mediation** | Check **every** access against the policy, every time (not just the first) |
| **Open design** | Assume the attacker knows the design; rely only on secrets like **keys** |
| **Separation of privilege** | Critical actions need multiple parties / credentials (e.g., **two-factor** authentication) |
| **Least privilege** | Give only the privileges the job needs — even honest holders make exploitable mistakes |
| **Least common mechanism** | Separate data structures/mechanisms per user or process (e.g., a **page table per process**) |
| **Acceptability** | Users must be willing to use it; systems that demand too much get bypassed |
- Many systems skip complete mediation for performance or usability → engineering means balancing conflicting goals.

## 5. The Basics of OS Security
- Built-in goals mostly concern controlling **process access to hardware** and to OS services (file systems, memory, IPC).
- Core principle: keep processes **cleanly separated**; breaking the separation requires **OS help**.
- Memory: the OS sets up virtual memory and the **hardware** ensures a process can't even name physical memory outside its mappings.
- **System calls** are the protection point: user → kernel mode, entering OS code; the OS knows **which process** asked for **which service**. Devices are reached through drivers via system calls → the same mechanism protects hardware.
| Step | Action |
|---|---|
| 1 | Identify the process (process ID / owner in the PCB) |
| 2 | **Access control**: is it authorized? (CH55) |
| 3 | Yes → perform the action (or let the process do it directly) |
| 4 | No → return an **error code** |

> 💡 **Be careful of the weakest link**: attackers are smart and **lazy** — guessing the password "password" beats crafting a buffer overflow. Defend the weakest part, often the **humans**. Least privilege limits the damage when a user is tricked. (Schneier, *Secrets and Lies*.)

## 6. Summary
- OS security failures allow essentially unlimited harm. Use design principles, define goals (confidentiality, integrity, availability) and precise policies, and separate **general mechanisms** from **system-specific policies**. Process and memory virtualization are the foundation; later chapters add authentication (CH54), access control (CH55), cryptography (CH56) and distributed security (CH57).
