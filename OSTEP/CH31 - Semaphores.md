# Semaphores

> Context: Locks (CH28) and CVs (CH30) are two primitives. **Dijkstra**'s **semaphore** is one primitive that can do the job of **both**. Crux: how to use semaphores instead of locks and condition variables — and how to implement them?

## 1. Semaphores: A Definition
- An **integer value** manipulated by two routines (POSIX: `sem_wait()` / `sem_post()`; Dijkstra: **P()** / **V()**, from Dutch words).
```c
#include <semaphore.h>
sem_t s;
sem_init(&s, 0, 1);   // initial value 1; second arg 0 = shared by threads of the same process (Fig 31.1)
```
```c
int sem_wait(sem_t *s) {
    // decrement the value of semaphore s by one
    // wait if value of semaphore s is negative
}

int sem_post(sem_t *s) {
    // increment the value of semaphore s by one
    // if there are one or more threads waiting, wake one
}
```
- Both run **atomically** (Fig 31.2). `sem_post()` never waits.
- **Invariant** (Dijkstra): when the value is **negative**, −value = number of **waiting threads**.

![OSTEP_CH31_semaphore_uses|750](Picture/OSTEP_CH31_semaphore_uses.png)

> 💡 **Setting the value of a semaphore**: initialize it to the number of resources you're willing to give away **immediately after initialization**. Lock → **1**; ordering → **0**.

## 2. Binary Semaphores (Locks) (Fig 31.3)
```c
sem_t m;
sem_init(&m, 0, X);   // initialize to X; what should X be? → 1
sem_wait(&m);
// critical section here
sem_post(&m);
```
Two threads (Fig 31.5):
| Value | Thread 0 | State | Thread 1 | State |
|---|---|---|---|---|
| 1 | | Run | | Ready |
| 1 | call `sem_wait()` | Run | | Ready |
| 0 | `sem_wait()` returns | Run | | Ready |
| 0 | (crit sect begin) | Run | | Ready |
| 0 | **Interrupt; switch → T1** | Ready | | Run |
| 0 | | Ready | call `sem_wait()` | Run |
| −1 | | Ready | decr sem | Run |
| −1 | | Ready | (sem < 0) → **sleep** | Sleep |
| −1 | | Run | **switch → T0** | Sleep |
| −1 | (crit sect end) | Run | | Sleep |
| −1 | call `sem_post()` | Run | | Sleep |
| 0 | incr sem | Run | | Sleep |
| 0 | **wake(T1)** | Run | | Ready |
| 0 | `sem_post()` returns | Run | | Ready |
| 0 | Interrupt; switch → T1 | Ready | | Run |
| 0 | | Ready | `sem_wait()` returns | Run |
| 0 | | Ready | (crit sect) | Run |
| 0 | | Ready | call `sem_post()` | Run |
| 1 | | Ready | `sem_post()` returns | Run |

## 3. Semaphores for Ordering (Fig 31.6)
```c
sem_t s;

void *child(void *arg) {
    printf("child\n");
    sem_post(&s);   // signal here: child is done
    return NULL;
}

int main(int argc, char *argv[]) {
    sem_init(&s, 0, X);   // what should X be? → 0
    printf("parent: begin\n");
    pthread_t c;
    Pthread_create(&c, NULL, child, NULL);
    sem_wait(&s);         // wait here for child
    printf("parent: end\n");
    return 0;
}
```
| Case | Trace |
|---|---|
| Parent runs first (Fig 31.7) | Parent `sem_wait()` → value −1 → sleeps; child `sem_post()` → 0, wakes parent |
| Child runs first (Fig 31.8) | Child `sem_post()` → value 1; parent `sem_wait()` → 0, returns **without sleeping** |

## 4. The Producer/Consumer (Bounded Buffer) Problem
```c
int buffer[MAX];
int fill = 0;
int use  = 0;

void put(int value) {
    buffer[fill] = value;     // Line F1
    fill = (fill + 1) % MAX;  // Line F2
}

int get() {
    int tmp = buffer[use];    // Line G1
    use = (use + 1) % MAX;    // Line G2
    return tmp;
}
```
| Attempt | Problem |
|---|---|
| `empty` (init MAX) + `full` (init 0) only (Fig 31.10) | MAX > 1 with **two producers**: both run F1 before either updates `fill` → **overwrite** data (race) |
| Add `mutex` **around** the wait calls (Fig 31.11) | **Deadlock**: consumer holds mutex and sleeps on `full`; producer needs mutex to post `full` |
| `mutex` only around `put()`/`get()` (Fig 31.12) | ✅ Working solution |
```c
sem_t empty;
sem_t full;
sem_t mutex;

void *producer(void *arg) {
    int i;
    for (i = 0; i < loops; i++) {
        sem_wait(&empty);   // Line P1
        sem_wait(&mutex);   // Line P1.5 (MUTEX HERE)
        put(i);             // Line P2
        sem_post(&mutex);   // Line P2.5 (AND HERE)
        sem_post(&full);    // Line P3
    }
}

void *consumer(void *arg) {
    int i;
    for (i = 0; i < loops; i++) {
        sem_wait(&full);    // Line C1
        sem_wait(&mutex);   // Line C1.5 (MUTEX HERE)
        int tmp = get();    // Line C2
        sem_post(&mutex);   // Line C2.5 (AND HERE)
        sem_post(&empty);   // Line C3
        printf("%d\n", tmp);
    }
}

int main(int argc, char *argv[]) {
    // ...
    sem_init(&empty, 0, MAX);   // MAX are empty
    sem_init(&full,  0, 0);     // 0 are full
    sem_init(&mutex, 0, 1);     // mutex = 1 because it is a lock
    // ...
}
```

## 5. Reader-Writer Locks (Fig 31.13)
```c
typedef struct _rwlock_t {
    sem_t lock;        // binary semaphore (basic lock)
    sem_t writelock;   // allow ONE writer / MANY readers
    int   readers;     // #readers in critical section
} rwlock_t;

void rwlock_init(rwlock_t *rw) {
    rw->readers = 0;
    sem_init(&rw->lock, 0, 1);
    sem_init(&rw->writelock, 0, 1);
}

void rwlock_acquire_readlock(rwlock_t *rw) {
    sem_wait(&rw->lock);
    rw->readers++;
    if (rw->readers == 1)   // first reader gets writelock
        sem_wait(&rw->writelock);
    sem_post(&rw->lock);
}

void rwlock_release_readlock(rwlock_t *rw) {
    sem_wait(&rw->lock);
    rw->readers--;
    if (rw->readers == 0)   // last reader lets it go
        sem_post(&rw->writelock);
    sem_post(&rw->lock);
}

void rwlock_acquire_writelock(rwlock_t *rw) { sem_wait(&rw->writelock); }
void rwlock_release_writelock(rwlock_t *rw) { sem_post(&rw->writelock); }
```
- Many **readers** concurrently (e.g., lookups), **writers** exclusive (inserts).
- ❌ **Writer starvation** (readers keep coming); ❌ extra overhead → often **not faster** than a simple lock.

> 💡 **Simple and dumb can be better (Hill's Law)**: a simple spin lock is often the fastest choice.

## 6. The Dining Philosophers (Figs 31.14–31.16)
![OSTEP_CH31_dining_philosophers|650](Picture/OSTEP_CH31_dining_philosophers.png)
```c
// each philosopher:
while (1) {
    think();
    get_forks(p);
    eat();
    put_forks(p);
}

int left(int p)  { return p; }
int right(int p) { return (p + 1) % 5; }

// broken (Fig 31.15): everyone grabs left first → deadlock
void get_forks(int p) {
    sem_wait(&forks[left(p)]);
    sem_wait(&forks[right(p)]);
}
void put_forks(int p) {
    sem_post(&forks[left(p)]);
    sem_post(&forks[right(p)]);
}

// fixed (Fig 31.16): break the dependency
void get_forks(int p) {
    if (p == 4) {
        sem_wait(&forks[right(p)]);
        sem_wait(&forks[left(p)]);
    } else {
        sem_wait(&forks[left(p)]);
        sem_wait(&forks[right(p)]);
    }
}
```
- Goals: no **deadlock**, no **starvation**, high **concurrency**. Each fork = a semaphore initialized to 1.

## 7. Thread Throttling
- Limit how many threads run a section at once (e.g., a memory-hungry region, to avoid thrashing) → semaphore initialized to the **max count** = a simple form of **admission control**.

## 8. How to Implement Semaphores: Zemaphores (Fig 31.17)
```c
typedef struct __Zem_t {
    int value;
    pthread_cond_t  cond;
    pthread_mutex_t lock;
} Zem_t;

// only one thread can call this
void Zem_init(Zem_t *s, int value) {
    s->value = value;
    Cond_init(&s->cond);
    Mutex_init(&s->lock);
}

void Zem_wait(Zem_t *s) {
    Mutex_lock(&s->lock);
    while (s->value <= 0)
        Cond_wait(&s->cond, &s->lock);
    s->value--;
    Mutex_unlock(&s->lock);
}

void Zem_post(Zem_t *s) {
    Mutex_lock(&s->lock);
    s->value++;
    Cond_signal(&s->cond);
    Mutex_unlock(&s->lock);
}
```
- One lock + one CV + a value. The value **never goes below 0** (matches Linux; differs from Dijkstra's invariant).
- Building CVs out of semaphores is much harder.

> 💡 **Be careful with generalization**: a general primitive (semaphores) can do a lot, but specific tools (locks, CVs) are often clearer.
