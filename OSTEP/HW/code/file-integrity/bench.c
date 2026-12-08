// bench.c - time XOR / Fletcher / CRC-16 over buffers of growing size,
// and measure how often each misses random 2-byte corruptions.
#include "csum.h"
#include <string.h>

int main(void) {
    printf("%10s %12s %12s %12s   (MB/s)\n", "bytes", "xor", "fletcher", "crc16");
    for (size_t n = 4096; n <= (64u << 20); n *= 16) {
        uint8_t *b = malloc(n);
        for (size_t i = 0; i < n; i++) b[i] = (uint8_t) rand();
        volatile uint32_t sink = 0; double t0, t1, t2, t3;
        int reps = (int) ((256u << 20) / n); if (reps < 1) reps = 1;
        t0 = now_us(); for (int r = 0; r < reps; r++) sink += csum_xor(b, n);
        t1 = now_us(); for (int r = 0; r < reps; r++) sink += csum_fletcher(b, n);
        t2 = now_us(); for (int r = 0; r < reps; r++) sink += csum_crc16(b, n);
        t3 = now_us();
        double mb = (double) n * reps / 1e6;
        printf("%10zu %12.0f %12.0f %12.0f\n", n, mb / ((t1 - t0) / 1e6), mb / ((t2 - t1) / 1e6), mb / ((t3 - t2) / 1e6));
        free(b);
    }
    // detection test: 4KB block, corrupt it in different ways, count undetected
    enum { N = 4096, TRIALS = 200000 };
    uint8_t *b = malloc(N), *c = malloc(N);
    const char *kind[] = { "flip 2 random bits", "swap 2 bytes", "random 2 bytes" };
    for (int k = 0; k < 3; k++) {
        long miss[3] = { 0 };
        for (int t = 0; t < TRIALS; t++) {
            for (int i = 0; i < N; i++) b[i] = (uint8_t) rand();
            memcpy(c, b, N);
            int i = rand() % N, j = rand() % N; if (i == j) j = (j + 1) % N;
            if (k == 0) { c[i] ^= 1 << (rand() % 8); c[j] ^= 1 << (rand() % 8); }
            if (k == 1) { if (c[i] == c[j]) c[j]++; uint8_t tmp = c[i]; c[i] = c[j]; c[j] = tmp; }
            if (k == 2) { c[i] = (uint8_t) (c[i] + 1 + rand() % 255); c[j] = (uint8_t) (c[j] + 1 + rand() % 255); }
            miss[0] += csum_xor(b, N) == csum_xor(c, N);
            miss[1] += csum_fletcher(b, N) == csum_fletcher(c, N);
            miss[2] += csum_crc16(b, N) == csum_crc16(c, N);
        }
        printf("%-20s undetected: xor %.3f%%  fletcher %.3f%%  crc16 %.3f%%\n", kind[k],
               100.0 * miss[0] / TRIALS, 100.0 * miss[1] / TRIALS, 100.0 * miss[2] / TRIALS);
    }
    return 0;
}
