// check-fletcher.c - print the Fletcher checksum (s1, s2) of a file
#include "csum.h"

int main(int argc, char *argv[]) {
    if (argc != 2) { fprintf(stderr, "usage: %s file\n", argv[0]); return 1; }
    size_t n; uint8_t *buf = read_file(argv[1], &n);
    double t0 = now_us();
    uint16_t f = csum_fletcher(buf, n);
    double t1 = now_us();
    printf("fletcher: s1=%u s2=%u  (%zu bytes, %.1f us)\n", f & 0xff, f >> 8, n, t1 - t0);
    free(buf);
    return 0;
}
