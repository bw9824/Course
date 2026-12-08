# Condition Variables

> Context: Locks (CH28) give mutual exclusion, but threads also need to **wait for a condition** — e.g., a parent waiting for its child to finish (`join`), or a consumer waiting for a non-empty buffer. Spinning on a shared variable wastes CPU (and can be wrong). Crux: how to wait for a condition? → the **condition variable (CV)**.

## 1. Definition and Routines
- A CV is an explicit **queue**: threads put themselves on it when some state isn't what they want; another thread **signals** when it changes the state.
```c
pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m);   // atomically release m and sleep; re-acquire m before returning
pthread_cond_signal(pthread_cond_t *c);                     // wake one sleeping thread (if any)
```
![OSTEP_CH30_cv_wait_signal|750](Picture/OSTEP_CH30_cv_wait_signal.png)

### Parent waiting for child (Fig 30.3)
| Attempt | Result |
|---|---|
| Fig 30.1 — no waiting | Parent can't wait for the child |
| Fig 30.2 — **spin** on a shared `done` flag | Works, but wastes CPU |
| Fig 30.3 — **CV + lock + state variable** | ✅ Correct |
```c
int done = 0;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  c = PTHREAD_COND_INITIALIZER;

void thr_exit() {
    Pthread_mutex_lock(&m);
    done = 1;
    Pthread_cond_signal(&c);
    Pthread_mutex_unlock(&m);
}

void *child(void *arg) {
    printf("child\n");
    thr_exit();
    return NULL;
}

void thr_join() {
    Pthread_mutex_lock(&m);
    while (done == 0)
        Pthread_cond_wait(&c, &m);
    Pthread_mutex_unlock(&m);
}

int main(int argc, char *argv[]) {
    printf("parent: begin\n");
    pthread_t p;
    Pthread_create(&p, NULL, child, NULL);
    thr_join();
    printf("parent: end\n");
    return 0;
}
```
| Broken variant | What goes wrong |
|---|---|
| **No state variable** `done` (Fig 30.4) | Child runs first and signals while nobody waits → parent then waits **forever** |
| **No lock** (Fig 30.5) | Parent checks `done == 0`, is interrupted; child sets `done = 1` and signals (no waiter); parent sleeps **forever** |

> 💡 **Always hold the lock while signaling** (and while waiting — `wait()` requires it). It's the simplest correct rule.

## 2. The Producer/Consumer (Bounded Buffer) Problem
- **Producers** put items in a buffer; **consumers** take them out (e.g., a multi-threaded web server's work queue; `grep foo file.txt | wc -l` uses a pipe as a bounded buffer).
```c
// Fig 30.6: single-slot buffer
int buffer;
int count = 0;   // initially, empty

void put(int value) {
    assert(count == 0);
    count = 1;
    buffer = value;
}

int get() {
    assert(count == 1);
    count = 0;
    return buffer;
}
```

### A broken solution: one CV + `if` (Fig 30.8)
```c
cond_t  cond;
mutex_t mutex;

void *producer(void *arg) {
    int i;
    for (i = 0; i < loops; i++) {
        Pthread_mutex_lock(&mutex);            // p1
        if (count == 1)                        // p2
            Pthread_cond_wait(&cond, &mutex);  // p3
        put(i);                                // p4
        Pthread_cond_signal(&cond);            // p5
        Pthread_mutex_unlock(&mutex);          // p6
    }
}

void *consumer(void *arg) {
    int i;
    for (i = 0; i < loops; i++) {
        Pthread_mutex_lock(&mutex);            // c1
        if (count == 0)                        // c2
            Pthread_cond_wait(&cond, &mutex);  // c3
        int tmp = get();                       // c4
        Pthread_cond_signal(&cond);            // c5
        Pthread_mutex_unlock(&mutex);          // c6
        printf("%d\n", tmp);
    }
}
```
- Fine with 1 producer + 1 consumer. With **two consumers** (Fig 30.9): Tc1 waits; producer fills and signals → Tc1 becomes **ready** (not running); **Tc2 sneaks in** and consumes; Tc1 runs, buffer empty → `get()` **assert fails**.
- **Mesa semantics**: a signal is only a **hint** that the state changed; no guarantee it still holds when the woken thread runs. (**Hoare semantics** — run the woken thread immediately — is stronger but rarely implemented.)

### Better, but still broken: `while`, not `if` (Fig 30.10)
- `while (count == 0) wait(...)` fixes the above: the woken thread **rechecks**.

> 💡 **Use while (not if) for conditions**: correct under Mesa semantics and with **spurious wakeups**.

- But with **one CV** (Fig 30.11): a consumer's signal may wake the **other consumer** instead of the producer → both consumers and the producer end up **asleep**.

### The single-buffer solution: two CVs (Fig 30.12)
```c
cond_t  empty, fill;
mutex_t mutex;

void *producer(void *arg) {
    int i;
    for (i = 0; i < loops; i++) {
        Pthread_mutex_lock(&mutex);
        while (count == 1)
            Pthread_cond_wait(&empty, &mutex);
        put(i);
        Pthread_cond_signal(&fill);
        Pthread_mutex_unlock(&mutex);
    }
}

void *consumer(void *arg) {
    int i;
    for (i = 0; i < loops; i++) {
        Pthread_mutex_lock(&mutex);
        while (count == 0)
            Pthread_cond_wait(&fill, &mutex);
        int tmp = get();
        Pthread_cond_signal(&empty);
        Pthread_mutex_unlock(&mutex);
        printf("%d\n", tmp);
    }
}
```
- Producers wait on **`empty`** and signal **`fill`**; consumers do the reverse → a consumer can never wake another consumer.

### The correct producer/consumer solution (Figs 30.13, 30.14)
![OSTEP_CH30_bounded_buffer|750](Picture/OSTEP_CH30_bounded_buffer.png)
```c
int buffer[MAX];
int fill_ptr = 0;
int use_ptr  = 0;
int count    = 0;

void put(int value) {
    buffer[fill_ptr] = value;
    fill_ptr = (fill_ptr + 1) % MAX;
    count++;
}

int get() {
    int tmp = buffer[use_ptr];
    use_ptr = (use_ptr + 1) % MAX;
    count--;
    return tmp;
}

// producer: while (count == MAX) wait(&empty, &mutex); put(i); signal(&fill);
// consumer: while (count == 0)   wait(&fill,  &mutex); get();  signal(&empty);
```
- Multiple slots → more concurrency, fewer context switches.

## 3. Covering Conditions (Fig 30.15)
```c
// how many bytes of the heap are free?
int bytesLeft = MAX_HEAP_SIZE;
cond_t  c;
mutex_t m;

void *allocate(int size) {
    Pthread_mutex_lock(&m);
    while (bytesLeft < size)
        Pthread_cond_wait(&c, &m);
    void *ptr = ...;   // get mem from heap
    bytesLeft -= size;
    Pthread_mutex_unlock(&m);
    return ptr;
}

void free(void *ptr, int size) {
    Pthread_mutex_lock(&m);
    bytesLeft += size;
    Pthread_cond_signal(&c);   // whom to signal??
    Pthread_mutex_unlock(&m);
}
```
- Ta waits for 100 bytes, Tb for 10; `free(50)` signals Ta (still can't proceed) and Tb stays asleep.
- Fix: **`pthread_cond_broadcast()`** — wake **all** waiters; each rechecks; those that can't proceed sleep again.
- **Covering condition** (Lampson & Redell): conservatively covers every case that needs a wakeup. Cost: unnecessary wakeups (**thundering herd**).

> 💡 If your program only works with broadcast instead of signal, it probably has a bug — except true covering-condition cases like the allocator.

## 4. Summary
| Rule | Why |
|---|---|
| Keep a **state variable** | Wait/signal are only meaningful together with state |
| **Hold the lock** when waiting/signaling | Avoid races between checking state and sleeping |
| Use **`while`**, not `if` | Mesa semantics, spurious wakeups |
| Separate CVs for different conditions | Wake the right kind of thread |
| Use **broadcast** only when you can't tell who to wake | Covering condition |
