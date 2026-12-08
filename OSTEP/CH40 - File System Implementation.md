# File System Implementation

> Context: CH39 showed the file system **API**; now build one. **vsfs** (Very Simple File System) is a simplified UNIX file system. Crux: how to build a simple FS — what structures are on disk, what do they track, and how are they accessed? A file system is **pure software** (no special hardware).

## 1. The Way to Think
| Aspect | Question |
|---|---|
| **Data structures** | What on-disk structures organize data and metadata? (arrays of blocks, trees...) |
| **Access methods** | How do `open()`, `read()`, `write()` map onto those structures? |

> 💡 **Mental models**: understanding these two aspects is how you understand any file system.

## 2. Overall Organization
![OSTEP_CH40_vsfs_layout|750](Picture/OSTEP_CH40_vsfs_layout.png)
- Disk divided into **blocks** of **4KB** (sectors are 512B). Tiny example: **64 blocks**.

| Region | Blocks | Contents |
|---|---|---|
| **S** — Superblock | 0 | FS info: number of inodes and data blocks, where the inode table begins, a **magic number** identifying the FS type |
| **i** — Inode bitmap | 1 | 1 bit per inode: 0 free, 1 in use |
| **d** — Data bitmap | 2 | 1 bit per data block |
| **I** — Inode table | 3–7 | 5 blocks × 16 inodes (256 bytes each) = **80 inodes** max |
| **D** — Data region | 8–63 | **56** data blocks of user data |
- **Mounting**: the OS reads the superblock first to initialize parameters, then attaches the volume.

## 3. File Organization: The Inode
- **Inode** (index node) holds a file's **metadata**; referred to by its **i-number**.
- Location is computed directly (superblock at 0KB, inode bitmap 4KB, data bitmap 8KB, inode table at 12KB):
```
blk    = (inumber * sizeof(inode_t)) / blockSize;
sector = ((blk * blockSize) + inodeStartAddr) / sectorSize;
```
- **Inode 32**: 32 × 256 = 8192 = 8KB into the table → 12KB + 8KB = **20KB** → sector (20 × 1024) / 512 = **40**.

### Simplified ext2 inode (Fig 40.1)
| Size (bytes) | Name | What is this inode field for? |
|---|---|---|
| 2 | mode | Can this file be read/written/executed? |
| 2 | uid | Who owns this file? |
| 4 | size | How many bytes are in this file? |
| 4 | time | What time was this file last accessed? |
| 4 | ctime | What time was this file created? |
| 4 | mtime | What time was this file last modified? |
| 4 | dtime | What time was this inode deleted? |
| 2 | gid | Which group does this file belong to? |
| 2 | links_count | How many hard links are there to this file? |
| 4 | blocks | How many blocks have been allocated to this file? |
| 4 | flags | How should ext2 use this inode? |
| 4 | osd1 | An OS-dependent field |
| 60 | block | A set of disk pointers (15 total) |
| 4 | generation | File version (used by NFS) |
| 4 | file_acl | A new permissions model beyond mode bits |
| 4 | dir_acl | Called access control lists |

### The multi-level index
![OSTEP_CH40_inode_index|750](Picture/OSTEP_CH40_inode_index.png)
| Pointers | Max file size (4KB blocks, 4-byte pointers → 1024 per block) |
|---|---|
| 12 **direct** | 12 × 4KB = **48KB** |
| + 1 **indirect** (a block of 1024 pointers) | (12 + 1024) × 4KB = **4144KB** |
| + 1 **double indirect** (1024 × 1024 more blocks) | just over **4GB** |
| + triple indirect | ~4TB |
- An **imbalanced tree** — because **most files are small**.

### File system measurement summary (Fig 40.2)
| Finding | |
|---|---|
| Most files are small | ~2KB is the most common size |
| Average file size is growing | Almost 200KB on average |
| Most bytes are stored in large files | A few big files use most space |
| File systems contain lots of files | Almost 100K on average |
| File systems are roughly half full | Even as disks grow |
| Directories are typically small | Many have few entries; most have 20 or fewer |

> 💡 **Consider extent-based approaches**: an **extent** = disk pointer + length (in blocks). Fewer metadata entries, needs contiguous free space (ext4, XFS).

> 💡 **Linked-based approaches**: each data block points to the next. Random access is slow → keep the next-pointers in an in-memory table → **FAT** (File Allocation Table, DOS). No inodes → no hard links.

## 4. Directory Organization
| inum | reclen | strlen | name |
|---|---|---|---|
| 5 | 12 | 2 | . |
| 2 | 12 | 3 | .. |
| 12 | 12 | 4 | foo |
| 13 | 12 | 4 | bar |
| 24 | 36 | 28 | foobar_is_a_pretty_longname |
- A directory is a **special file** (inode type = directory) whose data blocks hold (name, inode number) entries; `strlen` includes the terminating null.
- Deleting a file: set inum to **0** (reserved); **reclen** lets a new entry reuse old space.
- XFS stores directories as **B-trees** → fast lookup in large directories.

## 5. Free Space Management
- vsfs uses two **bitmaps** (inodes, data blocks). Others: free lists, B-trees (XFS).
- **Pre-allocation**: ext2/ext3 look for a run of free blocks (e.g., 8) when a file is created → contiguous data, better performance.

## 6. Access Paths: Reading a File From Disk
- `open("/foo/bar", O_RDONLY)` must find the inode of `bar` by **traversing the pathname**:
  1. Read the **root inode** (well-known i-number **2** in most UNIX FSs).
  2. Read root's data blocks → find entry `foo` → its inode number.
  3. Read foo's inode → foo's data → find `bar` → read bar's inode.
  4. Permission check → allocate an fd in the per-process open-file table → return it.
- `read()`: read the inode (find the block), read the data block, **write the inode** (last-access time), update the offset.

### File read timeline (Fig 40.3)
| | data bitmap | inode bitmap | root inode | foo inode | bar inode | root data | foo data | bar data[0] | bar data[1] | bar data[2] |
|---|---|---|---|---|---|---|---|---|---|---|
| `open(bar)` | | | read | | | read | | | | |
| | | | | read | | | read | | | |
| | | | | | read | | | | | |
| `read()` | | | | | read | | | read | | |
| | | | | | write | | | | | |
| `read()` | | | | | read | | | | read | |
| | | | | | write | | | | | |
| `read()` | | | | | read | | | | | read |
| | | | | | write | | | | | |
- I/Os on open are **proportional to the path length**; large directories may need several block reads.

> 💡 **Reads don't access allocation structures**: bitmaps are only consulted when **allocating**.

## 7. Writing a File to Disk
### File creation timeline (Fig 40.4): create `/foo/bar` + three 4KB writes
| | data bitmap | inode bitmap | root inode | foo inode | bar inode | root data | foo data | bar data[0] | bar data[1] | bar data[2] |
|---|---|---|---|---|---|---|---|---|---|---|
| `create(/foo/bar)` | | | read | | | read | | | | |
| | | | | read | | | read | | | |
| | | read | | | | | | | | |
| | | write | | | | | write | | | |
| | | | | | read | | | | | |
| | | | | | write | | | | | |
| | | | | write | | | | | | |
| `write()` | read | | | | read | | | | | |
| | write | | | | | | | write | | |
| | | | | | write | | | | | |
| `write()` | read | | | | read | | | | | |
| | write | | | | | | | | write | |
| | | | | | write | | | | | |
| `write()` | read | | | | read | | | | | |
| | write | | | | | | | | | write |
| | | | | | write | | | | | |
- **Create** ≈ **10 I/Os** (walk path, read/write inode bitmap, write new inode, write directory data, update directory inode; more if the directory grows).
- Each **allocating write** ≈ **5 I/Os**: read + write data bitmap, read + write inode, write the data block.
- Crux: how to reduce file-system I/O costs?

## 8. Caching and Buffering
### Reads: caching
- Old: a **fixed-size cache** (~**10%** of memory) at boot → **static partitioning** → may waste memory.
- Modern: a **unified page cache** shared by virtual-memory pages and file-system pages → **dynamic partitioning**.
- First open of a deep path may cause many I/Os; later opens of the same file hit the cache.

> 💡 **Static vs dynamic partitioning**: static is predictable and isolates users; dynamic gets better utilization but is more complex.

### Writes: buffering (delay 5–30 s)
| Benefit | Example |
|---|---|
| **Batch** updates | Several inode-bitmap updates → one I/O |
| **Schedule** I/Os better | Reorder/merge pending writes |
| **Avoid** writes | A file created then deleted never hits disk |
- Risk: a crash loses buffered updates → **durability vs performance** trade-off. Apps that care (databases) use `fsync()`, **direct I/O**, or the **raw disk** interface.

> 💡 **Understand the durability/performance trade-off**: decide how much data loss your app can tolerate.

## 9. Summary
| Structure | Role |
|---|---|
| Superblock | FS-wide parameters |
| Bitmaps | Free/used inodes and data blocks |
| Inode table | Per-file metadata + block pointers (multi-level index) |
| Directories | Files mapping names → inode numbers |
| Page cache / write buffering | Hide disk latency |
