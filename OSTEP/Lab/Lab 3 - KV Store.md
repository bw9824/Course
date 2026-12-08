# Lab 3 – A Persistent Key-Value Store (`kv`)

> **Context.** OSTEP project `initial-kv`: a command-line key-value store that **persists** across runs in `database.txt`. It practises parsing (`strsep`), dynamic data structures, and file I/O. Built with `gcc -Wall -Werror -O2`; **passes the 3 official tests**, extra hand tests, and valgrind (no leaks). Source: `Lab/code/initial-kv/kv.c`.

---

## 1. The assignment (the "question")

### 1.1 Commands (any number, any order, on one command line)
| Command | Effect | Output |
|---|---|---|
| `p,key,value` | Put (insert or overwrite) | — |
| `g,key` | Get | `key,value` or `K not found` |
| `d,key` | Delete | — or `K not found` |
| `c` | Clear everything | — |
| `a` | Print all pairs (any order) | one `key,value` per line |
| anything else | — | `bad command`, then **continue** with the next argument |
- Keys are integers; values are strings without commas.

### 1.2 Tests
| # | Run | Result |
|---|---|---|
| 1 | `./kv` (no args) | passed |
| 2 | `./kv p,1,1; ./kv g,1` (**persistence across processes**) | passed |
| 3 | `./kv g,1234567` → `1234567 not found` | passed |

---

## 2. Design

### 2.1 Data structure
An in-memory **hash table** (1024 buckets, chained) maps `int key → char *value`. Operations are O(1) on average, which beats a linked list once the database gets large.

### 2.2 Persistence
| Step | How |
|---|---|
| Start | `load()`: read `database.txt` line by line (`getline`), split at the first comma, `put()` each pair |
| Exit | `save()`: only if something changed (**dirty flag**). Write all pairs to `database.txt.tmp`, then `rename()` over `database.txt` |
- `rename()` is **atomic**: a crash in the middle of saving leaves either the old or the new database, never a half-written one (the same idea as the journaling chapter).

### 2.3 Parsing
`strsep(&rest, ",")` splits each argument. A command is "bad" when it has a wrong field count or the key isn't a pure integer (`strtol` with an end check).

---

## 3. Code
`code/initial-kv/kv.c`
```c
// kv.c - a tiny persistent key-value store
//   ./kv p,key,value  g,key  d,key  c  a   (any number, any order)
// The database is loaded from database.txt into a hash table at start-up and
// written back (atomically: temp file + rename) before exit, only if changed.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define DB_FILE  "database.txt"
#define DB_TMP   "database.txt.tmp"
#define NBUCKETS 1024

typedef struct entry {
    int key;
    char *value;
    struct entry *next;          // chaining within a bucket
} entry_t;

static entry_t *table[NBUCKETS];
static int dirty = 0;            // only rewrite the file if something changed

static void fatal(const char *what) {
    fprintf(stderr, "kv: %s: %s\n", what, strerror(errno));
    exit(1);
}

static unsigned bucket(int key) { return ((unsigned) key * 2654435761u) % NBUCKETS; }

static entry_t *lookup(int key) {
    for (entry_t *e = table[bucket(key)]; e; e = e->next)
        if (e->key == key) return e;
    return NULL;
}

static void put(int key, const char *value) {
    entry_t *e = lookup(key);
    char *v = strdup(value);
    if (!v) fatal("strdup");
    if (e) {                     // overwrite existing key
        free(e->value);
        e->value = v;
    } else {
        e = malloc(sizeof(*e));
        if (!e) fatal("malloc");
        e->key = key;
        e->value = v;
        e->next = table[bucket(key)];
        table[bucket(key)] = e;
    }
    dirty = 1;
}

static int del(int key) {
    entry_t **pp = &table[bucket(key)];
    for (; *pp; pp = &(*pp)->next)
        if ((*pp)->key == key) {
            entry_t *e = *pp;
            *pp = e->next;
            free(e->value);
            free(e);
            dirty = 1;
            return 0;
        }
    return -1;
}

static void clear(void) {
    for (int b = 0; b < NBUCKETS; b++) {
        while (table[b]) {
            entry_t *e = table[b];
            table[b] = e->next;
            free(e->value);
            free(e);
        }
    }
    dirty = 1;
}

static void load(void) {
    FILE *fp = fopen(DB_FILE, "r");
    if (!fp) {
        if (errno == ENOENT) return;   // first run: empty database
        fatal("open " DB_FILE);
    }
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    while ((n = getline(&line, &cap, fp)) != -1) {
        if (n > 0 && line[n - 1] == '\n') line[n - 1] = '\0';
        char *comma = strchr(line, ',');
        if (!comma) continue;          // skip malformed lines
        *comma = '\0';
        put(atoi(line), comma + 1);
    }
    free(line);
    fclose(fp);
    dirty = 0;                         // loading isn't a modification
}

static void save(void) {
    if (!dirty) return;
    FILE *fp = fopen(DB_TMP, "w");
    if (!fp) fatal("open " DB_TMP);
    for (int b = 0; b < NBUCKETS; b++)
        for (entry_t *e = table[b]; e; e = e->next)
            fprintf(fp, "%d,%s\n", e->key, e->value);
    if (fclose(fp) != 0) fatal("close " DB_TMP);
    if (rename(DB_TMP, DB_FILE) != 0) fatal("rename");   // atomic replace
}

// parse an integer key; returns 0 on success
static int parse_key(const char *s, int *key) {
    if (s == NULL || *s == '\0') return -1;
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (*end != '\0' || errno) return -1;
    *key = (int) v;
    return 0;
}

int main(int argc, char *argv[]) {
    load();
    for (int i = 1; i < argc; i++) {
        char *copy = strdup(argv[i]);
        if (!copy) fatal("strdup");
        char *rest = copy;
        char *cmd = strsep(&rest, ",");
        char *k = strsep(&rest, ",");
        int key;

        if (strcmp(cmd, "p") == 0) {
            char *val = strsep(&rest, ",");
            if (parse_key(k, &key) || val == NULL || rest != NULL) printf("bad command\n");
            else put(key, val);
        } else if (strcmp(cmd, "g") == 0) {
            if (parse_key(k, &key) || rest != NULL) printf("bad command\n");
            else {
                entry_t *e = lookup(key);
                if (e) printf("%d,%s\n", e->key, e->value);
                else   printf("%d not found\n", key);
            }
        } else if (strcmp(cmd, "d") == 0) {
            if (parse_key(k, &key) || rest != NULL) printf("bad command\n");
            else if (del(key) != 0) printf("%d not found\n", key);
        } else if (strcmp(cmd, "c") == 0 && k == NULL) {
            clear();
        } else if (strcmp(cmd, "a") == 0 && k == NULL) {
            for (int b = 0; b < NBUCKETS; b++)
                for (entry_t *e = table[b]; e; e = e->next)
                    printf("%d,%s\n", e->key, e->value);
        } else {
            printf("bad command\n");   // keep going with the rest
        }
        free(copy);
    }
    save();
    return 0;
}
```

---

## 4. Running the tests
```
$ ./test-kv.sh                → test 1..3: passed
$ ./kv p,10,remzi p,20,andrea p,40,someone g,10 x,1 p,10,new g,10 d,20 d,99 g,20 a
10,remzi
bad command
10,new
99 not found
20 not found
10,new
40,someone
$ cat database.txt
10,new
40,someone
$ valgrind --leak-check=full ./kv p,1,a g,1 d,1     → no errors, no leaks
```
