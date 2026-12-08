# Virtual Machine Monitors

> Context: Appendix B. The OS virtualizes the CPU and memory for **processes**; a **virtual machine monitor (VMM)**, or **hypervisor**, virtualizes the **machine itself** so several **operating systems** run at once, each believing it controls the hardware. Born at IBM (1960s), revived by Stanford's **Disco** and **VMware** (late 1990s). Same core idea as the OS: **limited direct execution** — run the guest directly on the CPU, but keep the VMM in control.

## 1. Motivation: Why VMMs?
| Reason | Meaning |
|---|---|
| **Server consolidation** | Many lightly-used servers become VMs on fewer machines → lower cost, easier administration |
| Desktop | Run Windows and Linux applications on one machine |
| Testing / debugging | Try new OSes safely |
- Key requirement: **transparency** — the guest OS should run unmodified.

## 2. Virtualizing the CPU
- "Booting" a guest = jump to the first instruction of the OS.
- Switching between VMs = a **machine switch**: save the **entire** machine state of one OS (registers, PC, and privileged hardware state) and restore another's.
- Problem: the guest OS tries **privileged** operations (update the TLB, install a trap table, ...) — it can't be allowed to really do them.

### System calls (Figs B.1–B.3)
- `open()` on FreeBSD: the C library puts the syscall number in a register (arguments on the stack) and executes the trap instruction `int 80h`.

| Process | Guest operating system | VMM |
|---|---|---|
| 1. System call: trap into OS | | |
| | | 2. Process trapped: call the **OS trap handler** (at reduced privilege) |
| | 3. OS trap handler: decode trap, execute the syscall; when done, issue **return-from-trap** | |
| | | 4. OS tried return-from-trap: do the **real** return-from-trap |
| 5. Resume execution (@PC after trap) | | |
- How does the VMM know the OS handler's address? At boot the OS tried to install its **trap table** (privileged) → that trapped into the VMM, which **recorded** it.
- Without a VMM: 1 trap; with a VMM: several extra mode switches → system calls are **slower**.
- Where does the guest OS run? Not in kernel mode (it would control the machine), not quite in user mode (it must protect itself from its processes). On **MIPS**: a **supervisor mode** — access to some extra memory but no privileged instructions. Elsewhere: user mode plus page-table protection tricks.

## 3. Virtualizing Memory
![OSTEP_APX_vmm_memory|750](Picture/OSTEP_APX_vmm_memory.png)
| Level | Managed by | Example |
|---|---|---|
| **Virtual** (process) | — | VPN 0 |
| **"Physical"** (what the guest OS thinks is RAM) | Guest OS page table | → PFN 10 |
| **Machine** (real RAM) | VMM's per-VM map | → MFN 05 |
- 32-bit VA, 4KB pages → 20-bit VPN + 12-bit offset.

### TLB miss with a software-managed TLB (Figs B.5, B.6)
| Process | Guest OS | VMM |
|---|---|---|
| 1. Load from memory: **TLB miss** → trap | | |
| | | 2. VMM TLB-miss handler: call the OS TLB handler (reducing privilege) |
| | 3. OS TLB-miss handler: extract VPN, look up the page table → VPN→PFN; try to install it in the TLB (**privileged** → trap) | |
| | | 4. Trap handler: unprivileged code tried to update the TLB → install **VPN→MFN** instead (the translation the OS wanted, mapped to machine memory); jump back to the OS |
| | 5. Return from trap (traps again) | |
| | | 6. Do the real return-from-trap |
| 7. Resume: **retry** the instruction → TLB hit | | |
- Many more traps → TLB misses are **much** more expensive. Mitigation: the VMM keeps a **software TLB** of recent VPN→MFN mappings it has seen the OS install; on a miss, check it first.

> 💡 **Hypervisors and hardware-managed TLBs**: the hardware walks the page table itself, so the VMM keeps a **shadow page table** (virtual → machine) for each process, watches guest page-table updates (via protection traps), and installs the shadow table in the hardware. (Modern CPUs add **nested page tables** to help.)

## 4. The Information Gap
- The VMM doesn't know what the guest OS is doing or wants:
| Example | Waste |
|---|---|
| Guest **idle loop** spins | The VMM can't tell idle from work → burns CPU another VM could use (better to switch to another VM) |
| Guest **zeroes pages** before giving them to processes (security) | The VMM already zeroed them before giving them to the guest → **zeroed twice** (Disco authors changed IRIX to avoid it) |
- Fixes: infer behavior from **implicit information**, or modify the guest slightly.

> 💡 **Use implicit information**: a layer can often infer what another layer is doing (e.g., detect a spinning idle loop) without changing interfaces.

> 💡 **Para-virtualization**: modify the guest OS to cooperate with the VMM (e.g., **Xen**) → avoids costly emulation and closes the information gap, at the cost of transparency. A **balloon driver** in the guest lets the VMM reclaim memory.

## 5. Summary
| OS | VMM |
|---|---|
| Virtualizes hardware for **processes** | Virtualizes the **machine** for **operating systems** |
| Context switch | Machine switch |
| Page table: virtual → physical | Extra level: physical → machine |
| Traps from processes | Traps from processes **and** from the guest OS's privileged operations |
- Today VMMs underpin **cloud computing**; hardware virtualization support (Intel VT, AMD-V, nested paging) removes much of the overhead described here.
