# Lab 2 – Reverse

> **Context.** OSTEP project `initial-reverse`: print a file's lines in reverse order. It practises dynamic memory (lines of **any** length, files of **any** size), careful argument and error handling, and detecting that two paths are the **same file**. Built with `gcc -Wall -Werror -O2`; **passes all 7 official tests**. Source: `Lab/code/initial-reverse/reverse.c`.

---

## 1. The assignment (the "question")

### 1.1 Rules
| Invocation | Input → Output |
|---|---|
| `reverse` | stdin → stdout |
| `reverse input` | file → stdout |
| `reverse input output` | file → file |

| Error | Message (to **stderr**), exit 1 |
|---|---|
| More than 2 arguments | `usage: reverse <input> <output>` |
| Can't open input/output | `reverse: cannot open file '<name>'` |
| Input and output are the same file | `reverse: input and output file must differ` |
| `malloc` fails | `malloc failed` |

### 1.2 Tests
| # | What | Result |
|---|---|---|
| 1 | Too many args | passed |
| 2, 3 | Missing input file | passed |
| 4 | Same path for input and output | passed |
| 5 | **Hard link**: different names, same file (`ln tests/5.in tests-out/5.in`) | passed |
| 6 | Normal reverse to a file | passed |
| 7 | stdin → stdout | passed |

---

## 2. Background
- **No length limits**: `getline()` allocates and grows the line buffer. Each line is then `strdup`ed into a linked-list node.
- **Same file detection**: comparing names isn't enough (test 5 uses a hard link, and `./a` vs `a` is another case). Two paths are the same file iff `stat()` gives the same **(st_dev, st_ino)**.

---

## 3. Design: a stack of lines
Push every line onto the **front** of a singly linked list, then walk the list from the head. That visits the lines in reverse order in O(n) time without knowing the count in advance.
`code/initial-reverse/reverse.c`
```c
// reverse.c - print the lines of a file in reverse order
//   reverse                 : stdin  -> stdout
//   reverse input           : input  -> stdout
//   reverse input output    : input  -> output
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct line {
    char *text;             // owned copy of the line (includes '\n' if present)
    struct line *next;      // previous line in the file (we push to the front)
} line_t;

static void die(const char *msg) {
    fprintf(stderr, "%s\n", msg);
    exit(1);
}

int main(int argc, char *argv[]) {
    FILE *in = stdin, *out = stdout;

    if (argc > 3)
        die("usage: reverse <input> <output>");

    if (argc >= 2) {
        in = fopen(argv[1], "r");
        if (in == NULL) {
            fprintf(stderr, "reverse: cannot open file '%s'\n", argv[1]);
            exit(1);
        }
    }
    if (argc == 3) {
        // same file? compare names AND (device, inode) to catch hard links
        struct stat si, so;
        if (strcmp(argv[1], argv[2]) == 0 ||
            (stat(argv[1], &si) == 0 && stat(argv[2], &so) == 0 &&
             si.st_dev == so.st_dev && si.st_ino == so.st_ino))
            die("reverse: input and output file must differ");
        out = fopen(argv[2], "w");
        if (out == NULL) {
            fprintf(stderr, "reverse: cannot open file '%s'\n", argv[2]);
            exit(1);
        }
    }

    // read every line (any length) and push it on a stack
    line_t *head = NULL;
    char *buf = NULL;
    size_t cap = 0;
    ssize_t len;
    while ((len = getline(&buf, &cap, in)) != -1) {
        line_t *l = malloc(sizeof(line_t));
        if (l == NULL) die("malloc failed");
        l->text = strdup(buf);
        if (l->text == NULL) die("malloc failed");
        l->next = head;
        head = l;
    }
    free(buf);

    // pop: the stack order is already reversed
    while (head != NULL) {
        fputs(head->text, out);
        line_t *n = head->next;
        free(head->text);
        free(head);
        head = n;
    }
    if (in != stdin) fclose(in);
    if (out != stdout) fclose(out);
    return 0;
}
```

---

## 4. Running the tests
```
$ gcc -Wall -Werror -O2 -o reverse reverse.c && ./test-reverse.sh
test 1: passed … test 7: passed
$ printf 'a\nb\nc\n' | ./reverse
c
b
a
```
> ⚠️ Check "same file" **before** opening the output with `"w"`. Opening it first would truncate the input.
