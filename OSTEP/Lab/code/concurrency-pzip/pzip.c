// pzip.c - parallel run-length encoder; output is byte-identical to wzip.
//
// Design:
//   1. mmap() every input file (no copying; the page cache serves the data).
//   2. Cut the files into fixed-size chunks (CHUNK bytes; a chunk never spans files).
//   3. Worker threads grab chunk indices from a shared atomic counter (dynamic
//      load balancing: a fast thread simply takes more chunks) and RLE-encode
//      each chunk into its own private run array.
//   4. The main thread waits for chunks IN ORDER (per-chunk done flag + condvar)
//      and writes them out, merging the last run of the previous chunk with the
//      first run of the next one when they hold the same byte (runs may span
//      chunk AND file boundaries, exactly like wzip).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>

#define CHUNK (1 << 20)          // 1 MB of input per work item

typedef struct { int count; char c; } run_t;

typedef struct {
    const char *data;            // start of this chunk in the mapped file
    size_t len;
    run_t *runs;                 // encoded output (filled by a worker)
    size_t nruns;
    int done;                    // set (under lock) when the worker finished
} chunk_t;

static chunk_t *chunks;
static size_t nchunks;
static size_t next_chunk = 0;    // work queue head (atomic fetch-and-add)
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t chunk_done = PTHREAD_COND_INITIALIZER;

static void encode(chunk_t *ch) {
    // worst case: every byte is its own run
    run_t *out = malloc(ch->len * sizeof(run_t));
    if (out == NULL) { perror("malloc"); exit(1); }
    size_t n = 0;
    const char *p = ch->data, *end = ch->data + ch->len;
    while (p < end) {
        char c = *p;
        const char *q = p + 1;
        while (q < end && *q == c) q++;          // tight inner loop
        out[n].count = (int) (q - p);
        out[n].c = c;
        n++;
        p = q;
    }
    ch->runs = out;
    ch->nruns = n;
}

static void *worker(void *arg) {
    (void) arg;
    for (;;) {
        size_t i = __atomic_fetch_add(&next_chunk, 1, __ATOMIC_RELAXED);
        if (i >= nchunks) break;
        encode(&chunks[i]);
        pthread_mutex_lock(&lock);
        chunks[i].done = 1;
        pthread_cond_broadcast(&chunk_done);
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

// buffered writer for (int count, char) records
static char obuf[1 << 16];
static size_t olen = 0;
static void emit(int count, char c) {
    if (olen + 5 > sizeof(obuf)) { fwrite(obuf, 1, olen, stdout); olen = 0; }
    memcpy(obuf + olen, &count, 4);
    obuf[olen + 4] = c;
    olen += 5;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("pzip: file1 [file2 ...]\n");
        exit(1);
    }

    // map every file and build the chunk list
    size_t cap = 64;
    chunks = calloc(cap, sizeof(chunk_t));
    for (int f = 1; f < argc; f++) {
        int fd = open(argv[f], O_RDONLY);
        if (fd < 0) { printf("pzip: cannot open file\n"); exit(1); }
        struct stat st;
        if (fstat(fd, &st) < 0) { perror("fstat"); exit(1); }
        if (st.st_size == 0) { close(fd); continue; }   // empty file adds nothing
        char *map = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (map == MAP_FAILED) { perror("mmap"); exit(1); }
        madvise(map, st.st_size, MADV_SEQUENTIAL);
        close(fd);
        for (off_t off = 0; off < st.st_size; off += CHUNK) {
            if (nchunks == cap) {
                cap *= 2;
                chunks = realloc(chunks, cap * sizeof(chunk_t));
                if (chunks == NULL) { perror("realloc"); exit(1); }
            }
            size_t len = (st.st_size - off < CHUNK) ? (size_t) (st.st_size - off) : CHUNK;
            chunks[nchunks++] = (chunk_t) { map + off, len, NULL, 0, 0 };
        }
    }

    // one thread per CPU, but never more threads than chunks
    int nthreads = get_nprocs();
    if ((size_t) nthreads > nchunks) nthreads = (int) nchunks;
    pthread_t *tids = malloc(sizeof(pthread_t) * (nthreads > 0 ? nthreads : 1));
    for (int t = 0; t < nthreads; t++)
        pthread_create(&tids[t], NULL, worker, NULL);

    // stitch results in order, merging runs across chunk boundaries
    int pend_count = 0;
    char pend_c = 0;
    for (size_t i = 0; i < nchunks; i++) {
        pthread_mutex_lock(&lock);
        while (!chunks[i].done)
            pthread_cond_wait(&chunk_done, &lock);
        pthread_mutex_unlock(&lock);

        chunk_t *ch = &chunks[i];
        for (size_t r = 0; r < ch->nruns; r++) {
            if (pend_count > 0 && ch->runs[r].c == pend_c) {
                pend_count += ch->runs[r].count;      // run continues across boundary
            } else {
                if (pend_count > 0) emit(pend_count, pend_c);
                pend_count = ch->runs[r].count;
                pend_c = ch->runs[r].c;
            }
        }
        free(ch->runs);
    }
    if (pend_count > 0) emit(pend_count, pend_c);
    fwrite(obuf, 1, olen, stdout);

    for (int t = 0; t < nthreads; t++)
        pthread_join(tids[t], NULL);
    free(tids);
    free(chunks);
    return 0;
}
