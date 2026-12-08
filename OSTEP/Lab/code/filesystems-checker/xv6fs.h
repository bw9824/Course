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
