# Locks

> Context: CH26 needed **mutual exclusion** for critical sections. A **lock** around a critical section makes it run as if it were one atomic instruction. Crux: how to build an efficient lock — what **hardware** support and **OS** support are needed?

![OSTEP_CH28_lock_family|800](Picture/OSTEP_CH28_lock_family.png)

## 1. Locks: The Basic Idea
```c
lock_t mutex;   // some globally-allocated lock 'mutex'
...
lock(&mutex);
balance = balance + 1;
unlock(&mutex);
```
- A lock variable is either **available** (unlocked, free) or **acquired** (locked, held — by exactly one **owner**).
- `lock()`: if free → take it and enter; else → wait. `unlock()`: free it (or hand it to a waiter).
- Locks give back some **control over scheduling** to the programmer.

## 2. Pthread Locks
```c
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
Pthread_mutex_lock(&lock);    // wrapper; exits on failure
balance = balance + 1;
Pthread_mutex_unlock(&lock);
```
| Strategy | Meaning |
|---|---|
| **Coarse-grained** | One big lock for everything |
| **Fine-grained** | Different locks for different data → more threads in locked code at once |

## 3. Evaluating Locks
| Criterion | Question |
|---|---|
| **Correctness** | Does it provide **mutual exclusion**? |
| **Fairness** | Does every waiting thread eventually get it (no **starvation**)? |
| **Performance** | Overhead with no contention; with contention on **one CPU**; with contention on **many CPUs** |

## 4. Controlling Interrupts
```c
void lock()   { DisableInterrupts(); }
void unlock() { EnableInterrupts(); }
```
| ✅ | ❌ |
|---|---|
| Simple (single CPU) | Requires trusting apps with a **privileged** operation → a greedy/buggy program could monopolize the CPU (e.g., lock then loop forever) |
| | Doesn't work on **multiprocessors** |
| | **Lost interrupts** (e.g., a disk completion) |
| | Slow on modern CPUs |
- Used only **inside the OS**, in limited cases.

## 5. A Failed Attempt: Just Loads/Stores (Fig 28.1)
```c
typedef struct __lock_t { int flag; } lock_t;
void init(lock_t *mutex) {
    // 0 -> lock is available, 1 -> held
    mutex->flag = 0;
}
void lock(lock_t *mutex) {
    while (mutex->flag == 1)    // TEST the flag
        ;                       // spin-wait (do nothing)
    mutex->flag = 1;            // now SET it!
}
void unlock(lock_t *mutex) {
    mutex->flag = 0;
}
```
- ❌ **Correctness** (Fig 28.2): T1 sees flag = 0, interrupt; T2 sees flag = 0 and sets it; T1 resumes and also sets it → **both** in the critical section.
- ❌ **Performance**: **spin-waiting** burns CPU.

> 💡 **Think like a malicious scheduler**: imagine the worst possible interrupt timing to find races.

> 💡 **Dekker's / Peterson's algorithms**: mutual exclusion with only loads and stores — but they need hardware with **sequential consistency**, which modern relaxed-memory CPUs don't give without fences. Hardware support is simpler.

## 6. Test-And-Set (Atomic Exchange) Spin Lock (Fig 28.3)
```c
int TestAndSet(int *old_ptr, int new) {    // done atomically by hardware
    int old = *old_ptr;   // fetch old value at old_ptr
    *old_ptr = new;       // store 'new' into old_ptr
    return old;           // return the old value
}

typedef struct __lock_t { int flag; } lock_t;
void init(lock_t *lock) { lock->flag = 0; }
void lock(lock_t *lock) {
    while (TestAndSet(&lock->flag, 1) == 1)
        ;   // spin-wait (do nothing)
}
void unlock(lock_t *lock) { lock->flag = 0; }
```
- x86 `xchg`, SPARC `ldstub`. On one CPU needs a **preemptive** scheduler (else the spinning thread never gives up the CPU).

### Evaluating spin locks
| Criterion | Spin lock |
|---|---|
| Correctness | ✅ |
| Fairness | ❌ A thread may spin forever (**starvation**) |
| Performance, 1 CPU | ❌ Painful: if the holder is preempted, each waiter spins a whole time slice |
| Performance, many CPUs (threads ≈ CPUs) | ✅ Reasonable — the holder runs on another CPU and finishes soon |

## 7. Compare-And-Swap (Fig 28.4)
```c
int CompareAndSwap(int *ptr, int expected, int new) {
    int original = *ptr;
    if (original == expected)
        *ptr = new;
    return original;
}
void lock(lock_t *lock) {
    while (CompareAndSwap(&lock->flag, 0, 1) == 1)
        ;   // spin
}
```
- SPARC CAS, x86 `cmpxchg`. More powerful than test-and-set (used for **lock-free** synchronization, CH32).

## 8. Load-Linked / Store-Conditional (Figs 28.5, 28.6)
```c
int LoadLinked(int *ptr) { return *ptr; }
int StoreConditional(int *ptr, int value) {
    if (no update to *ptr since LoadLinked to this address) {
        *ptr = value;
        return 1;   // success!
    } else {
        return 0;   // failed to update
    }
}
void lock(lock_t *lock) {
    while (1) {
        while (LoadLinked(&lock->flag) == 1)
            ;   // spin until it's zero
        if (StoreConditional(&lock->flag, 1) == 1)
            return;   // if set-it-to-1 was a success: all done
                      // otherwise: try it all over again
    }
}
// shorter: while (LoadLinked(&lock->flag) || !StoreConditional(&lock->flag, 1)) ;
void unlock(lock_t *lock) { lock->flag = 0; }
```
- MIPS, Alpha, PowerPC, ARM.

> 💡 **Less code is better code (Lauer's Law)**: short, simple code has fewer bugs.

## 9. Fetch-And-Add → Ticket Lock (Fig 28.7)
```c
int FetchAndAdd(int *ptr) {
    int old = *ptr;
    *ptr = old + 1;
    return old;
}
typedef struct __lock_t { int ticket; int turn; } lock_t;
void lock_init(lock_t *lock) { lock->ticket = 0; lock->turn = 0; }
void lock(lock_t *lock) {
    int myturn = FetchAndAdd(&lock->ticket);
    while (lock->turn != myturn)
        ;   // spin
}
void unlock(lock_t *lock) { lock->turn = lock->turn + 1; }
```
![OSTEP_CH28_ticket_lock|650](Picture/OSTEP_CH28_ticket_lock.png)
- ✅ **Progress / fairness**: once a thread has its ticket, it will run in the future (FIFO).

## 10. Too Much Spinning: What Now?
- Holder preempted → N−1 threads spin for whole time slices. Hardware alone can't fix this → need **OS support**.

### A simple approach: just yield (Fig 28.8)
```c
void lock() {
    while (TestAndSet(&flag, 1) == 1)
        yield();   // give up the CPU
}
```
- OK for 2 threads on 1 CPU. With 100 threads: lots of context switches (each costly), and **starvation** still possible.

### Using queues: sleeping instead of spinning (Fig 28.9, Solaris `park()` / `unpark()`)
```c
typedef struct __lock_t {
    int flag;
    int guard;
    queue_t *q;
} lock_t;

void lock_init(lock_t *m) { m->flag = 0; m->guard = 0; queue_init(m->q); }

void lock(lock_t *m) {
    while (TestAndSet(&m->guard, 1) == 1)
        ;   // acquire guard lock by spinning
    if (m->flag == 0) {
        m->flag = 1;   // lock is acquired
        m->guard = 0;
    } else {
        queue_add(m->q, gettid());
        setpark();     // new: about to park
        m->guard = 0;
        park();
    }
}

void unlock(lock_t *m) {
    while (TestAndSet(&m->guard, 1) == 1)
        ;   // acquire guard lock by spinning
    if (queue_empty(m->q))
        m->flag = 0;   // let go of lock; no one wants it
    else
        unpark(queue_remove(m->q));   // hold lock (for next thread!)
    m->guard = 0;
}
```
- `guard` is only spun on for a few instructions → little waste. The queue gives **FIFO** order → no starvation.
- **flag is not reset** when waking the next thread: the lock is **passed directly** to it (it isn't holding the guard when it wakes).
- **Wakeup/waiting race**: a thread is about to `park()` but the holder releases first and `unpark()`s it → it would sleep forever. Fix: **`setpark()`** — if `unpark` happens before `park`, `park` returns immediately.

> 💡 **Priority inversion** (another reason to avoid spin locks): a high-priority thread spins waiting for a lock held by a low-priority thread that never gets to run (Mars Pathfinder). Fixes: **priority inheritance**, or give all threads the same priority.

## 11. Different OS, Different Support: Linux Futex (Fig 28.10)
| Call | Meaning |
|---|---|
| `futex_wait(address, expected)` | Sleep **only if** `*address == expected` (else return immediately) |
| `futex_wake(address)` | Wake one thread waiting on this futex's in-kernel queue |
```c
void mutex_lock(int *mutex) {
    int v;
    // Bit 31 was clear, we got the mutex (the fastpath)
    if (atomic_bit_test_set(mutex, 31) == 0)
        return;
    atomic_increment(mutex);
    while (1) {
        if (atomic_bit_test_set(mutex, 31) == 0) {
            atomic_decrement(mutex);
            return;
        }
        // We have to wait. First make sure the futex value
        // we are monitoring is truly negative (locked).
        v = *mutex;
        if (v >= 0)
            continue;
        futex_wait(mutex, v);
    }
}

void mutex_unlock(int *mutex) {
    // Adding 0x80000000 to counter results in 0 if and
    // only if there are not other interested threads
    if (atomic_add_zero(mutex, 0x80000000))
        return;
    // There are other threads waiting for this mutex,
    // wake one of them up.
    futex_wake(mutex);
}
```
- One integer: **high bit** = held (so the value is **negative** when locked), **other bits** = number of waiters.
- **Fast path** (no contention): one atomic op, **no system call**.

## 12. Two-Phase Locks
- Phase 1: **spin** a while, hoping the lock is released soon. Phase 2: **sleep** (futex) until it's free.
- Linux's lock above is a form of this (it spins only once). A **hybrid** — works well when locks are usually released quickly.

## 13. Summary
| Lock | Needs | Fair? | Waiting |
|---|---|---|---|
| Disable interrupts | Kernel privilege, 1 CPU | — | — |
| Spin lock (TAS / CAS / LL-SC) | Atomic instruction | ❌ | Spin |
| Ticket lock | Fetch-and-add | ✅ FIFO | Spin |
| Queue lock (park/unpark, futex) | Atomic instruction + OS sleep/wake | ✅ | Sleep |
| Two-phase lock | Both | ✅ | Spin, then sleep |
