# Lab 9 – File System Checker (`xcheck`)

> **Context.** OSTEP project `filesystems-checker`: write `xcheck`, a read-only **fsck** for **xv6** file-system images (CH42). It reports the **first** inconsistency among 12 rules and exits 1, or exits 0 silently on a clean image. The official repo has no tests, so the checker was validated with the **25-test suite from Patrick Sharp's fork** (linked from the README): its `create-tests` corrupts a real xv6 `mkfs` image one field at a time. Result: **25/25 passed**, and valgrind is clean. The checker itself (`xcheck.c`, `xv6fs.h`) is my own implementation. Sources: `Lab/code/filesystems-checker/`.

---

## 1. The assignment (the "question")

### 1.1 Interface
| Situation | Output (stderr) | Exit |
|---|---|---|
| No argument | `Usage: xcheck <file_system_image>` | 1 |
| Image missing | `image not found.` | 1 |
| First inconsistency | `ERROR: <message>` | 1 |
| Consistent | (nothing) | 0 |

### 1.2 The 12 checks
| # | Rule | Message |
|---|---|---|
| 1 | inode type ∈ {0, T_DIR, T_FILE, T_DEV} | `bad inode.` |
| 2 | every non-zero direct / indirect address is a valid **data** block | `bad direct address in inode.` / `bad indirect address in inode.` |
| 3 | root = inode 1, is a directory, and its `..` is itself | `root directory does not exist.` |
| 4 | every directory has `.` (= itself) and `..` | `directory not properly formatted.` |
| 5 | every used block is marked in the bitmap | `address used by inode but marked free in bitmap.` |
| 6 | every block marked in the bitmap is used | `bitmap marks block in use but it is not in use.` |
| 7 | no direct address is used twice | `direct address used more than once.` |
| 8 | no indirect address is used twice | `indirect address used more than once.` |
| 9 | an in-use inode appears in some directory | `inode marked use but not found in a directory.` |
| 10 | an inode named in a directory is in use | `inode referred to in directory but marked free.` |
| 11 | file `nlink` = number of directory entries | `bad reference count for file.` |
| 12 | a directory appears in only one parent | `directory appears more than once in file system.` |

---

## 2. Background: the xv6 on-disk layout
```
[ boot | super | log (30) | inodes (26 blocks, 200 × 64 B) | bitmap | data … ]
  blk 0   blk 1   2–31       32–57                           58        59–999   (base image: size 1000)
```
- `struct dinode` (64 B): `type, major, minor, nlink, size, addrs[12 direct + 1 indirect]`. The indirect block holds 128 more addresses.
- `struct dirent` (16 B): `ushort inum; char name[14]` (`inum 0` = empty slot).
- **First data block** = `bmapstart + size/BPB + 1`. "Valid address" means `data_start ≤ b < size` (test 5: pointing at the bitmap block is invalid).

---

## 3. Design
1. `mmap` the image and read the superblock **from the image** (nothing is hard-coded).
2. **Pass 1 (inodes)**: checks 1–2. Running these first means every later pass can safely follow addresses.
3. **Pass 2 (directories)**: walk every directory's data blocks (direct + indirect, limited to `size`). Record `.`/`..` presence, the parent, `refs[inum]` (entries other than `.`/`..`), and the number of sub-directories per directory → checks 3–4.
4. **Pass 3 (blocks)**: count each block's uses as a **direct** address vs as an **indirect** one (the indirect-block pointer itself, or an entry inside it); test the bitmap → checks 5–8.
5. **Reference tables** → checks 10, 9, 11, 12.

Decisions forced by the tests:

| Test | Lesson |
|---|---|
| 21 – two inodes share the same **indirect-block pointer** | The indirect-block pointer counts as an *indirect* use, so it's reported as "indirect address used more than once" |
| 23 – entry names inode 3 (now free); the inode moved to 4 (an orphan) | Check **10 before 9**: the dangling directory entry is the root cause |
| 25 – root `nlink = 2` with no sub-directories | Directory link count: xv6 sets a new dir's `nlink = 1` and bumps the parent's for its `..`, so a valid dir has `nlink = 1 + #subdirs`. Anything else = extra link |
| 7, 10 – garbage in **unused** inodes | Only in-use inodes are checked |

### 3.1 Code
`code/filesystems-checker/xv6fs.h`
```c
// xv6fs.h - on-disk format of the xv6 (x86) file system, from xv6's fs.h/stat.h
#ifndef XV6FS_H
#define XV6FS_H
#include <stdint.h>

#define ROOTINO 1                 // root i-number
#define BSIZE   512               // block size

#define T_DIR  1                  // directory
#define T_FILE 2                  // regular file
#define T_DEV  3                  // device

// [ boot | super | log | inodes | bitmap | data ]
struct superblock {
    uint32_t size;                // size of the image (blocks)
    uint32_t nblocks;             // number of data blocks
    uint32_t ninodes;             // number of inodes
    uint32_t nlog;                // number of log blocks
    uint32_t logstart;            // first log block
    uint32_t inodestart;          // first inode block
    uint32_t bmapstart;           // first free-map block
};

#define NDIRECT   12
#define NINDIRECT (BSIZE / sizeof(uint32_t))

struct dinode {
    int16_t  type;                // 0 = free
    int16_t  major, minor;        // T_DEV only
    int16_t  nlink;               // number of directory entries pointing here
    uint32_t size;                // bytes
    uint32_t addrs[NDIRECT + 1];  // 12 direct + 1 indirect block
};

#define IPB (BSIZE / sizeof(struct dinode))   // inodes per block (8)
#define BPB (BSIZE * 8)                        // bitmap bits per block

#define DIRSIZ 14
struct dirent {
    uint16_t inum;                // 0 = empty slot
    char name[DIRSIZ];            // not necessarily NUL-terminated
};
#endif
```
`code/filesystems-checker/xcheck.c`
```c
// xcheck.c - consistency checker for xv6 file-system images
//   xcheck file_system_image
// On the first inconsistency: print "ERROR: ..." to stderr and exit(1).
// A consistent image produces no output and exit code 0.
//
// The image is mmap()ed; all checks are done on in-memory tables built in a
// few passes over the inodes and directories (see the design notes).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "xv6fs.h"

static uint8_t *img;                     // the whole image
static struct superblock sb;
static struct dinode *inodes;            // inode table
static uint32_t data_start;              // first data block

static void error(const char *msg) {
    fprintf(stderr, "ERROR: %s\n", msg);
    exit(1);
}

static void *block(uint32_t b) { return img + (size_t) b * BSIZE; }

static int valid_data_block(uint32_t b) { return b >= data_start && b < sb.size; }

static int bitmap_bit(uint32_t b) {
    uint8_t *bm = block(sb.bmapstart + b / BPB);
    uint32_t bit = b % BPB;
    return (bm[bit / 8] >> (bit % 8)) & 1;
}

// iterate over every data block of a directory: calls fn(inum, dirent) for
// each non-empty entry; returns nothing (directories are small)
typedef void (*dirent_fn)(uint32_t dir_inum, struct dirent *de);
static void for_each_dirent(uint32_t inum, dirent_fn fn) {
    struct dinode *ip = &inodes[inum];
    uint32_t nblk = (ip->size + BSIZE - 1) / BSIZE;
    for (uint32_t i = 0; i < nblk && i < NDIRECT + NINDIRECT; i++) {
        uint32_t b;
        if (i < NDIRECT) {
            b = ip->addrs[i];
        } else {
            if (ip->addrs[NDIRECT] == 0) break;
            b = ((uint32_t *) block(ip->addrs[NDIRECT]))[i - NDIRECT];
        }
        if (b == 0) continue;
        struct dirent *de = block(b);
        for (uint32_t k = 0; k < BSIZE / sizeof(struct dirent); k++)
            if (de[k].inum != 0)
                fn(inum, &de[k]);
    }
}

// ---- per-directory state collected by the directory walk ----
static int *refs;            // refs[i]: entries naming inode i (excluding "." and "..")
static int *subdirs;         // subdirs[i]: child directories of directory i
static int *has_dot, *has_dotdot, *dot_ok, *parent;

static void collect(uint32_t dir, struct dirent *de) {
    if (strncmp(de->name, ".", DIRSIZ) == 0) {
        has_dot[dir] = 1;
        if (de->inum == dir) dot_ok[dir] = 1;
    } else if (strncmp(de->name, "..", DIRSIZ) == 0) {
        has_dotdot[dir] = 1;
        parent[dir] = de->inum;
    } else if (de->inum < sb.ninodes) {
        refs[de->inum]++;
        if (inodes[de->inum].type == T_DIR) subdirs[dir]++;
    }
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: xcheck <file_system_image>\n");
        exit(1);
    }
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "image not found.\n");
        exit(1);
    }
    struct stat st;
    if (fstat(fd, &st) < 0 || st.st_size < 2 * BSIZE) {
        fprintf(stderr, "image not found.\n");
        exit(1);
    }
    img = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (img == MAP_FAILED) { perror("mmap"); exit(1); }

    memcpy(&sb, block(1), sizeof(sb));
    inodes = block(sb.inodestart);
    data_start = sb.bmapstart + sb.size / BPB + 1;

    // ---- 1 + 2: inode types and address validity ----
    for (uint32_t i = 1; i < sb.ninodes; i++) {
        struct dinode *ip = &inodes[i];
        if (ip->type == 0) continue;
        if (ip->type != T_FILE && ip->type != T_DIR && ip->type != T_DEV)
            error("bad inode.");
        for (int k = 0; k < NDIRECT; k++)
            if (ip->addrs[k] != 0 && !valid_data_block(ip->addrs[k]))
                error("bad direct address in inode.");
        uint32_t ind = ip->addrs[NDIRECT];
        if (ind != 0) {
            if (!valid_data_block(ind))
                error("bad indirect address in inode.");
            uint32_t *a = block(ind);
            for (uint32_t k = 0; k < NINDIRECT; k++)
                if (a[k] != 0 && !valid_data_block(a[k]))
                    error("bad indirect address in inode.");
        }
    }

    // ---- 3: root directory ----
    refs = calloc(sb.ninodes, sizeof(int));
    subdirs = calloc(sb.ninodes, sizeof(int));
    has_dot = calloc(sb.ninodes, sizeof(int));
    has_dotdot = calloc(sb.ninodes, sizeof(int));
    dot_ok = calloc(sb.ninodes, sizeof(int));
    parent = calloc(sb.ninodes, sizeof(int));
    for (uint32_t i = 1; i < sb.ninodes; i++)
        if (inodes[i].type == T_DIR)
            for_each_dirent(i, collect);
    if (inodes[ROOTINO].type != T_DIR || !has_dotdot[ROOTINO] || parent[ROOTINO] != ROOTINO)
        error("root directory does not exist.");

    // ---- 4: every directory has "." (pointing to itself) and ".." ----
    for (uint32_t i = 1; i < sb.ninodes; i++)
        if (inodes[i].type == T_DIR && (!has_dot[i] || !dot_ok[i] || !has_dotdot[i]))
            error("directory not properly formatted.");

    // ---- 5, 7, 8: per-block usage from all in-use inodes ----
    uint8_t *direct_uses = calloc(sb.size, 1);     // uses as one of the 12 direct addresses
    uint8_t *indirect_uses = calloc(sb.size, 1);   // uses as the indirect-block pointer or an
                                                   // entry inside an indirect block
    for (uint32_t i = 1; i < sb.ninodes; i++) {
        struct dinode *ip = &inodes[i];
        if (ip->type == 0) continue;
        for (int k = 0; k < NDIRECT; k++) {
            uint32_t b = ip->addrs[k];
            if (b == 0) continue;
            if (!bitmap_bit(b)) error("address used by inode but marked free in bitmap.");
            if (direct_uses[b] < 255) direct_uses[b]++;
        }
        if (ip->addrs[NDIRECT] != 0) {
            uint32_t ind = ip->addrs[NDIRECT];
            if (!bitmap_bit(ind)) error("address used by inode but marked free in bitmap.");
            if (indirect_uses[ind] < 255) indirect_uses[ind]++;
            uint32_t *a = block(ind);
            for (uint32_t k = 0; k < NINDIRECT; k++) {
                if (a[k] == 0) continue;
                if (!bitmap_bit(a[k])) error("address used by inode but marked free in bitmap.");
                if (indirect_uses[a[k]] < 255) indirect_uses[a[k]]++;
            }
        }
    }

    // ---- 6: blocks marked in use must really be used ----
    for (uint32_t b = data_start; b < sb.size; b++)
        if (bitmap_bit(b) && direct_uses[b] == 0 && indirect_uses[b] == 0)
            error("bitmap marks block in use but it is not in use.");

    // ---- 7 / 8: no block is used twice ----
    for (uint32_t b = data_start; b < sb.size; b++)
        if (direct_uses[b] > 1)
            error("direct address used more than once.");
    for (uint32_t b = data_start; b < sb.size; b++)
        if (indirect_uses[b] > 1 || (indirect_uses[b] == 1 && direct_uses[b] > 0))
            error("indirect address used more than once.");

    // ---- 10 / 9: directory references vs inode allocation ----
    // (10 first: an entry naming a free inode is reported before an orphan)
    for (uint32_t i = 1; i < sb.ninodes; i++)
        if (refs[i] > 0 && inodes[i].type == 0)
            error("inode referred to in directory but marked free.");
    for (uint32_t i = 2; i < sb.ninodes; i++)        // root is referenced by itself
        if (inodes[i].type != 0 && refs[i] == 0)
            error("inode marked use but not found in a directory.");

    // ---- 11: hard-link counts of regular files ----
    for (uint32_t i = 1; i < sb.ninodes; i++)
        if (inodes[i].type == T_FILE && inodes[i].nlink != refs[i])
            error("bad reference count for file.");

    // ---- 12: a directory appears in exactly one parent ----
    // xv6 sets a new directory's nlink to 1 and bumps the parent's nlink for its
    // "..", so a directory's nlink must be 1 + (number of child directories).
    for (uint32_t i = 1; i < sb.ninodes; i++)
        if (inodes[i].type == T_DIR &&
            (refs[i] > 1 || inodes[i].nlink != 1 + subdirs[i]))
            error("directory appears more than once in file system.");

    return 0;
}
```

---

## 4. Running the tests
```
$ gcc -Wall -Werror -O -o xcheck xcheck.c
$ cd harness && ./create-tests && ./test-xcheck.sh
test 1: passed  …  test 25: passed          (25/25)
$ valgrind ./xcheck tests/3.img             → 0 errors, exit 0 (clean image)
```
