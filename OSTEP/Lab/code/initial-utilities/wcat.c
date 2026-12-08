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
