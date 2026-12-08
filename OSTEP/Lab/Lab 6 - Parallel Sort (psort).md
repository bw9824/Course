# Lab 6 – Parallel Sort (`psort`)

> **Context.** OSTEP project `concurrency-sort`: sort a file of fixed-size **100-byte records** by their **4-byte integer key** as fast as possible, using threads, and `fsync()` the result. Built with `gcc -Wall -Werror -pthread -O` (the required flags). The repo ships **no tests**, so a generator and a checker were written (`gen.py`, `check.py`). Sources: `Lab/code/concurrency-sort/`.

---

## 1. The assignment (the "question")

### 1.1 Rules
| Item | Requirement |
|---|---|
| Usage | `./psort input output` |
| Record | 100 bytes. **Key = first 4 bytes** (an `int`) |
| Memory | One pass: all data fits in memory |
| Durability | Must call **`fsync()`** on the output before finishing |
| Hints | `get_nprocs()`, AlphaSort paper, `mmap()`, overlapping I/O with sorting |

---

## 2. Design (AlphaSort-style key-prefix sort)
| Phase | Threads | What |
|---|---|---|
| 1. Map input | — | `mmap` the input file (read-only) |
| 2. Build + sort | **T** (one per CPU) | Each thread fills its slice of an array of **(key, index) pairs** (8 bytes each, not 100) and **radix-sorts** it (LSD, 4 passes × 8 bits) |
| 3. Merge | 1 | T-way merge of the sorted slices (T is small) |
| 4. Write | **T** | `ftruncate` + `mmap` the output; each thread copies its range of records into place |
| 5. Persist | 1 | `msync(MS_SYNC)` + `fsync()` |

Why each choice:
- **Sort pointers, not records**: moving 8-byte pairs is ~12× less data than moving 100-byte records (AlphaSort's main idea). The full record is copied **once**, in phase 4.
- **Radix sort** instead of `qsort`: O(n), no comparison callbacks, and it is **stable**.
- **Signed keys**: XOR with `0x80000000` maps signed int order onto unsigned order, so negative keys sort first.
- **Parallel copy-out**: phase 4 is memory-bandwidth bound, and splitting it across threads uses every core's bandwidth.

### 2.1 Code
`code/concurrency-sort/psort.c`
```c
// psort.c - parallel sort of 100-byte records keyed by their first 4 bytes (int)
//   ./psort input output
//
// Design (AlphaSort-style "key-prefix sort"):
//   1. mmap the input; build a compact array of (key, record index) pairs
//      (8 bytes each) instead of moving 100-byte records around.
//   2. Split the pair array into T slices (T = number of CPUs); each thread
//      radix-sorts its slice (LSD, 4 passes of 8 bits, stable).
//   3. Merge the T sorted slices (a T-way merge on the small pairs).
//   4. Size the output file, mmap it, and let T threads copy the records into
//      place in parallel (each thread fills a contiguous range of the output).
//   5. msync + fsync the output, as the spec requires.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>

#define REC 100

typedef struct { uint32_t key; uint32_t idx; } pair_t;   // key is order-preserving unsigned

static const char *in_map;
static char *out_map;
static pair_t *pairs, *tmp, *merged;
static size_t nrec;
static int nthreads;

static void fail(const char *msg) { fprintf(stderr, "psort: %s\n", msg); exit(1); }

// signed int key -> unsigned with the same order (flip the sign bit)
static inline uint32_t sort_key(const char *rec) {
    int32_t k;
    memcpy(&k, rec, 4);
    return (uint32_t) k ^ 0x80000000u;
}

// stable LSD radix sort of a[0..n) using scratch b; result ends up in a
static void radix_sort(pair_t *a, pair_t *b, size_t n) {
    for (int shift = 0; shift < 32; shift += 8) {
        size_t count[257] = { 0 };
        for (size_t i = 0; i < n; i++) count[((a[i].key >> shift) & 0xff) + 1]++;
        for (int d = 0; d < 256; d++) count[d + 1] += count[d];
        for (size_t i = 0; i < n; i++) b[count[(a[i].key >> shift) & 0xff]++] = a[i];
        pair_t *t = a; a = b; b = t;            // 4 passes -> data ends back in 'a'
    }
}

typedef struct { size_t lo, hi; } range_t;

static void *build_and_sort(void *arg) {
    range_t *r = arg;
    for (size_t i = r->lo; i < r->hi; i++) {
        pairs[i].key = sort_key(in_map + i * REC);
        pairs[i].idx = (uint32_t) i;
    }
    radix_sort(pairs + r->lo, tmp + r->lo, r->hi - r->lo);
    return NULL;
}

static void *copy_out(void *arg) {
    range_t *r = arg;
    for (size_t i = r->lo; i < r->hi; i++)
        memcpy(out_map + i * REC, in_map + (size_t) merged[i].idx * REC, REC);
    return NULL;
}

// T-way merge of the sorted slices into 'merged' (T is small: #CPUs)
static void merge_slices(range_t *slices, int t) {
    size_t *pos = malloc(t * sizeof(size_t));
    for (int s = 0; s < t; s++) pos[s] = slices[s].lo;
    for (size_t out = 0; out < nrec; out++) {
        int best = -1;
        for (int s = 0; s < t; s++)
            if (pos[s] < slices[s].hi &&
                (best < 0 || pairs[pos[s]].key < pairs[pos[best]].key))
                best = s;
        merged[out] = pairs[pos[best]++];
    }
    free(pos);
}

int main(int argc, char *argv[]) {
    if (argc != 3) fail("usage: psort input output");

    int fin = open(argv[1], O_RDONLY);
    if (fin < 0) fail("cannot open input file");
    struct stat st;
    if (fstat(fin, &st) < 0) fail("fstat failed");
    if (st.st_size % REC != 0) fail("input size is not a multiple of 100 bytes");
    nrec = st.st_size / REC;

    int fout = open(argv[2], O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fout < 0) fail("cannot open output file");
    if (nrec == 0) { fsync(fout); close(fout); close(fin); return 0; }

    in_map = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fin, 0);
    if (in_map == MAP_FAILED) fail("mmap input failed");

    pairs  = malloc(nrec * sizeof(pair_t));
    tmp    = malloc(nrec * sizeof(pair_t));
    merged = malloc(nrec * sizeof(pair_t));
    if (!pairs || !tmp || !merged) fail("out of memory");

    nthreads = get_nprocs();
    if ((size_t) nthreads > nrec) nthreads = (int) nrec;
    pthread_t *tid = malloc(nthreads * sizeof(pthread_t));
    range_t *slices = malloc(nthreads * sizeof(range_t));
    for (int t = 0; t < nthreads; t++) {
        slices[t].lo = nrec * t / nthreads;
        slices[t].hi = nrec * (t + 1) / nthreads;
        pthread_create(&tid[t], NULL, build_and_sort, &slices[t]);
    }
    for (int t = 0; t < nthreads; t++) pthread_join(tid[t], NULL);

    merge_slices(slices, nthreads);

    if (ftruncate(fout, st.st_size) < 0) fail("ftruncate failed");
    out_map = mmap(NULL, st.st_size, PROT_READ | PROT_WRITE, MAP_SHARED, fout, 0);
    if (out_map == MAP_FAILED) fail("mmap output failed");
    for (int t = 0; t < nthreads; t++)
        pthread_create(&tid[t], NULL, copy_out, &slices[t]);   // same equal-size ranges
    for (int t = 0; t < nthreads; t++) pthread_join(tid[t], NULL);

    if (msync(out_map, st.st_size, MS_SYNC) < 0) fail("msync failed");
    if (fsync(fout) < 0) fail("fsync failed");
    munmap(out_map, st.st_size);
    munmap((void *) in_map, st.st_size);
    close(fout);
    close(fin);
    free(pairs); free(tmp); free(merged); free(tid); free(slices);
    return 0;
}
```

---

## 3. Verification and performance
`check.py` verifies that the output is **sorted by signed key** and is a **permutation** of the input (multiset of records equal):
```
n = 0, 1, 2, 7, 1000, 100000 random records   → OK … records sorted
duplicates + extremes (INT_MIN, INT_MAX, -1, 0) → OK 400 records sorted
missing input file                              → psort: cannot open input file (exit 1)
helgrind                                        → ERROR SUMMARY: 0 errors
5,000,000 records (500 MB, random)             → sorted True, 0.86 s (2 vCPUs, incl. fsync)
```

> 💡 Possible next step from the spec ("overlap writing with sorting"): start copying slice *i* of the merged output while the merge is still producing slice *i+1*. A parallel merge (split by key ranges / splitters) would remove the single-threaded phase 3.
