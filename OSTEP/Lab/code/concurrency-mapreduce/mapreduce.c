// mapreduce.c - a single-machine, multi-threaded MapReduce library
//
// Data structure: one bucket ("partition") per reducer. Each partition is a
// growable array of (key, value) pairs protected by its own mutex, so mappers
// emitting to different partitions never contend.
//
// Phases:
//   map    : num_mappers threads pull files from a shared queue (atomic counter,
//            so faster threads take more files). The queue is ordered
//            LONGEST file first, so a big file never starts last and becomes the
//            straggler (classic LPT scheduling).
//   sort   : each reducer sorts its own partition by key (qsort, then
//            ties by emit sequence so values keep their emit order per key).
//   reduce : reducer i walks partition i in key order and calls Reduce() once
//            per distinct key; get_next() hands out that key's values.
//   cleanup: the library frees every key/value copy it made.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <sys/stat.h>
#include "mapreduce.h"

typedef struct {
    char *key;
    char *value;
    unsigned long seq;           // emit order, to make the sort deterministic
} kv_t;

typedef struct {
    pthread_mutex_t lock;
    kv_t *items;
    size_t n, cap;
    size_t cursor;               // reduce phase: next item for get_next()
} partition_t;

static partition_t *parts;
static int nparts;
static Partitioner partition_fn;
static Mapper map_fn;
static Reducer reduce_fn;
static unsigned long emit_seq = 0;

static char **files;             // files ordered longest first
static int nfiles;
static int next_file = 0;        // shared work queue index

unsigned long MR_DefaultHashPartition(char *key, int num_partitions) {
    unsigned long hash = 5381;
    int c;
    while ((c = *key++) != '\0')
        hash = hash * 33 + c;
    return hash % num_partitions;
}

void MR_Emit(char *key, char *value) {
    unsigned long p = partition_fn(key, nparts);
    partition_t *pt = &parts[p];
    char *k = strdup(key), *v = strdup(value);     // the library owns copies
    if (k == NULL || v == NULL) { perror("strdup"); exit(1); }
    unsigned long seq = __atomic_fetch_add(&emit_seq, 1, __ATOMIC_RELAXED);

    pthread_mutex_lock(&pt->lock);
    if (pt->n == pt->cap) {
        pt->cap = pt->cap ? pt->cap * 2 : 1024;
        kv_t *grown = realloc(pt->items, pt->cap * sizeof(kv_t));
        if (grown == NULL) { perror("realloc"); exit(1); }
        pt->items = grown;
    }
    pt->items[pt->n++] = (kv_t) { k, v, seq };
    pthread_mutex_unlock(&pt->lock);
}

static void *mapper_thread(void *arg) {
    (void) arg;
    for (;;) {
        int i = __atomic_fetch_add(&next_file, 1, __ATOMIC_RELAXED);
        if (i >= nfiles) break;
        map_fn(files[i]);
    }
    return NULL;
}

static int cmp_kv(const void *a, const void *b) {
    const kv_t *x = a, *y = b;
    int c = strcmp(x->key, y->key);
    if (c != 0) return c;
    return (x->seq > y->seq) - (x->seq < y->seq);
}

// Getter: next value for 'key' in this partition, or NULL when exhausted
static char *get_next(char *key, int partition_number) {
    partition_t *pt = &parts[partition_number];
    if (pt->cursor < pt->n && strcmp(pt->items[pt->cursor].key, key) == 0)
        return pt->items[pt->cursor++].value;
    return NULL;
}

static void *reducer_thread(void *arg) {
    int p = (int) (long) arg;
    partition_t *pt = &parts[p];
    qsort(pt->items, pt->n, sizeof(kv_t), cmp_kv);       // sort phase (per partition)
    pt->cursor = 0;
    while (pt->cursor < pt->n) {
        char *key = pt->items[pt->cursor].key;
        size_t start = pt->cursor;
        reduce_fn(key, get_next, p);
        // if Reduce() didn't consume every value, skip the rest of this key
        if (pt->cursor == start) pt->cursor++;
        while (pt->cursor < pt->n && strcmp(pt->items[pt->cursor].key, key) == 0)
            pt->cursor++;
    }
    return NULL;
}

static int cmp_size_desc(const void *a, const void *b) {
    struct stat sa, sb;
    off_t za = stat(*(char * const *) a, &sa) == 0 ? sa.st_size : 0;
    off_t zb = stat(*(char * const *) b, &sb) == 0 ? sb.st_size : 0;
    return (zb > za) - (zb < za);
}

void MR_Run(int argc, char *argv[],
            Mapper map, int num_mappers,
            Reducer reduce, int num_reducers,
            Partitioner partition) {
    if (num_mappers < 1 || num_reducers < 1) return;
    map_fn = map;
    reduce_fn = reduce;
    partition_fn = partition ? partition : MR_DefaultHashPartition;
    nparts = num_reducers;

    parts = calloc(nparts, sizeof(partition_t));
    if (parts == NULL) { perror("calloc"); exit(1); }
    for (int i = 0; i < nparts; i++)
        pthread_mutex_init(&parts[i].lock, NULL);

    // work queue of input files, longest first
    nfiles = argc - 1;
    files = malloc(sizeof(char *) * (nfiles > 0 ? nfiles : 1));
    for (int i = 0; i < nfiles; i++) files[i] = argv[i + 1];
    qsort(files, nfiles, sizeof(char *), cmp_size_desc);
    next_file = 0;

    // map phase
    pthread_t *mt = malloc(sizeof(pthread_t) * num_mappers);
    for (int i = 0; i < num_mappers; i++) pthread_create(&mt[i], NULL, mapper_thread, NULL);
    for (int i = 0; i < num_mappers; i++) pthread_join(mt[i], NULL);

    // sort + reduce phase: reducer i owns partition i
    pthread_t *rt = malloc(sizeof(pthread_t) * num_reducers);
    for (long i = 0; i < num_reducers; i++) pthread_create(&rt[i], NULL, reducer_thread, (void *) i);
    for (int i = 0; i < num_reducers; i++) pthread_join(rt[i], NULL);

    // cleanup: free every copy the library made
    for (int i = 0; i < nparts; i++) {
        for (size_t j = 0; j < parts[i].n; j++) {
            free(parts[i].items[j].key);
            free(parts[i].items[j].value);
        }
        free(parts[i].items);
        pthread_mutex_destroy(&parts[i].lock);
    }
    free(parts);
    free(files);
    free(mt);
    free(rt);
}
