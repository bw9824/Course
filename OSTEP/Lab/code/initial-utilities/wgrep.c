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
