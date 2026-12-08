# Lab 6 — Multithreading (thread)
- Goal: context switching in a user-level thread package, parallel speed-up with threads + locks, and a barrier with condition variables.
- Reading: xv6 book ch. 7 "Scheduling" and the matching code (`swtch.S`, `proc.c`).
- Parts 2 and 3 run on **real Linux/macOS** (pthreads), not xv6: `make ph`, `make barrier`.

##### Task 1 — Uthread: switching between threads (moderate)
**Q:** `user/uthread.c` has a user-level threads package missing thread creation and switching. Fill in `thread_create()`, `thread_schedule()` and `thread_switch` (`user/uthread_switch.S`) so that a new thread starts in the function given to `thread_create` **on its own stack**, and `thread_switch` saves the old thread's registers and restores the new one's.

**Ans:**
![MIT6S081_Lab6_uthread|650](../HW/Picture/MIT6S081_Lab6_uthread.png)
- `thread_switch` is called like a normal C function → the compiler already saved **caller-saved** registers → only **callee-saved** ones need saving: `ra`, `sp`, `s0`–`s11` (same as the kernel's `struct context` / `swtch`).
- Add a context to each thread (`user/uthread.c`):
```c
struct context {
  uint64 ra;
  uint64 sp;
  // callee-saved
  uint64 s0;
  uint64 s1;
  uint64 s2;
  uint64 s3;
  uint64 s4;
  uint64 s5;
  uint64 s6;
  uint64 s7;
  uint64 s8;
  uint64 s9;
  uint64 s10;
  uint64 s11;
};

struct thread {
  char       stack[STACK_SIZE]; /* the thread's stack */
  int        state;             /* FREE, RUNNING, RUNNABLE */
  struct context context;       /* saved registers */
};
```
- `thread_create`: fake a context so the first switch "returns" into `func` on the new stack (stack grows **down** → start at the top):
```c
void
thread_create(void (*func)())
{
  struct thread *t;

  for (t = all_thread; t < all_thread + MAX_THREAD; t++) {
    if (t->state == FREE) break;
  }
  t->state = RUNNABLE;
  memset(&t->context, 0, sizeof(t->context));
  t->context.ra = (uint64)func;
  t->context.sp = (uint64)t->stack + STACK_SIZE;
}
```
- `thread_schedule`, in the "switch threads?" branch:
```c
    thread_switch((uint64)&t->context, (uint64)&next_thread->context);
```
- `user/uthread_switch.S` (a0 = old context, a1 = new context):
```asm
	.text
	.globl thread_switch
thread_switch:
	sd ra, 0(a0)
	sd sp, 8(a0)
	sd s0, 16(a0)
	sd s1, 24(a0)
	sd s2, 32(a0)
	sd s3, 40(a0)
	sd s4, 48(a0)
	sd s5, 56(a0)
	sd s6, 64(a0)
	sd s7, 72(a0)
	sd s8, 80(a0)
	sd s9, 88(a0)
	sd s10, 96(a0)
	sd s11, 104(a0)

	ld ra, 0(a1)
	ld sp, 8(a1)
	ld s0, 16(a1)
	ld s1, 24(a1)
	ld s2, 32(a1)
	ld s3, 40(a1)
	ld s4, 48(a1)
	ld s5, 56(a1)
	ld s6, 64(a1)
	ld s7, 72(a1)
	ld s8, 80(a1)
	ld s9, 88(a1)
	ld s10, 96(a1)
	ld s11, 104(a1)
	ret    /* return to ra */
```
- Output: `thread_a/b/c started`, then interleaved `thread_x 0 … 99`, `exit after 100`, `thread_schedule: no runnable threads`.
- *gdb: why can a breakpoint at `uthread.c:60` hit before you run `uthread`?* Breakpoints are on **virtual addresses**; other processes (e.g. the shell) can execute code at the same address.

##### Task 2 — Using threads (moderate)
**Q:** `notxv6/ph.c` is a hash table that's correct with 1 thread but **loses keys** with 2. Explain why (`answers-thread.txt`), add locks so 0 keys are missing (`ph_safe`), then make puts run in parallel so 2 threads give ≥ 1.25× the puts/s of 1 thread (`ph_fast`).

**Ans:**
![MIT6S081_Lab6_ph_race|600](../HW/Picture/MIT6S081_Lab6_ph_race.png)
- **Why keys go missing**: two threads `put` into the **same bucket**; both read the old head `table[i]`, both build an entry pointing to it, then both write `table[i]` → the first write is overwritten → that key is lost. With 1 thread this interleaving can't happen.
- **One global lock** fixes correctness but serializes all puts → no speed-up.
- **Lock per bucket**: puts to different buckets don't touch the same memory → run in parallel.
```c
struct entry *table[NBUCKET];
pthread_mutex_t locks[NBUCKET];   // one lock per bucket

static
void put(int key, int value)
{
  int i = key % NBUCKET;

  pthread_mutex_lock(&locks[i]);
  // is the key already present?
  struct entry *e = 0;
  for (e = table[i]; e != 0; e = e->next) {
    if (e->key == key)
      break;
  }
  if(e){
    // update the existing key.
    e->value = value;
  } else {
    // the new is new.
    insert(key, value, &table[i], table[i]);
  }
  pthread_mutex_unlock(&locks[i]);
}
```
- In `main`, before creating the threads:
```c
  for (int i = 0; i < NBUCKET; i++)
    pthread_mutex_init(&locks[i], NULL);
```
- `get` needs no lock here: the get phase runs only after all puts finished (and it never modifies the table).
- Measured on a 2-core Linux box with this code:
```
$ ./ph 1
100000 puts, 10.173 seconds, 9830 puts/second
0: 0 keys missing
$ ./ph 2
100000 puts, 5.967 seconds, 16760 puts/second
1: 0 keys missing
0: 0 keys missing
```
	→ 1.7× speed-up, 0 keys missing.

##### Task 3 — Barrier (moderate)
**Q:** Implement `barrier()` in `notxv6/barrier.c`: every thread blocks until **all** `nthread` threads have called it, then `bstate.round++`. Handle successive rounds, and a fast thread racing into the **next** round before the others have left the current one.

**Ans:**
- `pthread_cond_wait(&cond, &mutex)` = xv6 `sleep`: releases the mutex while sleeping, re-acquires before returning. `pthread_cond_broadcast` = `wakeup` of all waiters.
- The **last** thread to arrive resets the count, advances the round and wakes everyone. Others wait **in a loop** until the round number changes (spurious wakeups; a fast thread re-entering only touches the counter of the *new* round).
```c
static void
barrier()
{
  pthread_mutex_lock(&bstate.barrier_mutex);
  int myround = bstate.round;
  bstate.nthread++;
  if (bstate.nthread == nthread) {
    // last thread to arrive: start the next round, wake everyone
    bstate.nthread = 0;
    bstate.round++;
    pthread_cond_broadcast(&bstate.barrier_cond);
  } else {
    // wait until the round changes (loop: wakeups may be spurious)
    while (myround == bstate.round)
      pthread_cond_wait(&bstate.barrier_cond, &bstate.barrier_mutex);
  }
  pthread_mutex_unlock(&bstate.barrier_mutex);
}
```
- Verified: `./barrier 1`, `./barrier 2`, `./barrier 4` → `OK; passed`.

##### Optional challenges
- Make uthread work with blocking syscalls / multiple cores (scheduler activations, or one kernel thread per user thread like Linux — needs TLB shootdown); add locks, condition variables, barriers to uthread.
