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
