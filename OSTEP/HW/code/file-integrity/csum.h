// csum.h - checksum routines shared by the file-integrity homework programs
#ifndef CSUM_H
#define CSUM_H
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>

// 8-bit XOR of every byte
static inline uint8_t csum_xor(const uint8_t *p, size_t n) {
    uint8_t x = 0;
    for (size_t i = 0; i < n; i++) x ^= p[i];
    return x;
}

// Fletcher (as in OSTEP 45.2): s1 = (s1 + d) mod 255, s2 = (s2 + s1) mod 255
static inline uint16_t csum_fletcher(const uint8_t *p, size_t n) {
    uint32_t s1 = 0, s2 = 0;
    for (size_t i = 0; i < n; i++) {
        s1 = (s1 + p[i]) % 255;
        s2 = (s2 + s1) % 255;
    }
    return (uint16_t) ((s2 << 8) | s1);
}

// CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF), bitwise version
static inline uint16_t csum_crc16(const uint8_t *p, size_t n) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < n; i++) {
        crc ^= (uint16_t) p[i] << 8;
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x8000) ? (uint16_t) ((crc << 1) ^ 0x1021) : (uint16_t) (crc << 1);
    }
    return crc;
}

// read a whole file into memory
static inline uint8_t *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc(n > 0 ? n : 1);
    if (fread(buf, 1, n, f) != (size_t) n) { perror("fread"); exit(1); }
    fclose(f);
    *len = (size_t) n;
    return buf;
}

static inline double now_us(void) {
    struct timeval t; gettimeofday(&t, NULL);
    return t.tv_sec * 1e6 + t.tv_usec;
}
#endif
