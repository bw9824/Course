# Lab 3 — Page Tables (pgtbl)
- Goal: insert mappings into a page table, print a page table, and read hardware **access bits**.
- Reading: xv6 book ch. 3; `kernel/memlayout.h`, `kernel/vm.c`, `kernel/kalloc.c`; RISC-V privileged spec (PTE format).
- Tests: `pgtbltest` (ugetpid, pgaccess) + `make grade` (pte printout).

##### Task 1 — Speed up system calls (easy)
**Q:** Like Linux, share data in a **read-only page** between kernel and user space so some syscalls need no kernel crossing. When each process is created, map one read-only page at **`USYSCALL`** (defined in `memlayout.h`); at its start store a `struct usyscall` holding the process's **PID**. `ugetpid()` in user space already reads it. Then: *which other syscalls could be faster this way?*

**Ans:**
![MIT6S081_Lab3_usyscall|650](../HW/Picture/MIT6S081_Lab3_usyscall.png)
- `kernel/proc.h`: add `struct usyscall *usyscall;` to `struct proc`.
- `allocproc()` (`kernel/proc.c`): allocate and fill the page **before** `proc_pagetable()` maps it:
```c
  // Allocate the shared USYSCALL page.
  if((p->usyscall = (struct usyscall *)kalloc()) == 0){
    freeproc(p);
    release(&p->lock);
    return 0;
  }
  p->usyscall->pid = p->pid;
```
- `proc_pagetable()`: map it **read-only + user** (`PTE_R | PTE_U`, no `PTE_W` — the user must not be able to fake its PID):
```c
  if(mappages(pagetable, USYSCALL, PGSIZE,
              (uint64)(p->usyscall), PTE_R | PTE_U) < 0){
    uvmunmap(pagetable, TRAPFRAME, 1, 0);
    uvmunmap(pagetable, TRAMPOLINE, 1, 0);
    uvmfree(pagetable, 0);
    return 0;
  }
```
- `proc_freepagetable()`: also `uvmunmap(pagetable, USYSCALL, 1, 0);` (0 = don't free, `freeproc` frees it).
- `freeproc()`:
```c
  if(p->usyscall)
    kfree((void*)p->usyscall);
  p->usyscall = 0;
```
- **Other syscalls that could use it**: any that only **read** kernel state the kernel can publish ahead of time — e.g. `getppid`-style info, `uptime` (kernel updates `ticks` in the page), `sysinfo`/`fstat`-like read-only data. Linux does this with the **vDSO** (`gettimeofday`, `clock_gettime`).

##### Task 2 — Print a page table (easy)
**Q:** Write `vmprint(pagetable_t)` in `kernel/vm.c`; call `if(p->pid==1) vmprint(p->pagetable)` in `exec.c` just before `return argc`. Format: first line `page table <pa>`, then one line per **valid** PTE, indented by ` ..` per level: index, PTE bits, PA.
```
page table 0x0000000087f6e000
 ..0: pte 0x0000000021fda801 pa 0x0000000087f6a000
 .. ..0: pte 0x0000000021fda401 pa 0x0000000087f69000
 .. .. ..0: pte 0x0000000021fdac1f pa 0x0000000087f6b000
 .. .. ..1: pte 0x0000000021fda00f pa 0x0000000087f68000
 .. .. ..2: pte 0x0000000021fd9c1f pa 0x0000000087f67000
 ..255: pte 0x0000000021fdb401 pa 0x0000000087f6d000
 .. ..511: pte 0x0000000021fdb001 pa 0x0000000087f6c000
 .. .. ..509: pte 0x0000000021fdd813 pa 0x0000000087f76000
 .. .. ..510: pte 0x0000000021fddc07 pa 0x0000000087f77000
 .. .. ..511: pte 0x0000000020001c0b pa 0x0000000080007000
```

**Ans:** recursive walk like `freewalk()`; use `PTE2PA` and `%p`:
```c
static void
vmprint_level(pagetable_t pagetable, int depth)
{
  for(int i = 0; i < 512; i++){
    pte_t pte = pagetable[i];
    if((pte & PTE_V) == 0)
      continue;
    for(int d = 0; d < depth; d++)
      printf(" ..");
    uint64 pa = PTE2PA(pte);
    printf("%d: pte %p pa %p\n", i, pte, pa);
    if((pte & (PTE_R|PTE_W|PTE_X)) == 0)      // not a leaf → next level
      vmprint_level((pagetable_t)pa, depth + 1);
  }
}

void
vmprint(pagetable_t pagetable)
{
  printf("page table %p\n", pagetable);
  vmprint_level(pagetable, 1);
}
```
- Add `void vmprint(pagetable_t);` to `kernel/defs.h`.

**Explain the output (Fig 3-4)**:

![MIT6S081_LEC07_vmprint_tree|650](../HW/Picture/MIT6S081_LEC07_vmprint_tree.png)

| Leaf                  | VA              | Flags                     | Contents                                                               |
| --------------------- | --------------- | ------------------------- | ---------------------------------------------------------------------- |
| ..0 / ..0 / ..0       | page 0          | `0x1f` V R W X U          | **text + data** of `init`                                              |
| ..0 / ..0 / ..1       | page 1          | `0x0f` V R W X (**no U**) | **guard page** — user mode can't read/write it → stack overflow faults |
| ..0 / ..0 / ..2       | page 2          | `0x1f` V R W X U          | **user stack**                                                         |
| ..255 / ..511 / ..509 | MAXVA − 3 pages | `0x13` V R U              | **USYSCALL** (this lab)                                                |
| ..255 / ..511 / ..510 | MAXVA − 2 pages | `0x07` V R W              | **trapframe**                                                          |
| ..255 / ..511 / ..511 | MAXVA − 1 page  | `0x0b` V R X              | **trampoline**                                                         |
- *Can user mode read/write page 1?* **No** — `PTE_U` is clear.
- *Third-to-last page?* The `USYSCALL` page (509).
- Top-level index is **255**, not 511: xv6 uses only 38 of the 39 VA bits (`MAXVA = 1 << 38`) to avoid sign-extension of bit 38.

##### Task 3 — Detecting which pages have been accessed (hard)
**Q:** Implement `pgaccess(base, n, mask)`: report which of the `n` user pages starting at `base` were **accessed** (read or written) since the last call, as a bitmask (page 0 = least significant bit) copied to the user buffer `mask`. Use the RISC-V **access bit** that the hardware page walker sets on a TLB miss.

**Ans:**
![MIT6S081_Lab3_pgaccess|550](../HW/Picture/MIT6S081_Lab3_pgaccess.png)
- `kernel/riscv.h`: `#define PTE_A (1L << 6)` (bit 6 in the PTE: V R W X U G **A** D).
- `kernel/sysproc.c`:
```c
#ifdef LAB_PGTBL
int
sys_pgaccess(void)
{
  uint64 base, umask;       // user VA of first page, user VA of result
  int n;
  uint64 mask = 0;
  struct proc *p = myproc();

  if(argaddr(0, &base) < 0 || argint(1, &n) < 0 || argaddr(2, &umask) < 0)
    return -1;
  if(n < 0 || n > 64)       // upper limit on pages scanned
    return -1;

  for(int i = 0; i < n; i++){
    uint64 va = base + (uint64)i * PGSIZE;
    if(va >= MAXVA)
      return -1;
    pte_t *pte = walk(p->pagetable, va, 0);
    if(pte == 0 || (*pte & PTE_V) == 0)
      continue;
    if(*pte & PTE_A){
      mask |= (1L << i);
      *pte &= ~PTE_A;       // clear, so the next call sees only new accesses
    }
  }
  // copy only the bytes the caller's bitmask needs
  if(copyout(p->pagetable, umask, (char *)&mask, (n + 7) / 8) < 0)
    return -1;
  return 0;
}
#endif
```
- Why clear A? Otherwise once a page is touched its bit stays **1 forever**.
- The TLB might still hold a translation and skip setting A again; the test is fine without it, but strictly a `sfence_vma()` after clearing makes future accesses re-walk the table.
- Use case: **garbage collectors** want to know which pages changed.

##### Optional challenges
- Super-pages to shrink page tables; unmap page 0 so a NULL dereference faults (start text at 4096); a syscall reporting **dirty** pages via `PTE_D`.
