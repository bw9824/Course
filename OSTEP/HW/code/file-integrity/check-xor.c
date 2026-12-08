// check-xor.c - print the 8-bit XOR checksum of a file
#include "csum.h"

int main(int argc, char *argv[]) {
    if (argc != 2) { fprintf(stderr, "usage: %s file\n", argv[0]); return 1; }
    size_t n; uint8_t *buf = read_file(argv[1], &n);
    double t0 = now_us();
    uint8_t x = csum_xor(buf, n);
    double t1 = now_us();
    printf("xor: 0x%02x  (%zu bytes, %.1f us)\n", x, n, t1 - t0);
    free(buf);
    return 0;
}
