#include <stdio.h>
#include "common_threads.h"

int balance = 0;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

void* worker(void* arg) {
#if LOCK_WORKER
    Pthread_mutex_lock(&m);
#endif
    balance++;
#if LOCK_WORKER
    Pthread_mutex_unlock(&m);
#endif
    return NULL;
}

int main(int argc, char *argv[]) {
    pthread_t p;
    Pthread_create(&p, NULL, worker, NULL);
#if !REMOVE_MAIN
#if LOCK_MAIN
    Pthread_mutex_lock(&m);
#endif
    balance++;
#if LOCK_MAIN
    Pthread_mutex_unlock(&m);
#endif
#endif
    Pthread_join(p, NULL);
    return 0;
}
