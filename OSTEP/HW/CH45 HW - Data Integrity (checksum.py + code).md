# CH45 HW – Data Integrity and Protection (`checksum.py` + code)

> **Context.** Homework for CH45 (Data Integrity). Part 1 uses `checksum.py`, which computes three checksums over a few bytes:
> - **additive**: sum mod 256
> - **XOR**: byte-wise XOR
> - **Fletcher**: `a = (a + d) mod 255`, `b = (b + a) mod 255`
>
> Flags: `-s` seed, `-D` explicit data, `-c` answers.
>
> Part 2 implements XOR, Fletcher and CRC-16 in C, measures their speed and how well they detect errors, and builds a per-block checksum tool. All code was compiled with `gcc -O2 -Wall` and run; the outputs are real. Sources: `HW/code/file-integrity/`.

## Part 1: Simulation (`checksum.py`)

## Problem 1
**Q:** Run with no arguments. Compute the additive, XOR and Fletcher checksums.

**Ans:** Data = 216, 194, 107, 66 (0xd8 0xc2 0x6b 0x42).
```
Add:   216+194+107+66 = 583;  583 mod 256 = 71
Xor:   0xd8 ^ 0xc2 ^ 0x6b ^ 0x42 = 0x33 = 51
Fletcher:  a: 216 → (216+194) mod 255 = 155 → (155+107) mod 255 = 7  → 7+66 = 73
           b: 216 → (216+155) mod 255 = 116 → 116+7 = 123            → 123+73 = 196
           → (a, b) = (73, 196)
```

## Problem 2
**Q:** Repeat with other seeds.

**Ans:**
| Seed | Data | Add | XOR | Fletcher (a, b) |
|---|---|---|---|---|
| 0 | 216 194 107 66 | 71 | 51 | 73, 196 |
| 1 | 34 216 195 65 | 254 | 120 | 0, 219 |
| 2 | 244 242 14 21 | 9 | 29 | 11, 221 |
- Seed 1: a = 510 mod 255 = **0**. Fletcher uses mod **255**, not 256.

## Problem 3
**Q:** Find 4-byte data (not all zeros) where the additive and XOR checksums are equal. When does that happen?

**Ans:** `-D 1,2,4,8` → Add **15**, XOR **15**. Addition equals XOR exactly when **no column ever produces a carry**, i.e., the bytes share no set bits (each bit is set in at most one byte).

## Problem 4
**Q:** Find data where the additive and XOR checksums differ. When does that happen?

**Ans:** `-D 3,1,0,0` → Add **4**, XOR **2**. Whenever two bytes share a set bit (here bit 0), addition produces a **carry** and XOR doesn't.

## Problem 5
**Q:** Find two different inputs with the same **additive** checksum. When does that happen?

**Ans:** `-D 1,2,3,4` and `-D 4,3,2,1` → both **10**. The additive checksum is blind to **reordering**, and to any change that keeps the sum mod 256 (e.g., +1 in one byte and −1 in another).

## Problem 6
**Q:** The same for **XOR**.

**Ans:** `-D 0,1,2,3` and `-D 0,0,3,3` → both **0**. XOR misses **reordering**, and any change that flips the **same bit an even number of times** (e.g., a bit flipped in two different bytes).

## Problem 7
**Q:** Compare `-D 1,2,3,4` and `-D 4,3,2,1`. Why is Fletcher better than additive?

**Ans:**
| Data | Add | XOR | Fletcher |
|---|---|---|---|
| 1,2,3,4 | 10 | 4 | (10, **20**) |
| 4,3,2,1 | 10 | 4 | (10, **30**) |
Fletcher's second sum `b` adds up the running sums, so each byte is effectively **weighted by its position**. Swapped bytes change `b` → Fletcher detects reordering, which additive and XOR can't.

## Problem 8
**Q:** Starting from `-D 0,1,2,3`, find other data with the same Fletcher checksum. When does that happen?

**Ans:** `-D 255,1,2,3` → Fletcher **(6, 10)**, same as 0,1,2,3. Because Fletcher works **mod 255**, the values **0 and 255 are interchangeable** (255 ≡ 0). Any byte changed by ±255 (only 0x00 ↔ 0xFF is possible within a byte) goes undetected.

## Part 2: Code

## Problem 1–2
**Q:** Write `check-xor.c` and `check-fletcher.c`, which compute the checksum of a file.

**Ans:** The shared routines live in `csum.h`:
```c
static inline uint8_t csum_xor(const uint8_t *p, size_t n) {
    uint8_t x = 0;
    for (size_t i = 0; i < n; i++) x ^= p[i];
    return x;
}
static inline uint16_t csum_fletcher(const uint8_t *p, size_t n) {
    uint32_t s1 = 0, s2 = 0;
    for (size_t i = 0; i < n; i++) {
        s1 = (s1 + p[i]) % 255;
        s2 = (s2 + s1) % 255;
    }
    return (uint16_t) ((s2 << 8) | s1);
}
```
Checked against the simulator's data (0xd8 0xc2 0x6b 0x42):
```
$ ./check-xor d.bin       → xor: 0x33               (= 51 ✓)
$ ./check-fletcher d.bin  → fletcher: s1=73 s2=196  (✓)
```

## Problem 3
**Q:** Compare their performance (with `gettimeofday`) as the file size grows. Which would you choose?

**Ans:** Throughput in MB/s (`bench.c`, over 4 KB to 16 MB buffers):

| Size | XOR | Fletcher | CRC-16 |
|---|---|---|---|
| 4 KB | 33,855 | 292 | 90 |
| 64 KB | 41,515 | 308 | 88 |
| 1 MB | 33,091 | 314 | 91 |
| 16 MB | 20,043 | 313 | 88 |
- **XOR** is ~100× faster (the compiler vectorises it; it drops at 16 MB once the buffer no longer fits in cache).
- This **Fletcher** is slow because of the two `% 255` per byte. Real implementations defer the modulo (reduce only every few thousand bytes) and run ~10× faster.

Error detection over 200,000 corrupted 4 KB blocks:

| Corruption | XOR misses | Fletcher misses | CRC-16 misses |
|---|---|---|---|
| flip 2 random bits | 12.6% | 0.024% | **0%** |
| swap 2 bytes | **99.6%** | 1.8% | **0%** |
| 2 random bytes changed | 0.40% | 0.006% | 0.002% |
- **For speed** → XOR. **For checking ability** → Fletcher (or a CRC).
- XOR misses any two flips of the same bit position, and every reordering.
- Fletcher misses swaps of bytes whose positions differ by a multiple of 255.

## Problem 4
**Q:** Implement a 16-bit CRC. Compare its performance and checking ability.

**Ans:** CRC-16/CCITT (polynomial 0x1021, init 0xFFFF), bit-by-bit:
```c
static inline uint16_t csum_crc16(const uint8_t *p, size_t n) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < n; i++) {
        crc ^= (uint16_t) p[i] << 8;
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x8000) ? (uint16_t) ((crc << 1) ^ 0x1021) : (uint16_t) (crc << 1);
    }
    return crc;
}
```
```
$ printf '123456789' > crc.txt && ./check-crc crc.txt
crc16: 0x29b1        ← the standard check value for CRC-16/CCITT-FALSE ✓
```
- **Checking**: the best of the three. It catches every 1- and 2-bit error and every swap in the tests, and its only misses are the unavoidable ~1/65536 random collisions.
- **Speed**: the slowest (~90 MB/s bitwise). A **table-driven** CRC (256-entry table, one lookup per byte) or a hardware CRC32C instruction makes it fast. That's why file systems (ext4, Btrfs, ZFS) use CRC32C or Fletcher-4 in practice.

## Problem 5
**Q:** Write `create-csum.c` (a one-byte checksum per 4 KB block, saved to a file) and `check-csum.c` (recompute and report corruption). Test by corrupting a file.

**Ans:** The one-byte checksum = Fletcher's `s1 ^ s2` for each 4 KB block.
```c
// create-csum.c (core loop)
for (size_t b = 0; b < blocks; b++) {
    size_t len = (b == blocks - 1) ? n - b * BLK : BLK;
    uint16_t f = csum_fletcher(buf + b * BLK, len);
    fputc((uint8_t) ((f & 0xff) ^ (f >> 8)), out);   // fold to one byte
}
// check-csum.c (core loop)
    if (c != cs[b]) { printf("block %zu CORRUPT (stored 0x%02x, computed 0x%02x)\n", b, cs[b], c); bad++; }
```
```
$ head -c 1000000 /dev/urandom > big.bin
$ ./create-csum big.bin big.csum   → wrote 245 checksums for 1000000 bytes
$ ./check-csum  big.bin big.csum   → 0 of 245 blocks bad
$ # corrupt byte 50000 (block 12) and byte 800123 (block 195)
$ ./check-csum  big.bin big.csum
block 12 CORRUPT (stored 0xe1, computed 0xbb)
block 195 CORRUPT (stored 0xb9, computed 0x43)
2 of 245 blocks bad
```
- With **one byte per block**, a random corruption still slips through with probability ~1/256. Real systems store 4–8 bytes per block (and a block address, to catch misdirected writes, §45.5).
