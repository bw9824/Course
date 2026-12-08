# Common Concurrency Problems

> Context: CH26–CH31 built the tools; this chapter studies the **bugs** people actually make with them. Crux: how to handle common concurrency bugs? Based on Lu et al. (ASPLOS '08), who studied **105** real bugs in four open-source applications.

## 1. What Types of Bugs Exist? (Fig 32.1)
![OSTEP_CH32_bug_counts|700](Picture/OSTEP_CH32_bug_counts.png)
| Application | What it does | Non-deadlock | Deadlock |
|---|---|---|---|
| MySQL | Database server | 14 | 9 |
| Apache | Web server | 13 | 4 |
| Mozilla | Web browser | 41 | 16 |
| OpenOffice | Office suite | 6 | 2 |
| **Total** | | **74** | **31** |

## 2. Non-Deadlock Bugs
### Atomicity-violation bugs (Fig 32.2)
- "The desired **serializability** among multiple memory accesses is violated" — a code region meant to be atomic isn't enforced as atomic.
```c
// MySQL
// Thread 1::
if (thd->proc_info) {
    fputs(thd->proc_info, ...);
}

// Thread 2::
thd->proc_info = NULL;
```
- T1 passes the check, is interrupted; T2 sets it to NULL; T1 calls `fputs` with NULL → crash.
- Fix (Fig 32.3): a lock (`proc_info_lock`) around **both** accesses.
```c
pthread_mutex_t proc_info_lock = PTHREAD_MUTEX_INITIALIZER;

// Thread 1::
pthread_mutex_lock(&proc_info_lock);
if (thd->proc_info) {
    fputs(thd->proc_info, ...);
}
pthread_mutex_unlock(&proc_info_lock);

// Thread 2::
pthread_mutex_lock(&proc_info_lock);
thd->proc_info = NULL;
pthread_mutex_unlock(&proc_info_lock);
```

### Order-violation bugs (Fig 32.4)
- "The desired **order** between two (groups of) memory accesses is flipped" — A should always run before B, but it isn't enforced.
```c
// Mozilla
// Thread 1::
void init() {
    mThread = PR_CreateThread(mMain, ...);
}

// Thread 2::
void mMain(...) {
    mState = mThread->State;   // assumes mThread is already set!
}
```
- Fix (Fig 32.5): enforce ordering with a **CV** + lock + state variable.
```c
pthread_mutex_t mtLock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  mtCond = PTHREAD_COND_INITIALIZER;
int mtInit = 0;

// Thread 1::
void init() {
    mThread = PR_CreateThread(mMain, ...);
    // signal that the thread has been created...
    pthread_mutex_lock(&mtLock);
    mtInit = 1;
    pthread_cond_signal(&mtCond);
    pthread_mutex_unlock(&mtLock);
}

// Thread 2::
void mMain(...) {
    // wait for the thread to be initialized...
    pthread_mutex_lock(&mtLock);
    while (mtInit == 0)
        pthread_cond_wait(&mtCond, &mtLock);
    pthread_mutex_unlock(&mtLock);
    mState = mThread->State;
}
```
- **97%** of the non-deadlock bugs were atomicity or order violations → worth looking for these patterns first.

## 3. Deadlock Bugs
```c
// Thread 1:            // Thread 2:
pthread_mutex_lock(L1); pthread_mutex_lock(L2);
pthread_mutex_lock(L2); pthread_mutex_lock(L1);
```
![OSTEP_CH32_deadlock_graph|600](Picture/OSTEP_CH32_deadlock_graph.png)
- T1 holds L1, waits for L2; T2 holds L2, waits for L1 → a **cycle** in the dependency graph (Fig 32.7) → both wait forever.

### Why do deadlocks occur?
- Large code bases → **complex dependencies** between components (e.g., virtual memory ↔ file system).
- **Encapsulation** hides locking: Java `Vector v1, v2; v1.AddAll(v2);` locks v1 then v2; another thread calling `v2.AddAll(v1)` → deadlock risk.

### Conditions for deadlock (all four must hold)
| Condition | Meaning |
|---|---|
| **Mutual exclusion** | Threads claim exclusive control of resources (e.g., a lock) |
| **Hold-and-wait** | Threads hold resources while waiting for more |
| **No preemption** | Resources can't be forcibly taken away |
| **Circular wait** | A circular chain of threads, each holding a resource the next one wants |
- Break **any one** → no deadlock.

## 4. Prevention
### Circular wait — lock ordering (most practical)
- **Total ordering**: always acquire L1 before L2.
- **Partial ordering**: real example — Linux memory-mapping code documents about 10 lock groups in order (e.g., `i_mutex` before `i_mmap_mutex`).
- **Lock address ordering** when a function takes two locks:
```c
if (m1 > m2) {   // grab in high-to-low address order
    pthread_mutex_lock(m1);
    pthread_mutex_lock(m2);
} else {
    pthread_mutex_lock(m2);
    pthread_mutex_lock(m1);
}
// Code assumes that m1 != m2 (not the same lock)
```

### Hold-and-wait — grab all locks at once
```c
pthread_mutex_lock(prevention);   // begin acquisition
pthread_mutex_lock(L1);
pthread_mutex_lock(L2);
...
pthread_mutex_unlock(prevention); // end
```
- ❌ Must know every lock needed up front (hurts encapsulation); ❌ reduces concurrency.

### No preemption — trylock and back off
```c
top:
    pthread_mutex_lock(L1);
    if (pthread_mutex_trylock(L2) != 0) {
        pthread_mutex_unlock(L1);
        goto top;
    }
```
- ❌ **Livelock**: both threads repeatedly retry and fail (no progress, but not blocked) → add a **random delay** before retrying.
- ❌ Must also release any other resources (memory, etc.) acquired in between.

### Mutual exclusion — lock-free / wait-free structures
```c
int CompareAndSwap(int *address, int expected, int new) {
    if (*address == expected) {
        *address = new;
        return 1;   // success
    }
    return 0;       // failure
}

void AtomicIncrement(int *value, int amount) {
    do {
        int old = *value;
    } while (CompareAndSwap(value, old, old + amount) == 0);
}

void insert(int value) {   // lock-free list insert
    node_t *n = malloc(sizeof(node_t));
    assert(n != NULL);
    n->value = value;
    do {
        n->next = head;
    } while (CompareAndSwap(&head, n->next, n) == 0);
}
```
- Uses hardware atomics instead of locks → no locks, no deadlock (but tricky for general structures).

## 5. Deadlock Avoidance via Scheduling
- If the scheduler knows which locks each thread may need, it can schedule threads so deadlock **can't** happen.
- Example: 2 CPUs; T1 and T2 both need L1 and L2 → never run T1 and T2 **at the same time** (run T3, T4 alongside instead).
- **Banker's algorithm** (Dijkstra) — similar idea. ❌ Needs full knowledge, limits concurrency → only in limited settings (e.g., embedded systems).

## 6. Detect and Recover
- Let deadlocks happen occasionally; a **detector** periodically builds the resource graph, finds **cycles**, and recovers (e.g., restarts).
- Common in **databases**.

> 💡 **Tom West's Law: not everything worth doing is worth doing well** — if a bad thing happens rarely and costs little (e.g., reboot), don't spend a fortune preventing it.

## 7. Summary
| Bug type | Typical fix |
|---|---|
| Atomicity violation | Lock around the related accesses |
| Order violation | Condition variable (or semaphore) to enforce order |
| Deadlock | Consistent **lock ordering**; or avoid locks (lock-free); or detect & recover |
