# Locality and The Fast File System (FFS)

> Context: vsfs (CH40) mirrors the **old UNIX file system** (Ken Thompson): simple, but it delivered only **2% of disk bandwidth**. The problem: it treated the disk like **random-access memory**, scattering related data. Crux: how to organize on-disk data to improve performance — what allocation policies are needed? **FFS** (Berkeley, McKusick et al.) made the FS **disk aware** while keeping the same API.

## 1. The Problem: Poor Performance
```
Old UNIX FS:  | S | Inodes | Data ......................................... |
```
| Problem | Effect |
|---|---|
| Inodes far from their data | A seek between the inode and the data on every access |
| **Fragmentation** of the free list | A new file's blocks are scattered |
| Small block size (**512 bytes**) | Little internal waste, but many positioning operations per byte transferred |
```
A1 A2 B1 B2 C1 C2 D1 D2   → delete B and D →   A1 A2 __ __ C1 C2 __ __
new file E (4 blocks):     A1 A2 E1 E2 C1 C2 E3 E4      ← E not contiguous
```
- **Defragmentation** tools later reorganize data to fix this.

## 2. FFS: Disk Awareness Is the Solution
- Keep the same interface (`open()`, `read()`, `write()`...), change the **on-disk structures and allocation policies**.

## 3. Organizing Structure: The Cylinder Group
- **Cylinder**: the set of tracks at the same distance from the center, across all surfaces. FFS groups **N consecutive cylinders** into a **cylinder group**.
- Modern FSs (ext2/3/4) don't know geometry → use **block groups** (consecutive ranges of the disk's address space).

![OSTEP_CH41_cylinder_groups|800](Picture/OSTEP_CH41_cylinder_groups.png)
| Per group | Purpose |
|---|---|
| **Superblock copy** | Can still mount if one copy is corrupted |
| **Inode bitmap**, **data bitmap** | Free-space tracking within the group |
| **Inodes**, **data blocks** | Files placed in a group stay near each other |
- Accessing two files in the same group → short seeks.

> 💡 **FFS file creation**: creating one file updates at least the inode bitmap, the new inode, the parent directory's data block and the parent's inode (and maybe the data bitmap) → keeping them in one group keeps those writes close.

## 4. Policies: How to Allocate Files and Directories
- Mantra: **keep related stuff together** (and, corollary, keep unrelated stuff far apart).
| Object | Policy |
|---|---|
| **Directories** | Find a group with a **low number of allocated directories** (balance) and a **high number of free inodes** (room for files) |
| **Files** | (1) Data blocks in the **same group as the inode**; (2) files in the **same group as their directory** |
- Example: `/a/c`, `/a/d`, `/a/e`, `/b/f` → the files of `/a` share a group with `/a`; `/b` and `f` go to a different group.

## 5. Measuring File Locality (Fig 41.1)
- SEER traces: measure the **path difference** in the directory tree between consecutive file opens.
| Distance | Share of opens |
|---|---|
| 0 (same file as before) | ~**7%** |
| 0 or 1 (same file or same directory) | nearly **40%** |
| 2 (e.g., `proj/src/foo.c` then `proj/obj/foo.o`) | ~**25%** |
- A random trace shows much less locality → real workloads **do** have namespace locality, which FFS exploits.

## 6. The Large-File Exception
- One big file would fill its whole group → related files can't be placed nearby.
- FFS: put the first **12 direct blocks** in the inode's group; each following **chunk** (each indirect block's worth, i.e. 4MB with 4KB blocks) goes to a **different group**.
- Cost: a seek between chunks → **amortize** it with large chunks.

![OSTEP_CH41_amortization|650](Picture/OSTEP_CH41_amortization.png)
| Goal (10 ms positioning, 40 MB/s peak) | Chunk size needed |
|---|---|
| 50% of peak | **409.6 KB** |
| 90% of peak | **3.69 MB** |
| 99% of peak | **39.6 MB** |
- Disks transfer rates improve faster than seek times → chunks must keep getting bigger.

## 7. A Few Other Things About FFS
| Innovation | Purpose |
|---|---|
| **Sub-blocks** (512B) | Small files don't waste a whole 4KB block; once a file reaches 4KB, its sub-blocks are copied into a full block. Mostly avoided by having libc **buffer** writes into 4KB chunks |
| **Parameterized placement** (Fig 41.3) | Lay out blocks skipping every other one, so the next sequential block arrives under the head after the previous one is processed (otherwise you miss it and wait a full rotation). Modern disks read whole tracks into a **track buffer** instead |
| **Long file names** | Beyond the old 8-character limit |
| **Symbolic links** | Introduced by FFS |
| **Atomic `rename()`** | Introduced by FFS |

> 💡 **Make the system usable**: the usability features (long names, symlinks, atomic rename) helped FFS get adopted as much as its performance did.

## 8. Summary
- FFS treats the disk like a disk: **cylinder/block groups**, allocation policies that place related files together, and an exception for large files. Its ideas live on in ext2/3/4.
