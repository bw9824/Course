// check-csum.c - recompute per-block checksums and report corrupted 4KB blocks
#include "csum.h"
#define BLK 4096

int main(int argc, char *argv[]) {
    if (argc != 3) { fprintf(stderr, "usage: %s file csumfile\n", argv[0]); return 1; }
    size_t n, m;
    uint8_t *buf = read_file(argv[1], &n);
    uint8_t *cs  = read_file(argv[2], &m);
    size_t blocks = (n + BLK - 1) / BLK, bad = 0;
    if (blocks != m) { printf("block count mismatch: file has %zu blocks, csum file %zu\n", blocks, m); return 2; }
    for (size_t b = 0; b < blocks; b++) {
        size_t len = (b == blocks - 1) ? n - b * BLK : BLK;
        uint16_t f = csum_fletcher(buf + b * BLK, len);
        uint8_t c = (uint8_t) ((f & 0xff) ^ (f >> 8));
        if (c != cs[b]) { printf("block %zu CORRUPT (stored 0x%02x, computed 0x%02x)\n", b, cs[b], c); bad++; }
    }
    printf("%zu of %zu blocks bad\n", bad, blocks);
    return bad ? 3 : 0;
}
