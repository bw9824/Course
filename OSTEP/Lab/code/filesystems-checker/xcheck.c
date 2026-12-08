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
