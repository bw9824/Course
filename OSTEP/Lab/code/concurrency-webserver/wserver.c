#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "request.h"
#include "io_helper.h"

char default_root[] = ".";

// [added] ---------------------------------------------------------------
// Master/worker thread pool with a bounded buffer of connections.
//   FIFO: the master only accept()s and enqueues the fd; a worker parses and
//         serves the oldest request.
//   SFF : the master also parses the request and stat()s the file
//         (request_prepare) so it knows the size; a worker always takes the
//         SMALLEST pending request.
// The buffer is a classic producer/consumer: master waits while it is full,
// workers wait while it is empty (two condition variables).
// ----------------------------------------------------------------------
enum { FIFO, SFF };

static request_t **buffer;        // pending requests (B slots)
static int nbuf;                  // capacity  (-b)
static int count = 0;             // number of pending requests
static int head = 0;              // FIFO: index of the oldest request
static int policy = FIFO;         // (-s)
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t not_full  = PTHREAD_COND_INITIALIZER;
static pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;

static void put(request_t *r) {
    pthread_mutex_lock(&lock);
    while (count == nbuf)                       // buffer full: master blocks
	pthread_cond_wait(&not_full, &lock);
    if (policy == FIFO) {
	buffer[(head + count) % nbuf] = r;
    } else {
	buffer[count] = r;                      // SFF: unordered, search on get
    }
    count++;
    pthread_cond_signal(&not_empty);
    pthread_mutex_unlock(&lock);
}

static request_t *get(void) {
    pthread_mutex_lock(&lock);
    while (count == 0)                          // buffer empty: worker blocks
	pthread_cond_wait(&not_empty, &lock);
    request_t *r;
    if (policy == FIFO) {
	r = buffer[head];
	head = (head + 1) % nbuf;
    } else {
	int best = 0;                           // smallest file first
	for (int i = 1; i < count; i++)
	    if (buffer[i]->size < buffer[best]->size)
		best = i;
	r = buffer[best];
	buffer[best] = buffer[count - 1];       // fill the hole with the last one
    }
    count--;
    pthread_cond_signal(&not_full);
    pthread_mutex_unlock(&lock);
    return r;
}

static void *worker(void *arg) {
    (void) arg;
    while (1) {
	request_t *r = get();
	if (policy == FIFO)
	    request_prepare(r->fd, r);          // FIFO: the worker parses the request
	request_serve(r);                       // (SFF: already parsed by the master)
	printf("served %s (%ld bytes)\n", r->uri, (long) r->size);
	fflush(stdout);
	close_or_die(r->fd);
	free(r);
    }
    return NULL;
}

//
// ./wserver [-d <basedir>] [-p <portnum>] 
// [added] [-t threads] [-b buffers] [-s FIFO|SFF]
// 
int main(int argc, char *argv[]) {
    int c;
    char *root_dir = default_root;
    int port = 10000;
    int threads = 1;                            // [added] defaults from the spec
    nbuf = 1;
    
    while ((c = getopt(argc, argv, "d:p:t:b:s:")) != -1)
	switch (c) {
	case 'd':
	    root_dir = optarg;
	    break;
	case 'p':
	    port = atoi(optarg);
	    break;
	case 't':                               // [added]
	    threads = atoi(optarg);
	    break;
	case 'b':                               // [added]
	    nbuf = atoi(optarg);
	    break;
	case 's':                               // [added]
	    if (strcmp(optarg, "FIFO") == 0) policy = FIFO;
	    else if (strcmp(optarg, "SFF") == 0) policy = SFF;
	    else { fprintf(stderr, "schedalg must be FIFO or SFF\n"); exit(1); }
	    break;
	default:
	    fprintf(stderr, "usage: wserver [-d basedir] [-p port] [-t threads] [-b buffers] [-s schedalg]\n");
	    exit(1);
	}
    if (threads < 1 || nbuf < 1) {              // [added] must be positive
	fprintf(stderr, "threads and buffers must be positive integers\n");
	exit(1);
    }

    // run out of this directory
    chdir_or_die(root_dir);

    // [added] create the buffer and the worker pool
    buffer = calloc(nbuf, sizeof(request_t *));
    if (buffer == NULL) { perror("calloc"); exit(1); }
    for (int i = 0; i < threads; i++) {
	pthread_t t;
	pthread_create(&t, NULL, worker, NULL);
	pthread_detach(t);
    }

    // now, get to work
    int listen_fd = open_listen_fd_or_die(port);
    while (1) {
	struct sockaddr_in client_addr;
	int client_len = sizeof(client_addr);
	int conn_fd = accept_or_die(listen_fd, (sockaddr_t *) &client_addr, (socklen_t *) &client_len);
	// [changed] instead of handling the request here, hand it to the pool
	request_t *r = malloc(sizeof(request_t));
	if (r == NULL) { perror("malloc"); exit(1); }
	r->fd = conn_fd;
	r->size = 0;
	if (policy == SFF)
	    request_prepare(conn_fd, r);        // master reads + stat()s for SFF
	put(r);
    }
    return 0;
}


    


 
