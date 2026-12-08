# Lab 10 — mmap
- Goal: implement `mmap` / `munmap` (file-backed memory mappings) — combines page tables, page faults (LEC08) and the file system.
- `void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset);`
	- Here: `addr` is always 0 (kernel picks), `offset` is always 0.
	- `prot`: `PROT_READ` / `PROT_WRITE` (/ `PROT_EXEC`); `flags`: `MAP_SHARED` (write changes back to the file) or `MAP_PRIVATE` (don't).
	- Returns the address, or `0xffffffffffffffff` on failure.
- `int munmap(void *addr, size_t length);` — unmaps a range at the **start, the end, or the whole** of a mapping (never punches a hole). `MAP_SHARED` → modified pages are written back to the file.
- Tests: `mmaptest` (`mmap_test: ALL OK`, `fork_test: OK`), plus `usertests`.

![MIT6S081_Lab10_mmap|750](../HW/Picture/MIT6S081_Lab10_mmap.png)

##### Step 1 — Plumbing and the VMA
**Q:** Add the two syscalls, and a per-process table of **virtual memory areas** (VMAs) recording each mapping.

**Ans:**
- `SYS_mmap 22`, `SYS_munmap 23` in `kernel/syscall.h`; entries in `syscall.c`; `entry("mmap"); entry("munmap");` in `user/usys.pl`; prototypes in `user/user.h`; `_mmaptest` in `UPROGS`.
- `kernel/proc.h`:
```c
#define NVMA 16

struct vma {
  int used;
  uint64 addr;          // start (page aligned)
  uint64 len;
  int prot;             // PROT_READ | PROT_WRITE ...
  int flags;            // MAP_SHARED / MAP_PRIVATE
  struct file *f;
  uint64 off;           // file offset that corresponds to addr
};

// in struct proc:
  struct vma vmas[NVMA];       // memory-mapped regions
  uint64 vmatop;               // VMAs are placed downward from here
```
- `allocproc()`: `memset(p->vmas, 0, sizeof(p->vmas)); p->vmatop = TRAPFRAME;`
- Placing VMAs **below the trapframe** (not at `p->sz`) keeps them out of the way of `sbrk`, and `uvmcopy`/`uvmfree` (which only cover `0..sz`) never see them.

##### Step 2 — sys_mmap (lazy)
**Q:** Find an unused region of the address space, record a VMA, take a reference on the file — but **don't allocate or read anything yet** (a mapped file can be larger than physical memory).

**Ans:**
```c
uint64
sys_mmap(void)
{
  uint64 addr, len;
  int prot, flags, fd, off;
  struct file *f;
  struct proc *p = myproc();

  if(argaddr(0, &addr) < 0 || argaddr(1, &len) < 0 || argint(2, &prot) < 0 ||
     argint(3, &flags) < 0 || argfd(4, &fd, &f) < 0 || argint(5, &off) < 0)
    return -1;

  // can't map read-only file as writable-shared (changes would be written back)
  if((flags & MAP_SHARED) && (prot & PROT_WRITE) && !f->writable)
    return -1;
  if((prot & PROT_READ) && !f->readable)
    return -1;

  for(int i = 0; i < NVMA; i++){
    struct vma *v = &p->vmas[i];
    if(!v->used){
      len = PGROUNDUP(len);
      p->vmatop -= len;
      v->used = 1;
      v->addr = p->vmatop;
      v->len = len;
      v->prot = prot;
      v->flags = flags;
      v->f = filedup(f);        // file stays open even if fd is closed
      v->off = off;
      return v->addr;
    }
  }
  return -1;
}
```
- `filedup` → closing the fd after `mmap` doesn't free the file (`mmaptest` does exactly that).
- Simple bump allocation (`vmatop` only goes down) is enough for the tests.

##### Step 3 — Page-fault handler
**Q:** On a fault in a mapped region, allocate a page, read the matching 4 KB of the file into it, and map it with the VMA's permissions.

**Ans:**
- `usertrap()` in `kernel/trap.c`, before the `devintr` branch:
```c
  } else if(r_scause() == 13 || r_scause() == 15){
    // load / store page fault
    if(mmap_fault(r_stval(), r_scause()) < 0)
      p->killed = 1;
  } else if((which_dev = devintr()) != 0){
```
- `mmap_fault` (e.g. in `kernel/sysfile.c`, needs `fs.h`, `sleeplock.h`, `file.h`):
```c
int
mmap_fault(uint64 va, uint64 scause)
{
  struct proc *p = myproc();
  struct vma *v = 0;

  for(int i = 0; i < NVMA; i++){
    struct vma *c = &p->vmas[i];
    if(c->used && va >= c->addr && va < c->addr + c->len){
      v = c;
      break;
    }
  }
  if(v == 0)
    return -1;                                  // not a mapped address
  if(scause == 13 && !(v->prot & PROT_READ))
    return -1;
  if(scause == 15 && !(v->prot & PROT_WRITE))
    return -1;                                  // write to read-only mapping

  va = PGROUNDDOWN(va);
  char *mem = kalloc();
  if(mem == 0)
    return -1;
  memset(mem, 0, PGSIZE);                       // bytes past EOF read as 0

  ilock(v->f->ip);
  readi(v->f->ip, 0, (uint64)mem, v->off + (va - v->addr), PGSIZE);
  iunlock(v->f->ip);

  int perm = PTE_U;
  if(v->prot & PROT_READ)  perm |= PTE_R;
  if(v->prot & PROT_WRITE) perm |= PTE_W;
  if(v->prot & PROT_EXEC)  perm |= PTE_X;
  if(mappages(p->pagetable, va, PGSIZE, (uint64)mem, perm) != 0){
    kfree(mem);
    return -1;
  }
  return 0;
}
```
- Add `int mmap_fault(uint64, uint64);` to `kernel/defs.h`.
- Pages never touched are never mapped → `uvmunmap` must tolerate holes. In `kernel/vm.c`:
```c
    if((pte = walk(pagetable, a, 0)) == 0)
      continue;   // panic("uvmunmap: walk");  -- lazily mapped region
    if((*pte & PTE_V) == 0)
      continue;   // panic("uvmunmap: not mapped");
```

##### Step 4 — munmap (+ write-back)
**Q:** Unmap the pages; for `MAP_SHARED`, first write modified pages back to the file. When a VMA becomes empty, drop the file reference.

**Ans:**
```c
// write [va, va+len) of mapping v back to its file (MAP_SHARED)
static void
mmap_writeback(struct vma *v, uint64 va, uint64 len)
{
  struct proc *p = myproc();
  struct inode *ip = v->f->ip;
  int max = ((MAXOPBLOCKS-1-1-2) / 2) * BSIZE;   // same limit as filewrite

  for(uint64 a = va; a < va + len; a += PGSIZE){
    pte_t *pte = walk(p->pagetable, a, 0);
    if(pte == 0 || (*pte & PTE_V) == 0)
      continue;                                  // never faulted in
    uint64 off = v->off + (a - v->addr);
    if(off >= ip->size)
      continue;                                  // don't grow the file
    uint64 n = PGSIZE;
    if(off + n > ip->size)
      n = ip->size - off;
    // split into log-sized transactions
    for(uint64 done = 0; done < n; ){
      uint64 n1 = n - done;
      if(n1 > max)
        n1 = max;
      begin_op();
      ilock(ip);
      writei(ip, 1, a + done, off + done, n1);  // user_src=1: read from user va
      iunlock(ip);
      end_op();
      done += n1;
    }
  }
}

int
do_munmap(struct proc *p, uint64 addr, uint64 len)
{
  struct vma *v = 0;
  for(int i = 0; i < NVMA; i++){
    struct vma *c = &p->vmas[i];
    if(c->used && addr >= c->addr && addr < c->addr + c->len){
      v = c;
      break;
    }
  }
  if(v == 0)
    return -1;

  addr = PGROUNDDOWN(addr);
  len = PGROUNDUP(len);
  if(addr + len > v->addr + v->len)
    len = v->addr + v->len - addr;

  if((v->flags & MAP_SHARED) && (v->prot & PROT_WRITE))
    mmap_writeback(v, addr, len);

  uvmunmap(p->pagetable, addr, len / PGSIZE, 1);

  if(addr == v->addr){            // unmapped the start
    v->addr += len;
    v->off += len;
  }
  v->len -= len;                  // (or the end)

  if(v->len == 0){
    fileclose(v->f);
    v->used = 0;
  }
  return 0;
}

uint64
sys_munmap(void)
{
  uint64 addr, len;
  if(argaddr(0, &addr) < 0 || argaddr(1, &len) < 0)
    return -1;
  return do_munmap(myproc(), addr, len);
}
```
- Real kernels write back only **dirty** pages (`PTE_D`); writing back every mapped page is fine for the lab. `writei` with `user_src = 1` copies from the process's own mapping of the page.

##### Step 5 — exit and fork
**Q:** `exit` must unmap everything (as if `munmap` were called); `fork` must give the child the same mappings.

**Ans:**
- `exit()` in `kernel/proc.c`, before closing the open files:
```c
  // unmap all memory-mapped regions (writes back MAP_SHARED pages)
  for(int i = 0; i < NVMA; i++){
    if(p->vmas[i].used)
      do_munmap(p, p->vmas[i].addr, p->vmas[i].len);
  }
```
	- Needed before `proc_freepagetable` anyway: `freewalk` panics if leaf PTEs are still mapped.
- `fork()`, after copying the open files:
```c
  for(int i = 0; i < NVMA; i++){
    np->vmas[i] = p->vmas[i];
    if(p->vmas[i].used)
      filedup(np->vmas[i].f);       // child holds its own reference
  }
  np->vmatop = p->vmatop;
```
	- The child's pages are **not copied**: it faults them in from the file on first touch (simple; sharing physical pages for `MAP_SHARED` would be the optional challenge).

> 💡 `mmap` = **lazy allocation + file read in the fault handler**. The VMA says *what should be there*; the page table says *what is there right now*.

##### Optional challenges
- Share physical pages between processes that map the same file (needs ref counts on pages, like Lab 5 COW); use the bcache pages directly; make `exec` map the ELF text with mmap-style lazy loading; write back only dirty pages (`PTE_D`).
