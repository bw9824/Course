# Lab 9 — File System (fs)
- Goal: add **large files** (doubly-indirect blocks) and **symbolic links** to the xv6 file system.
- Background: LEC14 (FS layers, inodes), LEC15 (crash recovery / log), xv6 book ch. 8 "File system".
- Every FS modification must go through the log: `begin_op()` … `end_op()`, `log_write()` instead of `bwrite()`.

##### Task 1 — Large files (moderate)
**Q:** An xv6 inode has 12 direct + 1 singly-indirect block → max **268 blocks** (268 KB). `bigfile` writes 65803 blocks. Change the inode to **11 direct + 1 singly-indirect + 1 doubly-indirect** block, update `bmap()` and `itrunc()`.

**Ans:**
![MIT6S081_Lab9_inode|750](../HW/Picture/MIT6S081_Lab9_inode.png)
- Size of `struct dinode` must not change (`addrs` stays 13 entries) → give up one direct block.
- `mkfs` uses the same header → `make clean` (delete `fs.img`) after changing `NDIRECT`.
- `kernel/fs.h`:
```c
#define NDIRECT 11
#define NINDIRECT (BSIZE / sizeof(uint))
#define NDINDIRECT (NINDIRECT * NINDIRECT)
#define MAXFILE (NDIRECT + NINDIRECT + NDINDIRECT)

// On-disk inode structure
struct dinode {
  short type;           // File type
  short major;          // Major device number (T_DEVICE only)
  short minor;          // Minor device number (T_DEVICE only)
  short nlink;          // Number of links to inode in file system
  uint size;            // Size of file (bytes)
  uint addrs[NDIRECT+2];   // Data block addresses
};
```
- `kernel/file.h` (in-memory inode): `uint addrs[NDIRECT+2];`
- `bmap()` in `kernel/fs.c` — add the doubly-indirect case after the singly-indirect one:
```c
  bn -= NINDIRECT;

  if(bn < NDINDIRECT){
    // level 1: doubly-indirect block
    if((addr = ip->addrs[NDIRECT+1]) == 0)
      ip->addrs[NDIRECT+1] = addr = balloc(ip->dev);
    bp = bread(ip->dev, addr);
    a = (uint*)bp->data;
    if((addr = a[bn / NINDIRECT]) == 0){
      a[bn / NINDIRECT] = addr = balloc(ip->dev);
      log_write(bp);
    }
    brelse(bp);

    // level 2: singly-indirect block
    bp = bread(ip->dev, addr);
    a = (uint*)bp->data;
    if((addr = a[bn % NINDIRECT]) == 0){
      a[bn % NINDIRECT] = addr = balloc(ip->dev);
      log_write(bp);
    }
    brelse(bp);
    return addr;
  }

  panic("bmap: out of range");
```
- `itrunc()` — free the doubly-indirect tree (add before `ip->size = 0;`):
```c
  if(ip->addrs[NDIRECT+1]){
    bp = bread(ip->dev, ip->addrs[NDIRECT+1]);
    a = (uint*)bp->data;
    for(j = 0; j < NINDIRECT; j++){
      if(a[j]){
        struct buf *bp2 = bread(ip->dev, a[j]);
        uint *a2 = (uint*)bp2->data;
        for(int k = 0; k < NINDIRECT; k++){
          if(a2[k])
            bfree(ip->dev, a2[k]);
        }
        brelse(bp2);
        bfree(ip->dev, a[j]);
      }
    }
    brelse(bp);
    bfree(ip->dev, ip->addrs[NDIRECT+1]);
    ip->addrs[NDIRECT+1] = 0;
  }
```
- `brelse` each buffer as soon as you're done — the buffer cache is small (`NBUF` = 30).
- `bigfile` output: `wrote 65803 blocks` → `bigfile done; ok` (takes a while).

##### Task 2 — Symbolic links (moderate)
**Q:** Add `symlink(char *target, char *path)`: creates a link at `path` that refers to the file named `target`. `open()` follows symlinks (recursively, up to a depth such as 10, fail on cycles) unless `O_NOFOLLOW` is given. The target need not exist. (Only `open` needs to follow links.)

**Ans:**
![MIT6S081_Lab9_symlink|700](../HW/Picture/MIT6S081_Lab9_symlink.png)
- Plumbing (like Lab 2): `SYS_symlink 22` in `kernel/syscall.h`, entry in `syscall.c`, `entry("symlink");` in `user/usys.pl`, prototype `int symlink(char*, char*);` in `user/user.h`, add `symlinktest` to `UPROGS`.
- `kernel/stat.h`: `#define T_SYMLINK 4   // Symbolic link`
- `kernel/fcntl.h`: `#define O_NOFOLLOW 0x800` (must not overlap the other `O_` bits).
- `sys_symlink` in `kernel/sysfile.c` — store the target path as the **data** of a new `T_SYMLINK` inode:
```c
uint64
sys_symlink(void)
{
  char target[MAXPATH], path[MAXPATH];
  struct inode *ip;

  if(argstr(0, target, MAXPATH) < 0 || argstr(1, path, MAXPATH) < 0)
    return -1;

  begin_op();
  ip = create(path, T_SYMLINK, 0, 0);   // returns locked inode
  if(ip == 0){
    end_op();
    return -1;
  }
  if(writei(ip, 0, (uint64)target, 0, strlen(target)) != strlen(target)){
    iunlockput(ip);
    end_op();
    return -1;
  }
  iunlockput(ip);
  end_op();
  return 0;
}
```
- `sys_open` — in the `else` branch (no `O_CREATE`), after `ilock(ip)` and before the `T_DIR` check, follow links:
```c
    ilock(ip);

    // follow symbolic links
    int depth = 0;
    while(ip->type == T_SYMLINK && !(omode & O_NOFOLLOW)){
      if(++depth > 10){                 // probably a cycle
        iunlockput(ip);
        end_op();
        return -1;
      }
      char target[MAXPATH];
      int len = readi(ip, 0, (uint64)target, 0, MAXPATH - 1);
      iunlockput(ip);
      if(len <= 0){
        end_op();
        return -1;
      }
      target[len] = 0;
      if((ip = namei(target)) == 0){    // target doesn't exist
        end_op();
        return -1;
      }
      ilock(ip);
    }

    if(ip->type == T_DIR && omode != O_RDONLY){
```
- Unlock the link's inode **before** `namei(target)` — `namei` locks inodes along the path, and holding one while locking another can deadlock (and the target may be the same inode).
- `symlinktest` (`testing symlinks: ok`, `testing concurrent symlinks: ok`) and `usertests` should pass.

> 💡 Hard link = another directory entry for the **same inode** (`nlink++`), can't cross devices or point to a missing file. Symlink = a **separate inode holding a path**, resolved at open time → can dangle, can cross file systems.
