// create-csum.c - write one 1-byte checksum per 4KB block of <file> into <csumfile>
#include "csum.h"
#define BLK 4096

int main(int argc, char *argv[]) {
    if (argc != 3) { fprintf(stderr, "usage: %s file csumfile\n", argv[0]); return 1; }
    size_t n; uint8_t *buf = read_file(argv[1], &n);
    FILE *out = fopen(argv[2], "wb");
    if (!out) { perror(argv[2]); return 1; }
    size_t blocks = (n + BLK - 1) / BLK;
    for (size_t b = 0; b < blocks; b++) {
        size_t len = (b == blocks - 1) ? n - b * BLK : BLK;
        uint16_t f = csum_fletcher(buf + b * BLK, len);
        uint8_t c = (uint8_t) ((f & 0xff) ^ (f >> 8));   // fold Fletcher into one byte
        fputc(c, out);
    }
    fclose(out);
    printf("wrote %zu checksums for %zu bytes\n", blocks, n);
    free(buf);
    return 0;
}
