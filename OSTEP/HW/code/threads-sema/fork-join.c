#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include "common_threads.h"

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
