# Lab 5 — Copy-on-Write Fork (cow)
- Goal: another use of "VM as a level of indirection": defer copying memory in `fork()` until a page is actually **written**.
- Done when both **`cowtest`** and **`usertests`** pass. At the start `cowtest` fails at once: the `simple` test allocates more than half of RAM and then forks → plain `fork` runs out of memory.
- Lecture walk-through of the same lab: LEC12.

##### The problem and the plan
**Q:** `fork()` copies all of the parent's user memory, often only for the child to `exec` right away and throw it away. Implement COW fork: the child gets a page table whose user PTEs point to the **parent's physical pages**; all of them are **read-only in both**. A write causes a page fault; the handler allocates a page, copies, and maps it writable. A physical page is freed only when the **last** reference goes away.

**Ans:** plan of attack
1. `uvmcopy()`: map the parent's pages into the child, clear `PTE_W`, mark them COW (RSW bit), take a reference.
2. `usertrap()`: on a **store page fault** (`scause` 15) on a COW page → copy and remap writable.
3. **Reference count** per physical page: `kalloc` sets 1, fork increments, `kfree` decrements and really frees at 0.
4. `copyout()`: the kernel writes user pages **without the MMU** → handle COW pages there too.

![MIT6S081_LEC08_cow|650](../HW/Picture/MIT6S081_LEC08_cow.png)

##### Step 1 — COW flag
`kernel/riscv.h` (bit 8 = first RSW bit, reserved for software):
```c
#define PTE_COW (1L << 8)
```

##### Step 2 — Reference counts (`kernel/kalloc.c`)
- One counter per physical page between `KERNBASE` and `PHYSTOP`, index = `(pa − KERNBASE) / PGSIZE`. Protect with a lock (two processes may drop the same page on different cores).
```c
#define PA2IDX(pa) (((uint64)(pa) - KERNBASE) / PGSIZE)

struct {
  struct spinlock lock;
  int count[(PHYSTOP - KERNBASE) / PGSIZE];
} ref;

void
kinit()
{
  initlock(&kmem.lock, "kmem");
  initlock(&ref.lock, "ref");
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE){
    ref.count[PA2IDX(p)] = 1;     // so the kfree below drops it to 0
    kfree(p);
  }
}

void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  acquire(&ref.lock);
  if(ref.count[PA2IDX(pa)] <= 0)
    panic("kfree: ref");
  int left = --ref.count[PA2IDX(pa)];
  release(&ref.lock);
  if(left > 0)
    return;                       // someone still maps it

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;
  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);
}

void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r)
    kmem.freelist = r->next;
  release(&kmem.lock);

  if(r){
    memset((char*)r, 5, PGSIZE); // fill with junk
    acquire(&ref.lock);
    ref.count[PA2IDX(r)] = 1;
    release(&ref.lock);
  }
  return (void*)r;
}

void
incref(uint64 pa)
{
  acquire(&ref.lock);
  if(ref.count[PA2IDX(pa)] <= 0)
    panic("incref");
  ref.count[PA2IDX(pa)]++;
  release(&ref.lock);
}
```
- Every existing `kfree` caller (exit, exec, sbrk shrink) now just **drops one reference** — no other change needed.

##### Step 3 — Share pages in `uvmcopy()` (`kernel/vm.c`)
```c
int
uvmcopy(pagetable_t old, pagetable_t new, uint64 sz)
{
  pte_t *pte;
  uint64 pa, i;
  uint flags;

  for(i = 0; i < sz; i += PGSIZE){
    if((pte = walk(old, i, 0)) == 0)
      panic("uvmcopy: pte should exist");
    if((*pte & PTE_V) == 0)
      panic("uvmcopy: page not present");
    pa = PTE2PA(*pte);
    if(*pte & PTE_W){
      // writable page → make it read-only + COW in the PARENT too
      *pte = (*pte & ~PTE_W) | PTE_COW;
    }
    flags = PTE_FLAGS(*pte);
    if(mappages(new, i, PGSIZE, pa, flags) != 0)
      goto err;
    incref(pa);
  }
  return 0;

 err:
  uvmunmap(new, 0, i / PGSIZE, 1);
  return -1;
}
```
- Pages that were **already read-only** (e.g. text) get no COW flag → writing them stays an error.
- Parent's PTEs changed → its TLB may hold stale writable entries; xv6's return to user (`userret`) does `sfence.vma`, so it's flushed before the parent runs user code again.

##### Step 4 — Handle the fault
`kernel/vm.c`:
```c
// Copy a COW page for a write. Returns 0 on success, -1 if va is not a COW page / no memory.
int
cowfault(pagetable_t pagetable, uint64 va)
{
  if(va >= MAXVA)
    return -1;
  va = PGROUNDDOWN(va);
  pte_t *pte = walk(pagetable, va, 0);
  if(pte == 0 || (*pte & PTE_V) == 0 || (*pte & PTE_U) == 0 || (*pte & PTE_COW) == 0)
    return -1;

  uint64 pa = PTE2PA(*pte);
  uint flags = (PTE_FLAGS(*pte) | PTE_W) & ~PTE_COW;
  char *mem = kalloc();
  if(mem == 0)
    return -1;                      // out of memory → caller kills the process
  memmove(mem, (char*)pa, PGSIZE);
  *pte = PA2PTE(mem) | flags;
  kfree((void*)pa);                 // drop our reference to the shared page
  return 0;
}
```
`kernel/trap.c`, in `usertrap()`:
```c
  } else if(r_scause() == 15){      // store/AMO page fault
    if(cowfault(p->pagetable, r_stval()) < 0)
      p->killed = 1;
  } else if((which_dev = devintr()) != 0){
```
- Add `int cowfault(pagetable_t, uint64);` and `void incref(uint64);` to `kernel/defs.h`.
- The other process sharing the page does **nothing**: if it writes later, it faults and copies too. (An optimization: if the count is 1, just set `PTE_W` instead of copying.)

##### Step 5 — `copyout()`
- `pipe()`, `read()` … write into user memory via `copyout`, which translates in **software** and never sees a page fault → it would write the **shared** page.
```c
int
copyout(pagetable_t pagetable, uint64 dstva, char *src, uint64 len)
{
  uint64 n, va0, pa0;
  pte_t *pte;

  while(len > 0){
    va0 = PGROUNDDOWN(dstva);
    if(va0 >= MAXVA)
      return -1;
    pte = walk(pagetable, va0, 0);
    if(pte == 0 || (*pte & PTE_V) == 0 || (*pte & PTE_U) == 0)
      return -1;
    if(*pte & PTE_COW){
      if(cowfault(pagetable, va0) < 0)
        return -1;
    }
    pa0 = PTE2PA(*pte);             // re-read: cowfault may have changed it
    n = PGSIZE - (dstva - va0);
    if(n > len)
      n = len;
    memmove((void *)(pa0 + (dstva - va0)), src, n);

    len -= n;
    src += n;
    dstva = va0 + PGSIZE;
  }
  return 0;
}
```

![MIT6S081_LEC12_copyout|600](../HW/Picture/MIT6S081_LEC12_copyout.png)

##### Expected output
```
$ cowtest
simple: ok
simple: ok
three: zombie!
ok
three: zombie!
ok
three: zombie!
ok
file: ok
ALL COW TESTS PASSED
```

##### Pitfalls
- `walk()` panics for `va >= MAXVA` — `usertests` passes absurd pointers → check first.
- Forgetting `kfree(pa)` in `cowfault` → memory leak → later tests run out of memory.
- Forgetting the lock on the counts → lost increments under concurrent `fork`/`exit`.
- Out of memory during a COW fault → **kill** the process (no syscall to return an error from).

##### Optional challenges
- Lazy allocation + COW together; measure bytes copied / pages allocated before vs after.
