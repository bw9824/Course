#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include "common_threads.h"

//
// Here, you have to write (almost) ALL the code. Oh no!
// How can you show that a thread does not starve
// when attempting to acquire this mutex you build?
//

// Morris's algorithm (from "The Little Book of Semaphores"):
// threads pass through two "rooms". A batch of waiters is gathered in room 1,
// the door is closed, and then everyone in the batch gets the mutex (room 2)
// before any newcomer can enter. So a waiting thread is overtaken at most once.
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

// ---- test: N threads hammer the mutex; record how many other acquisitions
//      happen while each thread waits (= how many times it is overtaken) ----
#define NTHREADS 8
#define LOOPS    20000

ns_mutex_t m;
long counter = 0;                   // protected by m
long acquisitions = 0;              // global order number of each acquisition
long max_overtaken[NTHREADS];

void *worker(void *arg) {
    long id = (long) arg;
    for (int i = 0; i < LOOPS; i++) {
        long start = __atomic_load_n(&acquisitions, __ATOMIC_SEQ_CST);
        ns_mutex_acquire(&m);
        long waited = acquisitions - start;     // acquisitions by others while we waited
        if (waited > max_overtaken[id]) max_overtaken[id] = waited;
        acquisitions++;
        counter++;
        ns_mutex_release(&m);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    printf("parent: begin\n");
    pthread_t p[NTHREADS];
    ns_mutex_init(&m);
    for (long i = 0; i < NTHREADS; i++)
        Pthread_create(&p[i], NULL, worker, (void *) i);
    for (int i = 0; i < NTHREADS; i++)
        Pthread_join(p[i], NULL);
    printf("counter = %ld (expected %d)\n", counter, NTHREADS * LOOPS);
    for (int i = 0; i < NTHREADS; i++)
        printf("thread %d: max acquisitions by others while waiting = %ld\n", i, max_overtaken[i]);
    printf("parent: end\n");
    return 0;
}
