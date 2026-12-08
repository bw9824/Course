# CH31 HW – Semaphores (code)

> **Context.** Homework for CH31 (Semaphores). You fill in the skeletons from `ostep-homework/threads-sema` using only POSIX semaphores (`Sem_init`/`Sem_wait`/`Sem_post` = `sem_init`/`sem_wait`/`sem_post` wrapped in `assert`). All solutions were compiled with `gcc -Wall -pthread` and tested; the outputs below are real. Starter-code comments are kept unchanged. Full sources: `HW/code/threads-sema/`.

## Problem 1
**Q:** Implement fork/join (`fork-join.c`): the parent waits for the child. Add `sleep(1)` in the child to test.

**Ans:** One semaphore initialised to **0**. The parent `wait`s (it blocks because the value is 0) and the child `post`s when it is done. This works whichever thread runs first: if the child posts first, the value becomes 1 and the parent's wait returns immediately.
```c
sem_t s; 

void *child(void *arg) {
    sleep(1);                 // added per HW: child is slow, parent must still wait
    printf("child\n");
    // use semaphore here
    Sem_post(&s);             // signal: child is done
    return NULL;
}

int main(int argc, char *argv[]) {
    pthread_t p;
    printf("parent: begin\n");
    // init semaphore here
    Sem_init(&s, 0);          // 0: parent must wait until child posts
    Pthread_create(&p, NULL, child, NULL);
    // use semaphore here
    Sem_wait(&s);             // join: block until child posts
    printf("parent: end\n");
    return 0;
}
```
```
parent: begin
child
parent: end
```

## Problem 2
**Q:** Solve the **rendezvous** problem with two semaphores (`rendezvous.c`): neither child prints "after" until both have printed "before".

**Ans:** Each child **announces** its arrival (post its own semaphore) and then **waits for the other** one. Post **before** wait; otherwise both would wait first and deadlock.
```c
sem_t s1, s2;

void *child_1(void *arg) {
    printf("child 1: before\n");
    // what goes here?
    Sem_post(&s1);            // "I (1) have arrived"
    Sem_wait(&s2);            // wait until 2 has arrived
    printf("child 1: after\n");
    return NULL;
}

void *child_2(void *arg) {
    sleep(1);                 // test: make child 2 arrive late
    printf("child 2: before\n");
    // what goes here?
    Sem_post(&s2);            // "I (2) have arrived"
    Sem_wait(&s1);            // wait until 1 has arrived
    printf("child 2: after\n");
    return NULL;
}
// main:  Sem_init(&s1, 0);  Sem_init(&s2, 0);
```
```
parent: begin
child 1: before
child 2: before      ← printed 1 s later; child 1 waited for it
child 2: after
child 1: after
parent: end
```

## Problem 3
**Q:** Write a general `barrier()` for N threads (`barrier.c`).

**Ans:** Use a counter protected by a mutex semaphore, plus a **turnstile** semaphore that starts at 0. The last thread to arrive opens the turnstile. Each thread that passes through re-posts it so the next waiter can pass too.
```c
typedef struct __barrier_t {
    // add semaphores and other information here
    sem_t mutex;     // protects count
    sem_t turnstile; // threads wait here until the last one arrives
    int count;       // how many threads have arrived
    int n;           // how many threads must arrive
} barrier_t;

void barrier_init(barrier_t *b, int num_threads) {
    // initialization code goes here
    Sem_init(&b->mutex, 1);
    Sem_init(&b->turnstile, 0);
    b->count = 0;
    b->n = num_threads;
}

void barrier(barrier_t *b) {
    // barrier code goes here
    Sem_wait(&b->mutex);
    b->count++;
    if (b->count == b->n)            // last to arrive opens the turnstile
        Sem_post(&b->turnstile);
    Sem_post(&b->mutex);

    Sem_wait(&b->turnstile);         // wait for the last arrival ...
    Sem_post(&b->turnstile);         // ... then let the next waiter through
}
```
```
$ ./barrier 5
parent: begin
child 1: before   child 0: before   child 2: before   child 3: before   child 4: before
child 4: after    child 2: after    child 3: after    child 0: after    child 1: after
parent: end
```
- All 5 "before" lines appear before any "after" line ✓. This barrier is **single-use**, which is all the HW needs. A reusable barrier needs a second turnstile (Downey, §3.7).

## Problem 4
**Q:** Solve reader–writer **without** worrying about starvation (`reader-writer.c`). Show that starvation can happen.

**Ans:** This is the chapter's version: the **first reader** takes `writelock` for the whole group of readers, and the **last reader** releases it.
```c
typedef struct __rwlock_t {
    sem_t lock;       // protects readers
    sem_t writelock;  // held by one writer OR by the group of readers
    int readers;      // number of readers in the critical section
} rwlock_t;

void rwlock_acquire_readlock(rwlock_t *rw) {
    Sem_wait(&rw->lock);
    rw->readers++;
    if (rw->readers == 1)          // first reader locks out writers
        Sem_wait(&rw->writelock);
    Sem_post(&rw->lock);
}
void rwlock_release_readlock(rwlock_t *rw) {
    Sem_wait(&rw->lock);
    rw->readers--;
    if (rw->readers == 0)          // last reader lets writers in
        Sem_post(&rw->writelock);
    Sem_post(&rw->lock);
}
void rwlock_acquire_writelock(rwlock_t *rw) { Sem_wait(&rw->writelock); }
void rwlock_release_writelock(rwlock_t *rw) { Sem_post(&rw->writelock); }
```
**Starvation test**: `./reader-writer 8 1 20000` (8 readers, 1 writer, 20,000 loops each = 180,002 output lines). As long as **some** reader is inside, new readers keep joining, so `readers` rarely drops to 0 and the writer waits.

| Run | First `write` line | Last `write` line |
|---|---|---|
| 1 | **100,002** | 151,599 |
| 2 | **118,225** | 151,161 |
| 3 | **128,132** | 174,291 |
The writer gets in for the first time only after **100K+ reads**, when most readers have already finished.

## Problem 5
**Q:** Reader–writer with **no starvation** (`reader-writer-nostarve.c`): every reader and writer eventually makes progress.

**Ans:** Add a **turnstile**. A writer holds it while waiting, so **new readers queue up behind the writer** instead of overtaking it. Readers just pass through it (wait, then post right away).
```c
typedef struct __rwlock_t {
    sem_t lock;       // protects readers
    sem_t writelock;  // held by one writer OR by the group of readers
    int readers;      // number of readers in the critical section
    sem_t turnstile;  // NEW: a waiting writer holds it, so new readers queue behind it
} rwlock_t;

void rwlock_acquire_readlock(rwlock_t *rw) {
    Sem_wait(&rw->turnstile);      // pass through the turnstile (blocks if a writer waits)
    Sem_post(&rw->turnstile);
    Sem_wait(&rw->lock);
    rw->readers++;
    if (rw->readers == 1)          // first reader locks out writers
        Sem_wait(&rw->writelock);
    Sem_post(&rw->lock);
}
void rwlock_acquire_writelock(rwlock_t *rw) {
    Sem_wait(&rw->turnstile);      // stop new readers from entering
    Sem_wait(&rw->writelock);      // wait for current readers to drain
}
void rwlock_release_writelock(rwlock_t *rw) {
    Sem_post(&rw->turnstile);
    Sem_post(&rw->writelock);
}
// release_readlock / init: same as Problem 4 (+ Sem_init(&rw->turnstile, 1))
```
Same test (`8 1 20000`):

| Version | First `write` line (3 runs) |
|---|---|
| reader-writer.c | 100,002 / 118,225 / 128,132 |
| **reader-writer-nostarve.c** | **932 / 1,177 / 2,963** |

![OSTEP_HW_CH31_rw_starve|750](../Picture/OSTEP_HW_CH31_rw_starve.png)
The writer now gets in after only the readers that were already inside finish. All 20,000 writes are done by line ~27K instead of ~150K+.

## Problem 6
**Q:** Build a **no-starve mutex** from semaphores: any thread that tries to acquire it eventually gets it (`mutex-nostarve.c`). How can you show it doesn't starve?

**Ans:** POSIX semaphores don't promise FIFO wake-ups, so a plain semaphore mutex can let one thread lose forever. **Morris's algorithm** fixes this with two "waiting rooms": a **batch** of threads is gathered in room 1, door 1 is closed, and every thread in the batch gets the mutex before any newcomer can get in.
```c
typedef struct __ns_mutex_t {
    int room1, room2;   // number of threads in waiting room 1 / room 2
    sem_t mutex;        // protects room1
    sem_t t1, t2;       // turnstiles into room 2 and into the critical section
} ns_mutex_t;

void ns_mutex_init(ns_mutex_t *m) {
    m->room1 = m->room2 = 0;
    Sem_init(&m->mutex, 1);
    Sem_init(&m->t1, 1);
    Sem_init(&m->t2, 0);
}

void ns_mutex_acquire(ns_mutex_t *m) {
    Sem_wait(&m->mutex);
    m->room1++;                     // enter waiting room 1
    Sem_post(&m->mutex);

    Sem_wait(&m->t1);               // move from room 1 to room 2
    m->room2++;
    Sem_wait(&m->mutex);
    m->room1--;
    if (m->room1 == 0) {            // last of the batch: close door 1, open door 2
        Sem_post(&m->mutex);
        Sem_post(&m->t2);
    } else {
        Sem_post(&m->mutex);
        Sem_post(&m->t1);           // let the next one in room 1 through
    }

    Sem_wait(&m->t2);               // enter the critical section
    m->room2--;
}

void ns_mutex_release(ns_mutex_t *m) {
    if (m->room2 == 0) {            // batch done: reopen door 1
        Sem_post(&m->t1);
    } else {
        Sem_post(&m->t2);           // next thread of this batch
    }
}
```
> ⚠️ `{ }` braces are required around the `if/else` bodies: `Sem_post(x)` expands to `assert(...);`, and the extra `;` breaks an unbraced `else` ("else without a previous if").

**How to show no starvation**: 8 threads × 200,000 acquisitions. For each acquisition, record **how many acquisitions by other threads happened while this thread was waiting**. Starvation would show up as an unbounded number.

| Mutex | Max "overtaken" count per thread (8 threads) |
|---|---|
| `pthread_mutex_t` (500K loops) | 89,644 … **202,067**: a waiter can lose to the same thread again and again (barging) |
| **Morris ns_mutex** (200K loops) | **14–16** for every thread: bounded by about one batch (≈ 2·N) |
```
counter = 1600000 (expected 1600000)        ← mutual exclusion holds
thread 0: max acquisitions by others while waiting = 14
...
thread 7: max acquisitions by others while waiting = 15
```
- Cost: Morris is about **10× slower** (14.7 s, mostly `sys` time from semaphore wake-ups) than the barging pthread mutex. Fairness costs throughput.

## Problem 7
**Q:** Explore Downey's *The Little Book of Semaphores* for more problems.

**Ans:** Good next problems that reuse the patterns above:

| Problem | Pattern |
|---|---|
| Reusable barrier | two turnstiles |
| Dining philosophers | break the circular wait (CH31/CH32) |
| Cigarette smokers | "pusher" threads |
| Sleeping barber | bounded waiting room |
| H₂O building | barrier + multiplex |
| Unisex bathroom | lightswitch + turnstile (like Problem 5) |
The building blocks are the same few patterns: **signalling** (P1), **rendezvous** (P2), **mutex**, **multiplex**, **barrier/turnstile** (P3), and **lightswitch** (the first-in/last-out reader counter in P4).
