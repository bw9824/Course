# Lab 13 – xv6: Null-Pointer Dereference and `mprotect` (design notes)

> **Context.** OSTEP project `vm-xv6-intro`: (1) make a NULL dereference **trap**, by leaving virtual page 0 unmapped in user processes, and (2) add `mprotect()` / `munprotect()` to make page ranges read-only and back (CH18–CH20 paging). xv6 project → question + design only.

---

## 1. The assignment (the "question")
| Part | Spec |
|---|---|
| Null pointer | Dereferencing address 0 (or anything in page 0) in a user program must cause a trap (process killed), not silently read code |
| `int mprotect(void *addr, int len)` | Make `len` **pages** starting at page-aligned `addr` read-only. Writes then fault |
| `int munprotect(void *addr, int len)` | Make them readable and writable again |
| Errors | Return −1 if `addr` isn't page-aligned, `len <= 0`, or the range isn't part of the address space |

---

## 2. Design: part 1, leave page 0 unmapped
Today user programs are linked at 0 and loaded from address 0. The changes:

| Where | Change |
|---|---|
| `Makefile` | Link user programs at the **second page**: `-Ttext 0` → `-Ttext 0x1000` (for `_%` and `initcode`/`forktest` if they are linked the same way) |
| `exec.c` | Start the address space at `sz = PGSIZE` instead of 0, so `allocuvm`/`loaduvm` never map page 0 |
| `vm.c: copyuvm()` | `fork` copies the parent's pages: start the loop at `i = PGSIZE` (page 0 isn't mapped, and `walkpgdir` would panic "pte should exist") |
| `syscall.c: fetchint/fetchstr/argptr` | Reject addresses `< PGSIZE` (and keep the `>= sz` check), so the kernel never dereferences a user NULL pointer on the user's behalf |
| `proc.c: userinit()` | The first process (`initcode`) is mapped by `inituvm` at 0. Either link `initcode` at 0x1000 too and map it there, or leave the first process as it is (it never dereferences NULL) |

Expected result: `int *p = 0; printf(1, "%d", *p);` → `pid 3 null: trap 14 err 4 … addr 0x0 --kill proc`.

---

## 3. Design: part 2, `mprotect` / `munprotect`
```c
// vm.c - change the write permission of [addr, addr + len pages)
static int setwrite(pde_t *pgdir, uint addr, int len, int writable) {
  if (addr % PGSIZE != 0 || len <= 0) return -1;
  for (uint a = addr; a < addr + len * PGSIZE; a += PGSIZE) {
    if (a < PGSIZE || a >= myproc()->sz) return -1;   // must be inside the process (and not page 0)
    pte_t *pte = walkpgdir(pgdir, (void *) a, 0);
    if (pte == 0 || !(*pte & PTE_P) || !(*pte & PTE_U)) return -1;
    if (writable) *pte |= PTE_W; else *pte &= ~PTE_W;
  }
  lcr3(V2P(pgdir));            // flush the TLB: stale entries would still allow writes
  return 0;
}
int sys_mprotect(void)   { char *a; int n; if (argint(1,&n)<0 || argint(0,(int*)&a)<0) return -1;
                           return setwrite(myproc()->pgdir, (uint)a, n, 0); }
int sys_munprotect(void) { char *a; int n; if (argint(1,&n)<0 || argint(0,(int*)&a)<0) return -1;
                           return setwrite(myproc()->pgdir, (uint)a, n, 1); }
```

### 3.1 Design points
| Point | Why |
|---|---|
| **Flush the TLB** (`lcr3`) | The PTE change isn't seen while an old writable translation is cached (CH19) |
| Validate the *whole* range before changing anything | Avoids half-protected ranges on error (or roll back) |
| `fork()` must copy the protection | In `copyuvm()`, copy the parent's **flags** (`PTE_FLAGS(*pte)`) into `mappages` instead of a fixed `PTE_W\|PTE_U` |
| Fault on a write | x86 raises a page fault (trap 14, err 7 = user + write + present). xv6's default handler kills the process, which is the expected behaviour |

---

## 4. Test ideas
1. Null dereference → process killed with trap 14 at addr 0.
2. `mprotect(code_page, 1)` then write to a global in that page → killed. Then `munprotect` → the write succeeds.
3. `mprotect` + `fork` → the child's write faults too.
4. Bad args: unaligned addr, `len 0`, range past `sz` → −1.
