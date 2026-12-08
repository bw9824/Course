# Crash Consistency: FSCK and Journaling

> Context: File-system structures (CH40) must survive **power loss** and **system crashes**. An update usually touches several structures, but the disk commits writes **one at a time** → a crash in between leaves the on-disk state **inconsistent**. Crux: how to update the disk despite crashes? Solutions: **fsck** (fix afterwards), **journaling / write-ahead logging** (ext3/4, NTFS, XFS, JFS), and others (soft updates, copy-on-write, backpointers, optimistic).

## 1. A Detailed Example
- Append **one 4KB data block** to an existing file → three writes:
| Structure | Old | New |
|---|---|---|
| Inode **I[v2]** | 1 data pointer, size 1 | Pointer to new block **5**, size 2 |
| Data bitmap **B[v2]** | block 5 free | block 5 allocated |
| Data block **Db** | — | The new data |

![OSTEP_CH42_crash_scenarios|750](Picture/OSTEP_CH42_crash_scenarios.png)

### Crash scenarios
| What reached the disk | Result |
|---|---|
| Only **Db** | Data on disk but no inode points to it, bitmap says free → **as if the write never happened** (fine for FS consistency, user lost data) |
| Only **I[v2]** | Inode points to block 5 holding **garbage**; bitmap says free → **inconsistency** between inode and bitmap |
| Only **B[v2]** | Bitmap says block 5 used, but no inode points to it → **space leak** |
| **I[v2] + B[v2]** | Metadata consistent, but block 5 contains **garbage** |
| **I[v2] + Db** | Inode points to correct data, but bitmap says free → **inconsistency** |
| **B[v2] + Db** | Bitmap allocated, data written, but no inode knows → block lost |
- **Crash-consistency problem**: we want to move the FS **atomically** from one consistent state to the next, but the disk only does one write at a time.

## 2. Solution #1: The File System Checker (fsck)
- Let inconsistencies happen; run **fsck** before mounting after a crash. It scans everything:
| Check | What it does |
|---|---|
| **Superblock** | Sanity checks (e.g., FS size > blocks allocated); may use a backup copy |
| **Free blocks** | Scan inodes, indirect blocks, ... → rebuild the **bitmaps** (trust the inodes) |
| **Inode state** | Valid type field? Clear suspicious inodes |
| **Inode links** | Walk the whole directory tree, recount references → fix **link counts**; allocated inode with no directory entry → move to **`lost+found`** |
| **Duplicates** | Two inodes pointing to the same block → clear the bad inode or copy the block |
| **Bad blocks** | Pointers outside the valid range → clear them |
| **Directory checks** | `.` and `..` are the first entries, every inode referenced is allocated, no directory linked twice |
- ❌ **Too slow**: time proportional to the **whole disk** — minutes to hours on large RAIDs; like "dropping your keys in the bedroom and searching the whole house".
- ❌ Can't fix the "I + B written, Db garbage" case (metadata looks fine).

## 3. Solution #2: Journaling (Write-Ahead Logging)
- Before updating structures **in place**, first write a note describing the update to a **log** (**journal**) at a known location. After a crash, look at the note and **redo** the update. Borrowed from databases.
```
ext3 layout:  | Super | Journal | Group 0 | Group 1 | ... | Group N |
```

### Data journaling
```
Journal:  | TxB | I[v2] | B[v2] | Db | TxE |
```
| Block | Contents |
|---|---|
| **TxB** | Transaction begin: **transaction ID**, final addresses of I[v2], B[v2], Db |
| middle blocks | Exact contents of the blocks → **physical logging** (vs **logical logging**: a compact description, e.g., "append Db to file X") |
| **TxE** | Transaction end (**commit**), with the same transaction ID |
- Then **checkpoint**: write I[v2], B[v2], Db to their final locations.

### Writing the journal safely
- Issuing all five blocks at once is unsafe: the disk may **reorder** them — TxB, TxE and I[v2] written, Db not → replay copies **garbage**.
- Protocol:

![OSTEP_CH42_journal|800](Picture/OSTEP_CH42_journal.png)
1. **Journal write**: TxB + contents (metadata and data); **wait** for completion.
2. **Journal commit**: write TxE (one **512-byte sector** → atomic); **wait**.
3. **Checkpoint**: write the updates to their final on-disk locations.
4. **Free**: later, mark the transaction free in the **journal superblock**.

> 💡 **Forcing writes to disk**: disks with write caches may report "done" before data is on the platter and reorder writes → use **write barriers** / cache flushes (some disks ignore them to look fast!).

> 💡 **Optimizing log writes** (Prabhakaran et al., in ext4): put a **checksum** of the transaction in TxB/TxE → write all blocks at once without waiting; on recovery, a checksum mismatch → discard the transaction. Saves a rotation.

### Recovery
- Scan the log: transactions **with** a valid TxE are **replayed** in order (**redo logging**); those without TxE are skipped (the update never happened).
- Replaying a transaction twice is harmless (the same blocks are rewritten). Recovery is fast: only the log is scanned.

### Batching log updates
- Creating two files in the same directory updates the same inode bitmap, directory inode and directory data twice → buffer all updates in one **global transaction** and commit it periodically (e.g., every **5 seconds**) → each block hits the log once.

### Making the log finite
- The log is **circular**; once a transaction is checkpointed, its space can be **freed** by updating the **journal superblock** (which records the oldest and newest live transactions).

### Metadata (ordered) journaling
- Data journaling writes **every data block twice** → halves write bandwidth for big writes.
- **Ordered mode** (ext3 default; NTFS, XFS): journal **only metadata**:
```
Journal:  | TxB | I[v2] | B[v2] | TxE |       Db → written to its final location
```
1. **Data write**: write Db to its final location; (can be issued together with step 2, but must complete before step 3).
2. **Journal metadata write**: TxB + metadata; wait.
3. **Journal commit**: TxE; wait.
4. **Checkpoint metadata** to final locations.
5. **Free**.
- Rule: **write the pointed-to object before the object that points to it** → an inode never points to garbage.
- **Unordered / writeback mode**: data written any time → metadata may point to garbage after a crash.

### Tricky case: block reuse
- A directory `foo` gets a block (directory data is **metadata** → journaled); `foo` is deleted; the block is reused for a new **user file** (data, **not** journaled). Crash → replay rewrites the **old directory contents** over the user's data.
- ext3 fix: **revoke records** — deleting a directory writes a revoke record; replay skips revoked blocks.

### Timelines (Figs 42.1, 42.2)
| Data journaling | Metadata (ordered) journaling |
|---|---|
| TxB + contents issued together, complete in any order | TxB + metadata issued; **data** write issued too |
| TxE issued only after they complete | TxE issued only after **all** (incl. data) complete |
| Checkpoint (metadata + data) after TxE commits | Checkpoint (metadata only) after TxE commits |

## 4. Solution #3: Other Approaches
| Approach | Idea |
|---|---|
| **Soft Updates** (Ganger & Patt, FFS) | Carefully **order** every write so the on-disk state is never inconsistent (e.g., data before inode). Complex: needs detailed FS knowledge |
| **Copy-On-Write (COW)** (ZFS, LFS) | Never overwrite in place; write new versions to unused locations, then flip a root pointer |
| **Backpointer-Based Consistency** (BBC) | Each data block points back to its inode; consistent if forward and back pointers agree |
| **Optimistic Crash Consistency** | Issue as many writes as possible; use **transaction checksums** and **asynchronous durability notification** |

## 5. Summary
| Approach | Recovery time | Cost during normal operation |
|---|---|---|
| fsck | Proportional to **disk size** (slow) | None |
| Data journaling | Proportional to **log size** (fast) | Every block written twice |
| Ordered (metadata) journaling | Fast | Metadata written twice; data ordering constraint |
