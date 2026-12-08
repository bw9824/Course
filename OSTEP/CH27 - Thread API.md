# Interlude: Thread API

> Context: CH26 showed why threads need synchronization. This interlude covers the **POSIX threads (pthreads)** API: create, join, locks, condition variables. Crux: how to create and control threads?

![OSTEP_CH27_create_join|650](Picture/OSTEP_CH27_create_join.png)

## 1. Thread Creation (Fig 27.1)
```c
#include <pthread.h>
int pthread_create(pthread_t           *thread,
                   const pthread_attr_t *attr,
                   void                *(*start_routine)(void*),
                   void                *arg);
```
| Argument | Meaning |
|---|---|
| `thread` | Handle used to refer to the thread |
| `attr` | Stack size, scheduling priority... `NULL` = defaults (init with `pthread_attr_init()`) |
| `start_routine` | **Function pointer**: takes one `void *`, returns `void *` → any argument / return type |
| `arg` | Argument passed to `start_routine` |
```c
typedef struct {
    int a;
    int b;
} myarg_t;

void *mythread(void *arg) {
    myarg_t *args = (myarg_t *) arg;
    printf("%d %d\n", args->a, args->b);
    return NULL;
}

int main(int argc, char *argv[]) {
    pthread_t p;
    myarg_t args = { 10, 20 };
    int rc = pthread_create(&p, NULL, mythread, &args);
    ...
}
```

## 2. Thread Completion (Fig 27.2)
```c
int pthread_join(pthread_t thread, void **value_ptr);
```
```c
typedef struct { int a; int b; } myarg_t;
typedef struct { int x; int y; } myret_t;

void *mythread(void *arg) {
    myret_t *rvals = Malloc(sizeof(myret_t));   // heap — NOT the thread's stack
    rvals->x = 1;
    rvals->y = 2;
    return (void *) rvals;
}

int main(int argc, char *argv[]) {
    pthread_t p;
    myret_t *rvals;
    myarg_t args = { 10, 20 };
    Pthread_create(&p, NULL, mythread, &args);
    Pthread_join(p, (void **) &rvals);
    printf("returned %d %d\n", rvals->x, rvals->y);
    free(rvals);
    return 0;
}
```
> ⚠️ **Never return a pointer to something on the thread's stack** — the stack is gone once the thread returns.

- Simple values (Fig 27.3): pass/return a single `long long int` by casting, no `malloc` needed.
- Create-then-join immediately = a procedure call; useful in parallel programs that fork workers and wait. Not every program joins: a web server's worker threads may run forever.

## 3. Locks
```c
int pthread_mutex_lock(pthread_mutex_t *mutex);
int pthread_mutex_unlock(pthread_mutex_t *mutex);
```
```c
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;   // static init
// or: int rc = pthread_mutex_init(&lock, NULL); assert(rc == 0);

pthread_mutex_lock(&lock);
x = x + 1;          // or whatever your critical section is
pthread_mutex_unlock(&lock);
```
- Lock free → acquire and enter. Lock held → wait until it's released.
- Must **initialize**, and **check return codes**. A wrapper keeps code clean (Fig 27.4):
```c
// Keeps code clean; only use if exit() OK upon failure
void Pthread_mutex_lock(pthread_mutex_t *mutex) {
    int rc = pthread_mutex_lock(mutex);
    assert(rc == 0);
}
```
| Other call | Meaning |
|---|---|
| `pthread_mutex_trylock()` | Fails immediately if the lock is held |
| `pthread_mutex_timedlock(mutex, abs_timeout)` | Gives up after a timeout |
| `pthread_mutex_destroy()` | Clean up when done |

## 4. Condition Variables
```c
int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex);
int pthread_cond_signal(pthread_cond_t *cond);
```
```c
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  cond = PTHREAD_COND_INITIALIZER;

// waiting thread
Pthread_mutex_lock(&lock);
while (ready == 0)
    Pthread_cond_wait(&cond, &lock);   // releases lock while asleep; re-acquires before returning
Pthread_mutex_unlock(&lock);

// signaling thread
Pthread_mutex_lock(&lock);
ready = 1;
Pthread_cond_signal(&cond);
Pthread_mutex_unlock(&lock);
```
- **Hold the lock** when changing the shared state and when signaling.
- Use **`while`**, not `if`: some implementations allow **spurious wakeups** → always recheck the condition.

> ⚠️ Don't replace a CV with a spinning flag (`while (ready == 0) ;`): wastes CPU and is error-prone (one study: about half of such ad-hoc synchronization was buggy).

## 5. Compiling and Running
```
prompt> gcc -o main main.c -Wall -pthread
```
- Include `pthread.h`, link with `-pthread`.

## 6. Thread API Guidelines
| Guideline | Why |
|---|---|
| **Keep it simple** | Tricky thread interactions → bugs |
| **Minimize thread interactions** | Each interaction must be reasoned about |
| **Initialize locks and condition variables** | Uninitialized → sometimes works, sometimes fails strangely |
| **Check your return codes** | Failures otherwise go unnoticed |
| **Be careful passing arguments / returning values** | Never pass/return pointers to stack variables |
| **Each thread has its own stack** | Locals are private; share via heap or globals |
| **Always use condition variables to signal between threads** | Not simple flags |
| **Use the manual pages** | Linux `man` pages are very informative |
