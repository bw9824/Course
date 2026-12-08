# Lab 8 — Parallelism / Locking (lock)
- Goal: redesign code to **reduce lock contention** on multi-core xv6 — the memory allocator and the block cache.
- Contention is measured by `acquire()`: for each lock it counts `#acquire()` calls and `#test-and-set` spins (loop iterations when the lock was already held). `kalloctest` / `bcachetest` print the top contended locks.
- Background: LEC10 (locking), xv6 book ch. 6 "Locking" and 8.1–8.3 (bcache).

##### Task 1 — Memory allocator (moderate)
**Q:** `kalloctest` shows heavy contention on the single `kmem.lock` (one free list for all CPUs). Give **each CPU its own free list and lock**; when a CPU's list is empty, **steal** part of another CPU's list. All lock names must start with `"kmem"`. Target: `kmem` locks with near-zero test-and-set count.

**Ans:**
![MIT6S081_Lab8_kalloc|650](../HW/Picture/MIT6S081_Lab8_kalloc.png)
- `cpuid()` is only valid with interrupts off (a timer interrupt may move us to another CPU) → wrap it in `push_off()` / `pop_off()`.
- `freerange()` gives all memory to the CPU that runs `kinit()`; other CPUs then steal from it — fine.
```c
struct {
  struct spinlock lock;
  struct run *freelist;
} kmem[NCPU];

void
kinit()
{
  for(int i = 0; i < NCPU; i++)
    initlock(&kmem[i].lock, "kmem");
  freerange(end, (void*)PHYSTOP);
}

void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  push_off();
  int id = cpuid();
  acquire(&kmem[id].lock);
  r->next = kmem[id].freelist;
  kmem[id].freelist = r;
  release(&kmem[id].lock);
  pop_off();
}

void *
kalloc(void)
{
  struct run *r;

  push_off();
  int id = cpuid();

  acquire(&kmem[id].lock);
  r = kmem[id].freelist;
  if(r)
    kmem[id].freelist = r->next;
  release(&kmem[id].lock);

  if(!r){
    // own list empty: steal one page from another CPU
    for(int i = 0; i < NCPU; i++){
      if(i == id)
        continue;
      acquire(&kmem[i].lock);
      r = kmem[i].freelist;
      if(r)
        kmem[i].freelist = r->next;
      release(&kmem[i].lock);
      if(r)
        break;
    }
  }
  pop_off();

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
```
- Hold **at most one** `kmem` lock at a time while stealing → no lock-order deadlock between two CPUs stealing from each other.
- Stealing one page is enough to pass; stealing a batch (e.g. half the victim's list) reduces how often a CPU has to steal.

##### Task 2 — Buffer cache (hard)
**Q:** `bcachetest` shows contention on the single `bcache.lock` (protects the whole LRU list). Make `bget`/`brelse` scale: lookups of **different blocks** should not contend. All lock names must start with `"bcache"`. Can't use per-CPU caches (a block must be cached at most once).

**Ans:**
![MIT6S081_Lab8_bcache|750](../HW/Picture/MIT6S081_Lab8_bcache.png)
- **Hash table** of buckets (prime size, e.g. 13) keyed by `blockno`, each with its own lock → hits on different buckets run in parallel.
- **Drop the global LRU list**: record `b->timestamp = ticks` in `brelse` when `refcnt` drops to 0; eviction picks the free buffer with the **smallest timestamp**.
- **Eviction** (miss) moves a buffer between buckets → serialize all evictions with `bcache.lock`, and **re-check** the target bucket after taking it (another CPU may have cached the same block meanwhile → must not cache a block twice).
- Add `uint timestamp;` to `struct buf` (`kernel/buf.h`).
```c
#define NBUCKET 13
#define HASH(blockno) ((blockno) % NBUCKET)

extern uint ticks;

struct {
  struct spinlock lock;            // serializes eviction
  struct buf buf[NBUF];
  struct spinlock bucketlock[NBUCKET];
  struct buf bucket[NBUCKET];      // dummy head of each bucket's list
} bcache;

void
binit(void)
{
  struct buf *b;

  initlock(&bcache.lock, "bcache");
  for(int i = 0; i < NBUCKET; i++){
    initlock(&bcache.bucketlock[i], "bcache.bucket");
    bcache.bucket[i].next = 0;
  }
  // put all buffers in bucket 0 at first
  for(b = bcache.buf; b < bcache.buf+NBUF; b++){
    initsleeplock(&b->lock, "buffer");
    b->timestamp = 0;
    b->next = bcache.bucket[0].next;
    bcache.bucket[0].next = b;
  }
}

static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;
  int id = HASH(blockno);

  // 1. Is the block already cached?
  acquire(&bcache.bucketlock[id]);
  for(b = bcache.bucket[id].next; b; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.bucketlock[id]);
      acquiresleep(&b->lock);
      return b;
    }
  }
  release(&bcache.bucketlock[id]);

  // 2. Not cached: one eviction at a time.
  acquire(&bcache.lock);

  // re-check: someone may have cached it after we released the bucket lock
  acquire(&bcache.bucketlock[id]);
  for(b = bcache.bucket[id].next; b; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.bucketlock[id]);
      release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  release(&bcache.bucketlock[id]);

  // 3. Find the least recently used free buffer in any bucket.
  //    Keep holding the lock of the bucket that contains the best candidate.
  struct buf *prev_best = 0;   // node *before* the best buffer
  int holding = -1;
  for(int i = 0; i < NBUCKET; i++){
    acquire(&bcache.bucketlock[i]);
    int found = 0;
    for(struct buf *p = &bcache.bucket[i]; p->next; p = p->next){
      if(p->next->refcnt == 0 &&
         (!prev_best || p->next->timestamp < prev_best->next->timestamp)){
        prev_best = p;
        found = 1;
      }
    }
    if(found){
      if(holding != -1)
        release(&bcache.bucketlock[holding]);
      holding = i;
    } else {
      release(&bcache.bucketlock[i]);
    }
  }
  if(!prev_best)
    panic("bget: no buffers");

  // unlink from its old bucket
  b = prev_best->next;
  prev_best->next = b->next;
  release(&bcache.bucketlock[holding]);

  // insert into the target bucket
  acquire(&bcache.bucketlock[id]);
  b->dev = dev;
  b->blockno = blockno;
  b->valid = 0;
  b->refcnt = 1;
  b->next = bcache.bucket[id].next;
  bcache.bucket[id].next = b;
  release(&bcache.bucketlock[id]);

  release(&bcache.lock);
  acquiresleep(&b->lock);
  return b;
}

void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  int id = HASH(b->blockno);
  acquire(&bcache.bucketlock[id]);
  b->refcnt--;
  if (b->refcnt == 0) {
    // no one is waiting for it: remember when it was last used
    b->timestamp = ticks;
  }
  release(&bcache.bucketlock[id]);
}

void
bpin(struct buf *b) {
  int id = HASH(b->blockno);
  acquire(&bcache.bucketlock[id]);
  b->refcnt++;
  release(&bcache.bucketlock[id]);
}

void
bunpin(struct buf *b) {
  int id = HASH(b->blockno);
  acquire(&bcache.bucketlock[id]);
  b->refcnt--;
  release(&bcache.bucketlock[id]);
}
```
- **Deadlock check**: in step 3 bucket locks are taken in increasing index order while holding at most one earlier one, and only an eviction (under `bcache.lock`, so only one at a time) ever holds two bucket locks → no cycle. The hit path holds one bucket lock only.
- **Correctness**: a buffer with `refcnt == 0` can't gain a reference while we hold its bucket lock, and the bucket lock is held from choosing it until it's unlinked.
- Hits on blocks in different buckets touch different locks → `bcachetest` contention near 0. Run `usertests` too (the FS still has to work).

> 💡 Same idea in both tasks: **split one hot lock into many** (per-CPU / per-bucket), keep the rare slow path (steal / evict) correct with a more careful protocol.
