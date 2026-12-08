# Lock-based Concurrent Data Structures

> Context: CH28 built locks; now use them. Adding locks to a data structure makes it **thread safe**. Crux: how to add locks so the structure is **correct** and **performs well** (scales with more threads)? Rule: start with one big lock; refine only if performance is a problem. (Tests: iMac, four 2.7 GHz Intel i5 CPUs.)

## 1. Concurrent Counters
### Simple but not scalable (Figs 29.1, 29.2)
```c
typedef struct __counter_t {
    int             value;
    pthread_mutex_t lock;
} counter_t;

void init(counter_t *c) { c->value = 0; Pthread_mutex_init(&c->lock, NULL); }
void increment(counter_t *c) {
    Pthread_mutex_lock(&c->lock);
    c->value++;
    Pthread_mutex_unlock(&c->lock);
}
void decrement(counter_t *c) { /* same, c->value-- */ }
int get(counter_t *c) {
    Pthread_mutex_lock(&c->lock);
    int rc = c->value;
    Pthread_mutex_unlock(&c->lock);
    return rc;
}
```
- Correct, but (Fig 29.5): 1 thread × 1M increments ≈ **0.03 s**; 2 threads × 1M each → **over 5 s**. Terrible scaling.
- **Perfect scaling**: N threads on N CPUs finish N× the work in the same time as one thread.

### Scalable counting: the approximate (sloppy) counter (Fig 29.4)
![OSTEP_CH29_approx_counter|700](Picture/OSTEP_CH29_approx_counter.png)
- One **local counter per CPU** (each with its own lock) + one **global counter** (with its lock).
- A thread increments its CPU's local counter (no contention across CPUs). When the local count reaches threshold **S**, add it to the global counter (grab global lock) and reset the local to 0.
```c
typedef struct __counter_t {
    int             global;            // global count
    pthread_mutex_t glock;             // global lock
    int             local[NUMCPUS];    // per-CPU count
    pthread_mutex_t llock[NUMCPUS];    // ... and locks
    int             threshold;         // update frequency
} counter_t;

// update: usually, just grab local lock and update local amount;
// once local count has risen by 'threshold', grab global lock and transfer local values to it
void update(counter_t *c, int threadID, int amt) {
    int cpu = threadID % NUMCPUS;
    pthread_mutex_lock(&c->llock[cpu]);
    c->local[cpu] += amt;
    if (c->local[cpu] >= c->threshold) {   // transfer to global (assumes amt > 0)
        pthread_mutex_lock(&c->glock);
        c->global += c->local[cpu];
        pthread_mutex_unlock(&c->glock);
        c->local[cpu] = 0;
    }
    pthread_mutex_unlock(&c->llock[cpu]);
}

// get: just return global amount (approximate)
int get(counter_t *c) {
    pthread_mutex_lock(&c->glock);
    int val = c->global;
    pthread_mutex_unlock(&c->glock);
    return val;   // only approximate!
}
```
Trace with S = 5 (Fig 29.3):
| Time | L1 | L2 | L3 | L4 | G |
|---|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 | 0 |
| 1 | 0 | 0 | 1 | 1 | 0 |
| 2 | 1 | 0 | 2 | 1 | 0 |
| 3 | 2 | 0 | 3 | 1 | 0 |
| 4 | 3 | 0 | 3 | 2 | 0 |
| 5 | 4 | 1 | 3 | 3 | 0 |
| 6 | 5 → 0 | 1 | 3 | 4 | 5 (from L1) |
| 7 | 0 | 2 | 4 | 5 → 0 | 10 (from L4) |
- **S trade-off** (Fig 29.6, 4 threads × 1M): small S → accurate but slow; large S → scales well but the global value lags (by up to CPUs × S). **S = 1024**: about as fast as a single thread.

## 2. Concurrent Linked Lists
```c
// basic node structure
typedef struct __node_t {
    int              key;
    struct __node_t *next;
} node_t;

// basic list structure (one used per list)
typedef struct __list_t {
    node_t          *head;
    pthread_mutex_t  lock;
} list_t;

void List_Init(list_t *L) {
    L->head = NULL;
    pthread_mutex_init(&L->lock, NULL);
}

void List_Insert(list_t *L, int key) {
    // synchronization not needed
    node_t *new = malloc(sizeof(node_t));
    if (new == NULL) {
        perror("malloc");
        return;
    }
    new->key = key;
    // just lock critical section
    pthread_mutex_lock(&L->lock);
    new->next = L->head;
    L->head   = new;
    pthread_mutex_unlock(&L->lock);
}

int List_Lookup(list_t *L, int key) {
    int rv = -1;
    pthread_mutex_lock(&L->lock);
    node_t *curr = L->head;
    while (curr) {
        if (curr->key == key) {
            rv = 0;
            break;
        }
        curr = curr->next;
    }
    pthread_mutex_unlock(&L->lock);
    return rv;   // now both success and failure
}
```
- Fig 29.7 → 29.8 rewrite: `malloc` **outside** the lock (it's thread-safe itself), and lookup has a **single exit path** → no forgotten-unlock bug on the error path.

> ⚠️ **Be wary of locks and control flow**: returns/errors in the middle of a function can skip the unlock. Error-path bugs were nearly **40%** of the bugs found in Linux patches (cited study).

### Scaling linked lists: hand-over-hand locking (lock coupling)
- A lock **per node**; acquire the next node's lock before releasing the current one.
- Allows concurrency in theory, but acquiring/releasing a lock per node is costly → usually **slower** than one big lock.

> 💡 **More concurrency isn't necessarily faster**: if the scheme adds a lot of overhead (many lock ops), it can lose to a simple one.

## 3. Concurrent Queues (Michael & Scott, Fig 29.9)
![OSTEP_CH29_queue_hash|750](Picture/OSTEP_CH29_queue_hash.png)
```c
typedef struct __node_t {
    int              value;
    struct __node_t *next;
} node_t;

typedef struct __queue_t {
    node_t          *head;
    node_t          *tail;
    pthread_mutex_t  head_lock, tail_lock;
} queue_t;

void Queue_Init(queue_t *q) {
    node_t *tmp = malloc(sizeof(node_t));   // dummy node
    tmp->next = NULL;
    q->head = q->tail = tmp;
    pthread_mutex_init(&q->head_lock, NULL);
    pthread_mutex_init(&q->tail_lock, NULL);
}

void Queue_Enqueue(queue_t *q, int value) {
    node_t *tmp = malloc(sizeof(node_t));
    assert(tmp != NULL);
    tmp->value = value;
    tmp->next  = NULL;

    pthread_mutex_lock(&q->tail_lock);
    q->tail->next = tmp;
    q->tail       = tmp;
    pthread_mutex_unlock(&q->tail_lock);
}

int Queue_Dequeue(queue_t *q, int *value) {
    pthread_mutex_lock(&q->head_lock);
    node_t *tmp      = q->head;
    node_t *new_head = tmp->next;
    if (new_head == NULL) {
        pthread_mutex_unlock(&q->head_lock);
        return -1;   // queue was empty
    }
    *value  = new_head->value;
    q->head = new_head;
    pthread_mutex_unlock(&q->head_lock);
    free(tmp);
    return 0;
}
```
- **Head lock** for dequeue, **tail lock** for enqueue → enqueue and dequeue run **concurrently**. The **dummy node** separates head and tail operations.
- A **bounded** queue (wait when full/empty) needs condition variables (CH30).

## 4. Concurrent Hash Table (Fig 29.10)
```c
#define BUCKETS (101)

typedef struct __hash_t {
    list_t lists[BUCKETS];
} hash_t;

void Hash_Init(hash_t *H) {
    int i;
    for (i = 0; i < BUCKETS; i++)
        List_Init(&H->lists[i]);
}

void Hash_Insert(hash_t *H, int key) {
    List_Insert(&H->lists[key % BUCKETS], key);   // List_Insert from Fig 29.8 returns void
}

int Hash_Lookup(hash_t *H, int key) {
    return List_Lookup(&H->lists[key % BUCKETS], key);
}
```
- **One lock per bucket** (each bucket is a concurrent list) → scales **excellently** vs a single-lock list (Fig 29.11, up to 40K inserts by 4 threads).

## 5. Summary
- Watch lock acquire/release around **control-flow changes**.
- More concurrency ≠ more performance.
- Fix performance only when it's a real problem.

> 💡 **Avoid premature optimization (Knuth's Law)**: start with one big lock; many OSes did — Linux's and BSD's **big kernel lock (BKL)** — then moved to finer-grained locks once multicore made it a bottleneck. (Sun instead built Solaris to be concurrent from the start.)

> 💡 Related idea: **monitors** (Appendix) — the lock is acquired/released automatically when entering/leaving an object's methods.
