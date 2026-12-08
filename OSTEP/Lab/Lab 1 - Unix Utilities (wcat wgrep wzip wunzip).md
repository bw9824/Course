# Lab 1 – Unix Utilities: `wcat`, `wgrep`, `wzip`, `wunzip`

> **Context.** OSTEP project `initial-utilities`, a warm-up in C systems programming: re-implement simplified `cat`, `grep` and a run-length-encoding compressor/decompressor using `fopen/fgets/getline/fread/fwrite`. All four programs are built with `gcc -Wall -Werror -O2` and **pass all of the official tests** (`test-*.sh`, using `tester/run-tests.sh`). Full sources: `Lab/code/initial-utilities/`.

---

## 1. The assignment (the "question")

### 1.1 Rules
| Program | Behaviour | Error cases (message on **stdout**, exit 1) |
|---|---|---|
| `wcat f1 f2 …` | Print each file in order. No files → exit 0 | Can't open a file → `wcat: cannot open file` |
| `wgrep term [f …]` | Print every line containing `term` (case-sensitive, plain substring). No files → read **stdin** | No args → `wgrep: searchterm [file ...]`; can't open → `wgrep: cannot open file` |
| `wzip f1 [f2 …]` | RLE: for each run, write a **4-byte binary int** count, then the **1 ASCII char**. All files form **one stream** | No args → `wzip: file1 [file2 ...]` |
| `wunzip f1 [f2 …]` | Decode the 5-byte records | No args → `wunzip: file1 [file2 ...]` |

### 1.2 Tests
| Program | Tests | Result |
|---|---|---|
| wcat | 7 (empty file, no args, multiple files, missing file in the middle) | **7/7 passed** |
| wgrep | 7 (stdin, very long lines, missing file, no args) | **7/7 passed** |
| wzip | 6 (same file 3×: runs continue across files) | **6/6 passed** |
| wunzip | 6 | **6/6 passed** |

---

## 2. Background
- `fgets` reads at most a fixed buffer per call. Printing each piece as it comes is still correct for `wcat`, because the pieces are printed in order.
- `wgrep` must match terms anywhere in **arbitrarily long lines**, so it uses `getline()`, which grows its buffer as needed. Searching a fixed-size chunk could split a match across two reads.
- RLE output is **binary**: `fwrite(&count, 4, 1, stdout)`. The test `.out` files are binary, so `printf("%d")` would be wrong.

---

## 3. Design

### 3.1 `wcat`
`code/initial-utilities/wcat.c`
```c
// wcat.c - print the contents of each file to stdout
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    char buf[4096];
    for (int i = 1; i < argc; i++) {
        FILE *fp = fopen(argv[i], "r");
        if (fp == NULL) {                 // spec: print message, exit 1
            printf("wcat: cannot open file\n");
            exit(1);
        }
        while (fgets(buf, sizeof(buf), fp) != NULL)
            printf("%s", buf);
        fclose(fp);
    }
    return 0;                              // no files -> just exit 0
}
```

### 3.2 `wgrep`
`code/initial-utilities/wgrep.c`
```c
// wgrep.c - print lines that contain the search term (case-sensitive)
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void grep_stream(const char *term, FILE *fp) {
    char *line = NULL;                     // getline handles lines of any length
    size_t cap = 0;
    while (getline(&line, &cap, fp) != -1)
        if (strstr(line, term) != NULL)
            printf("%s", line);
    free(line);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("wgrep: searchterm [file ...]\n");
        exit(1);
    }
    if (argc == 2) {                       // no files: read stdin
        grep_stream(argv[1], stdin);
        return 0;
    }
    for (int i = 2; i < argc; i++) {
        FILE *fp = fopen(argv[i], "r");
        if (fp == NULL) {
            printf("wgrep: cannot open file\n");
            exit(1);
        }
        grep_stream(argv[1], fp);
        fclose(fp);
    }
    return 0;
}
```

### 3.3 `wzip`: runs span files
The key detail is test 2 (`./wzip 1.in 1.in 1.in`): the run state (`prev`, `count`) lives **outside** the per-file loop, so the end of one file merges with the start of the next. The final run is flushed after the loop.
`code/initial-utilities/wzip.c`
```c
// wzip.c - run-length encode: each run is a 4-byte int count + 1 char.
// All input files are treated as one continuous stream (runs may span files).
#include <stdio.h>
#include <stdlib.h>

static void emit(int count, char c) {
    fwrite(&count, sizeof(int), 1, stdout);   // binary 4-byte count
    fwrite(&c, 1, 1, stdout);                 // then the ASCII character
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("wzip: file1 [file2 ...]\n");
        exit(1);
    }
    int count = 0, prev = EOF;
    for (int i = 1; i < argc; i++) {
        FILE *fp = fopen(argv[i], "r");
        if (fp == NULL) {
            printf("wzip: cannot open file\n");
            exit(1);
        }
        int c;
        while ((c = fgetc(fp)) != EOF) {
            if (c == prev) {
                count++;
            } else {
                if (count > 0) emit(count, (char) prev);
                prev = c;
                count = 1;
            }
        }
        fclose(fp);
    }
    if (count > 0) emit(count, (char) prev);
    return 0;
}
```

### 3.4 `wunzip`
`code/initial-utilities/wunzip.c`
```c
// wunzip.c - decode wzip output: repeated (4-byte int count, 1 char) records
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("wunzip: file1 [file2 ...]\n");
        exit(1);
    }
    for (int i = 1; i < argc; i++) {
        FILE *fp = fopen(argv[i], "r");
        if (fp == NULL) {
            printf("wunzip: cannot open file\n");
            exit(1);
        }
        int count;
        char c;
        while (fread(&count, sizeof(int), 1, fp) == 1 && fread(&c, 1, 1, fp) == 1)
            for (int k = 0; k < count; k++)
                putchar(c);
        fclose(fp);
    }
    return 0;
}
```

---

## 4. Running the tests
```
$ cd initial-utilities/wcat && gcc -Wall -Werror -O2 -o wcat wcat.c && ./test-wcat.sh
test 1: passed  …  test 7: passed
(same for wgrep, wzip, wunzip)
```

> ⚠️ Pitfalls: printing error messages to **stdout** (that's what this spec wants, unlike most tools), exit code **1**, and treating "no files" as success for `wcat`.
