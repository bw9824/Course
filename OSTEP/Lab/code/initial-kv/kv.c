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
