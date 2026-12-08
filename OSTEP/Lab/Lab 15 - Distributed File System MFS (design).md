# Lab 15 – Distributed File System, MFS over UDP (design notes)

> **Context.** OSTEP projects `filesystems-distributed` (on-disk format = **LFS**, CH43) and `filesystems-distributed-ufs` (on-disk format = **vsfs/UFS**, CH40 + the provided `mkfs.c`/`ufs.h`). Both build a **UDP file server** plus a client library `libmfs.so` implementing `mfs.h`, in the style of NFS (CH49). Per the plan, only the question and the design are recorded here.

---

## 1. The assignment (the "question")
```c
int MFS_Init(char *hostname, int port);
int MFS_Lookup(int pinum, char *name);              // inum of name in dir pinum, or -1
int MFS_Stat(int inum, MFS_Stat_t *m);              // type + size
int MFS_Write(int inum, char *buffer, int block);   // write one 4 KB block (index 0..13)
int MFS_Read(int inum, char *buffer, int block);    // read one 4 KB block (files or dirs)
int MFS_Creat(int pinum, int type, char *name);     // create file/dir (ok if it already exists)
int MFS_Unlink(int pinum, char *name);              // remove (dir must be empty; ok if absent)
int MFS_Shutdown();                                 // server: fsync + exit
```
| Rule | Detail |
|---|---|
| Server | `server [port] [fs-image]`. Single-threaded UDP loop: receive → apply → **`fsync`** → reply |
| Client | Each call sends one request and waits for the reply. **Timeout 5 s and retry** (lost packets are expected) |
| Limits | 4 KB blocks, 4096 inodes, 14 direct pointers per inode (max file 56 KB), 32-byte dirents (28-byte name + `int inum`, −1 = unused) |

---

## 2. Protocol design
```c
typedef struct {
    int  op;            // INIT, LOOKUP, STAT, WRITE, READ, CREAT, UNLINK, SHUTDOWN
    int  inum, block, type;
    char name[28];
    char data[4096];    // WRITE payload
} msg_t;                // request

typedef struct {
    int  rc;            // result / -1
    MFS_Stat_t stat;
    char data[4096];    // READ payload
} reply_t;
```
- **Idempotency** (the key NFS idea, CH49): every request carries the full state (inode number, block index, data), so a **retried** request gives the same result. `Creat` of an existing name returns success, and `Unlink` of a missing name returns success. That's why the client can safely retry after a timeout.
- **Client retry loop**: `sendto` → `select()` with a 5 s timeout → if it times out, resend. A real implementation would also add a sequence number to drop late duplicate replies.
- **Durability**: the server replies only **after** `fsync()`. The client may assume the update is on disk (a write-through server, like NFSv2).

---

## 3. On-disk design A: log-structured (`filesystems-distributed`)
```
[ checkpoint region | log ... ]
CR  = { int log_end;  int imap_piece[256]; }     // 4096 inodes / 16 per piece
inode = { int size; int type; int ptr[14]; }      // ptr = disk address or -1
imap piece = int addr[16]                         // inode -> disk address
```
| Operation | Appended to the log | Then |
|---|---|---|
| `Write(inum, blk)` | new data block, new inode (ptr[blk], size), new imap piece | update the CR (`log_end`, `imap_piece[inum/16]`), `fsync` |
| `Creat` | parent dir block (new entry), parent inode, new inode (+ `.`/`..` block for a dir), imap piece(s) | update the CR |
| `Unlink` | parent dir block (entry → −1), parent inode, imap piece with the entry set to −1 | update the CR |
- **Startup**: read the CR and then load all imap pieces into memory (a cached imap, as in LFS). Lookups are then O(1) without scanning the log.
- No cleaner is required: the log just grows.

## 4. On-disk design B: vsfs/UFS (`filesystems-distributed-ufs`)
```
[ superblock | inode bitmap | data bitmap | inode table | data region ]   (layout from the provided mkfs)
```
| Operation | Updates in place |
|---|---|
| `Write` | allocate a data block if `ptr[blk]` is unused (data bitmap), write the data, update the inode size/pointer |
| `Creat` | allocate an inode (inode bitmap), init it (dir: allocate a block with `.` and `..`), add an entry in the parent (allocate a new dir block if the current ones are full) |
| `Unlink` | check that a dir is empty (only `.` `..`), free its blocks + inode in the bitmaps, set the parent entry's inum to −1 |
- **Crash consistency**: these are multi-block in-place updates, so a crash can leave inconsistencies (CH42). Simple mitigation: order the writes (data → inode → bitmap/entry), then `fsync`. A journal would be the full solution.

---

## 5. Validation (both versions)
| Check | Return −1 when |
|---|---|
| `Lookup` / `Creat` / `Unlink` | `pinum` invalid or not a directory; name longer than 27 chars |
| `Read` / `Write` | invalid inum; `block` ∉ [0, 13]; `Write` to a directory |
| `Unlink` | the directory isn't empty |
Test plan: create a nested tree, write and read back 14 blocks, unlink, then restart the server on the same image (persistence). Also drop packets with a lossy UDP wrapper (retries and idempotency).
