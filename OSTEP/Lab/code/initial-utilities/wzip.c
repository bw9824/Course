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
