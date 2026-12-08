# LEC19 HW — Virtual Machines
- Reading: Belay et al., "Dune: Safe User-level Access to Privileged CPU Features"
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** How does trap-and-emulate virtualization work?

**Ans:**
- Run the guest kernel in user mode; each privileged instruction traps to the VMM, which emulates it on **virtual** state (e.g. virtual `satp`, privilege mode). Guest page tables are turned into **shadow page tables** (guest VA → host PA).

## Problem 2
**Q:** What does hardware support (VT-x, EPT) change?

**Ans:**
- The guest runs privileged instructions directly in a non-root mode; **EPT** adds a second translation level (guest PA → host PA) so the guest can manage its own page tables without traps.

## Problem 3
**Q:** What is Dune's idea?

**Ans:**
- Use VT-x to run an ordinary **process** (not a full OS) in non-root ring 0, giving it direct, safe access to page tables, exceptions and privilege modes. Syscalls go to the host via `vmcall`.

## Problem 4
**Q:** Example applications?

**Ans:**
- Sandboxes (run untrusted code in ring 3 under the process), fast garbage collectors (dirty bits, page-table tricks), privilege separation.
