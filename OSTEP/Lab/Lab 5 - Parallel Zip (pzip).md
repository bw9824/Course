# Lab 5 – Parallel Zip (`pzip`)

> **Context.** OSTEP project `concurrency-pzip`: a multi-threaded version of `wzip` (Lab 1). The output must be **byte-identical** to `wzip`; only the speed may differ. Topics: pthreads, work partitioning, condition variables, `mmap()`. Built with `gcc -Wall -Werror -O2 -pthread`. The repo ships **no tests**, so correctness was checked by comparing against `wzip` on edge cases, and races with helgrind. Source: `Lab/code/concurrency-pzip/pzip.c`.

---

## 1. The assignment (the "question")

### 1.1 Rules
| Item | Requirement |
|---|---|
| Usage | `./pzip file [file …] > out.z` (same CLI and errors as `wzip`) |
| Output | 4-byte count + 1 char per run; runs continue **across files** |
| Threads | One per CPU (`get_nprocs()`) |
| Goals in the spec | How to split the work; balance fast vs slow threads; efficient inner loop; efficient file access (`mmap`) |

---

## 2. Design

![OSTEP_LAB_pzip|800](../Picture/OSTEP_LAB_pzip.png)

### 2.1 Decisions
| Question | Choice | Why |
|---|---|---|
| File access | `mmap` each file + `MADV_SEQUENTIAL` | No `read()` copies; the kernel prefetches |
| Unit of work | **1 MB chunks** (never spanning files) | Many more chunks than threads → good balance, small per-chunk overhead |
| Assignment | Shared counter `next_chunk`, taken with `__atomic_fetch_add` | **Dynamic**: a fast thread simply takes more chunks (the "slow thread" issue in the spec) |
| Output order | Main thread waits for chunk *i* (per-chunk `done` flag + condvar), then writes it | Output order = chunk order, independent of which thread ran it |
| Boundary runs | Keep a pending (count, char). If the next chunk's first run has the same char, **add** to it | A run like `xxxx` split across two chunks or two files is written once, exactly as `wzip` does |
| Inner loop | Pointer scan `while (q < end && *q == c) q++` | Tight loop the compiler optimises well |
| Output | 64 KB user buffer + `fwrite` | Avoids 2 small writes per run |

### 2.2 Code
`code/concurrency-pzip/pzip.c`
```c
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
```

---

## 3. Verification and performance
Correctness: `cmp` against `wzip` on every case:
```
same: t/small                         (short runs)
same: t/empty                         (empty file)
same: t/big                           (30 MB, random runs ≤ 50)
same: t/runs                          (one 3 MB run spanning 4 chunks)
same: t/a t/b                         ("zzz" + "zzzq": run crosses a FILE boundary)
same: t/big t/runs t/a t/b t/small
same: t/a t/empty t/b                 (empty file between two runs)
helgrind: ERROR SUMMARY: 0 errors
```
Speed on a 100 MB file (2 vCPUs):

| Program | Time |
|---|---|
| wzip (`fgetc`, 1 thread) | 1.96–2.04 s |
| **pzip** (`mmap`, 2 threads) | **0.57–0.58 s** (~3.5×) |
- The speed-up is more than 2× on 2 CPUs: part of it comes from **mmap + a tight loop** instead of `fgetc`, and part from parallelism. A real lesson from the spec: per-thread efficiency matters as much as the thread count.

> ⚠️ Worst-case memory: a chunk with no repeats yields 1 run per byte (8 bytes per run in memory). Bounded because chunks are freed right after they are written.
