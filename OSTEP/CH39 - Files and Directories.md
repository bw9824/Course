# Interlude: Files and Directories

> Context: CH36–38 covered storage devices. Now the OS abstraction on top: the **file system** — persistent storage virtualized as **files** and **directories**. Crux: how should the OS manage a persistent device — what are the APIs and what aspects of the implementation matter?

## 1. Files and Directories
| Abstraction | What it is | Low-level name |
|---|---|---|
| **File** | Linear array of bytes; the FS doesn't care what's inside | **inode number** (i-number) |
| **Directory** | List of (user-readable name, low-level name) pairs; entries point to files or other directories | Also an inode number |
- Nesting directories → a **directory tree** (hierarchy) starting at the **root** `/`. **Absolute pathname**: `/foo/bar.txt`.
- Names with a **type** suffix (`.c`, `.jpg`) are just convention.

![OSTEP_CH39_dir_tree|600](Picture/OSTEP_CH39_dir_tree.png)

> 💡 **Think carefully about naming**: in UNIX, the directory tree gives one unified name space for files, devices, pipes, even processes (`/proc`).

## 2. Creating Files
```c
int fd = open("foo", O_CREAT|O_WRONLY|O_TRUNC, S_IRUSR|S_IWUSR);
```
| Flag | Meaning |
|---|---|
| `O_CREAT` | Create the file if it doesn't exist |
| `O_WRONLY` | Open for writing only |
| `O_TRUNC` | If it exists, truncate it to 0 bytes |
| `S_IRUSR \| S_IWUSR` | Permissions: owner can read and write |
- Older: `creat("foo")` = `open` with `O_CREAT|O_WRONLY|O_TRUNC` (Ken Thompson's one regret: he'd spell it with an "e").
- **File descriptor**: a small integer, **private per process**, a **capability** to perform operations. xv6 keeps them in `struct proc`: `struct file *ofile[NOFILE];`.

## 3. Reading and Writing Files
```
prompt> strace cat foo
...
open("foo", O_RDONLY|O_LARGEFILE)   = 3
read(3, "hello\n", 4096)             = 6
write(1, "hello\n", 6)               = 6
hello
read(3, "", 4096)                    = 0      ← 0 = end of file
close(3)                             = 0
...
```
- fds **0, 1, 2** are already open (stdin, stdout, stderr) → the first `open()` returns **3**.

> 💡 **Use strace** (and similar tools: dtruss on macOS, truss): trace every system call a program makes, with arguments and return values.

## 4. Reading and Writing, But Not Sequentially
```c
off_t lseek(int fildes, off_t offset, int whence);
```
| `whence` | New offset |
|---|---|
| `SEEK_SET` | `offset` bytes |
| `SEEK_CUR` | current + `offset` |
| `SEEK_END` | file size + `offset` |
- Each open file has a **current offset**: updated implicitly by `read`/`write` of N bytes (offset += N), or explicitly by `lseek`.

### The open file table
```c
struct file {
    int ref;
    char readable;
    char writable;
    struct inode *ip;
    uint off;
};
struct {
    struct spinlock lock;
    struct file file[NFILE];
} ftable;   // system-wide open file table (xv6)
```
| Example | Offsets |
|---|---|
| 300-byte file, 100-byte reads | offset 0 → 100 → 200 → 300; next read returns **0** (EOF) |
| Same file opened twice (fd 3, fd 4) | Two entries (OFT[10], OFT[11]) → **independent** offsets |
| `lseek(fd, 200, SEEK_SET)` then `read(fd, buf, 50)` | Offset ends at **250** |

> ⚠️ **`lseek()` does not perform a disk seek** — it only changes a variable in OS memory. (A disk seek happens later only if the next read/write needs a far-away block.)

## 5. Shared File Table Entries: fork() and dup()
![OSTEP_CH39_open_file_table|750](Picture/OSTEP_CH39_open_file_table.png)
```c
// fork-seek.c (Fig 39.2)
int fd = open("file.txt", O_RDONLY);
assert(fd >= 0);
int rc = fork();
if (rc == 0) {
    rc = lseek(fd, 10, SEEK_SET);
    printf("child: offset %d\n", rc);
} else if (rc > 0) {
    (void) wait(NULL);
    printf("parent: offset %d\n", (int) lseek(fd, 0, SEEK_CUR));
}
```
```
child: offset 10
parent: offset 10
```
- After `fork()`, parent and child **share** the open file table entry (refcnt = 2) → a shared offset (Fig 39.3).
```c
// dup.c (Fig 39.4)
int fd = open("README", O_RDONLY);
assert(fd >= 0);
int fd2 = dup(fd);
// now fd and fd2 can be used interchangeably
```
- `dup()` / `dup2()` / `dup3()`: a new fd for the **same** open file — useful for shell **redirection**.

## 6. Writing Immediately with fsync()
- `write()` is normally **buffered** in memory for a while (5–30 s) for performance.
- **`fsync(fd)`**: force all **dirty** data of that file to disk, return when done.
```c
int fd = open("foo", O_CREAT|O_WRONLY|O_TRUNC, S_IRUSR|S_IWUSR);
assert(fd > -1);
int rc = write(fd, buffer, size);
assert(rc == size);
rc = fsync(fd);
assert(rc == 0);
```
- For a **newly created** file you should also `fsync()` the **directory** that contains it, so the directory entry is durable.

## 7. Renaming Files
- `rename(old, new)` is **atomic** with respect to crashes: you end up with either the old name or the new name.
```c
// editor pattern: update a file atomically
int fd = open("foo.txt.tmp", O_WRONLY|O_CREAT|O_TRUNC, S_IRUSR|S_IWUSR);
write(fd, buffer, size);   // write out new version of file
fsync(fd);
close(fd);
rename("foo.txt.tmp", "foo.txt");
```

## 8. Getting Information About Files: stat() (Fig 39.5)
```c
struct stat {
    dev_t     st_dev;      // ID of device containing file
    ino_t     st_ino;      // inode number
    mode_t    st_mode;     // protection
    nlink_t   st_nlink;    // number of hard links
    uid_t     st_uid;      // user ID of owner
    gid_t     st_gid;      // group ID of owner
    dev_t     st_rdev;     // device ID (if special file)
    off_t     st_size;     // total size, in bytes
    blksize_t st_blksize;  // blocksize for filesystem I/O
    blkcnt_t  st_blocks;   // number of blocks allocated
    time_t    st_atime;    // time of last access
    time_t    st_mtime;    // time of last modification
    time_t    st_ctime;    // time of last status change
};
```
- This **metadata** lives in the file's **inode**.

## 9. Removing Files
- `rm` calls **`unlink()`** — "unlink" because it removes a **link** between a name and an inode (see hard links).

## 10. Directories
| Operation | Notes |
|---|---|
| `mkdir("foo", 0777)` | New directory starts with two entries: **`.`** (itself) and **`..`** (parent) |
| Reading: `opendir()`, `readdir()`, `closedir()` | You can't **write** a directory directly — it's FS metadata; only via create/delete/rename |
| `rmdir()` | Only if the directory is **empty** (just `.` and `..`) |
```c
struct dirent {
    char           d_name[256];  // filename
    ino_t          d_ino;        // inode number
    off_t          d_off;        // offset to the next dirent
    unsigned short d_reclen;     // length of this record
    unsigned char  d_type;       // type of file
};
```

> ⚠️ **Be wary of powerful commands**: `rm -rf *` from the root directory deletes everything.

## 11. Hard Links vs Symbolic Links
![OSTEP_CH39_links|700](Picture/OSTEP_CH39_links.png)
```
prompt> echo hello > file
prompt> ln file file2          # link(): another name for the SAME inode
prompt> ls -i file file2
67158084 file
67158084 file2
```
- Creating a file = (1) make an **inode**, (2) **link** a name to it in a directory.
- The inode keeps a **reference count (link count)**; `unlink()` decrements it; at **0** the inode and data blocks are freed.
- Hard links can't point to **directories** (could create cycles) or to files on **other file systems** (inode numbers are only unique within one FS).

```
prompt> ln -s file file2       # symbolic (soft) link
prompt> ls -al
-rw-r----- 1 remzi remzi 6 May 3 19:10 file
lrwxrwxrwx 1 remzi remzi 4 May 3 19:10 file2 -> file
```
- A symlink is a **different file type** (`l`) whose data is the **pathname** of the target → size = path length (4 bytes for "file").
- Remove the target → **dangling reference**.

## 12. Permission Bits and Access Control Lists
```
prompt> ls -l foo.txt
-rw-r--r-- 1 remzi wheel 0 Aug 24 16:29 foo.txt
```
| Field | Meaning |
|---|---|
| 1st char | Type: `-` file, `d` directory, `l` symlink |
| Next 9 | **owner / group / other** × **r w x** |
- Change with `chmod` (e.g., `chmod 600 foo.txt` → owner rw only).
- Directory `x` bit = may **`cd`** into it (with `w`, create files there).
- **ACLs** (e.g., AFS): explicit per-user/group lists, more expressive.

> 💡 **Superuser for file systems**: root can access any file regardless of permissions — powerful and dangerous.

> ⚠️ **Be wary of TOCTTOU** (Time Of Check To Time Of Use): a privileged program checks a file, then uses it; in between, an attacker swaps it (e.g., replaces it with a symlink to `/etc/passwd`). Mitigations: `O_NOFOLLOW`, transactional file systems.

## 13. Making and Mounting a File System
- **`mkfs`**: write an empty file system (root directory) onto a device/partition, e.g., `mkfs -t ext3 /dev/sda1`.
- **`mount`**: attach that file system at a **mount point** in the existing tree → one unified hierarchy.
```
prompt> mount -t ext3 /dev/sda1 /home/users
prompt> ls /home/users/
a b
```

> 💡 **mmap() and persistent memory**: `mmap()` maps a file into the address space; with persistent memory, loads/stores to the mapping persist directly.

## 14. Key File System Terms
| Term | Meaning |
|---|---|
| File | Array of bytes, with an inode number |
| Directory | Collection of (name, inode number) tuples |
| File descriptor | Per-process integer used to access a file |
| Open file table | System-wide entries: offset, permissions, ref count |
| Hard link / symbolic link | Another name for an inode / a file containing a path |
| `fsync()` | Force data to persistent storage |
