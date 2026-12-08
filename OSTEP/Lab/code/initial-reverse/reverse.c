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
