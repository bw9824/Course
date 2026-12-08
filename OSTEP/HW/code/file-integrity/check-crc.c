// check-crc.c - print the CRC-16 (CCITT) of a file
#include "csum.h"

int main(int argc, char *argv[]) {
    if (argc != 2) { fprintf(stderr, "usage: %s file\n", argv[0]); return 1; }
    size_t n; uint8_t *buf = read_file(argv[1], &n);
    double t0 = now_us();
    uint16_t c = csum_crc16(buf, n);
    double t1 = now_us();
    printf("crc16: 0x%04x  (%zu bytes, %.1f us)\n", c, n, t1 - t0);
    free(buf);
    return 0;
}
