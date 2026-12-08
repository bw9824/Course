# Sun's Network File System (NFS)

> Context: First use of client/server computing in the book: a **distributed file system**. Clients access files stored on a **server** over the network (Fig 49.1). Benefits: easy **sharing** across machines, centralized **administration** (backups), **security** (servers in a locked room). Crux: how to build a distributed file system — and how to define a **stateless** file protocol? Sun's **NFS** (NFSv2) was an **open protocol** that many vendors implemented.

## 1. A Basic Distributed File System
![OSTEP_CH49_nfs_arch|750](Picture/OSTEP_CH49_nfs_arch.png)
- **Transparent**: applications use the normal `open()`, `read()`, `write()`, `close()`; the **client-side file system** turns them into messages to the **file server**.
```c
// Fig 49.3: client code reading from a file
char buffer[MAX];
int fd = open("/foo", O_RDONLY);   // get descriptor "fd"
read(fd, buffer, MAX);             // read MAX from foo (via "fd")
read(fd, buffer, MAX);             // read MAX again
...
read(fd, buffer, MAX);             // read MAX again
close(fd);                         // close file
```

> 💡 **Innovation breeds innovation**: to plug NFS in, Sun added the **VFS / vnode** interface to the kernel, so many file systems can coexist — still used today.

## 2. Focus: Simple and Fast Server Crash Recovery
- NFSv2's main design goal.
- A **stateful** protocol (e.g., the server remembers that fd 2 means file `foo` and its offset) breaks on crashes: a rebooted server has forgotten the state; a crashed client leaves state on the server that is never cleaned up.

> 💡 **Why servers crash**: power outages, software bugs (millions of lines of code), memory leaks, network partitions (looks like a crash to clients).

## 3. Key to Fast Crash Recovery: Statelessness
- **Stateless**: the server keeps **no information about clients** (no open files, no offsets). Every request carries **everything needed** to complete it.
- **File handle** — names the file or directory in every request:
| Part | Purpose |
|---|---|
| **Volume identifier** | Which file system (a server may export several) |
| **Inode number** | Which file in that file system |
| **Generation number** | Incremented when an inode is reused → an old handle can't access the new file |

## 4. The NFSv2 Protocol (Fig 49.4)
| Message | Arguments | Returns |
|---|---|---|
| `NFSPROC_GETATTR` | file handle | attributes |
| `NFSPROC_SETATTR` | file handle, attributes | — |
| `NFSPROC_LOOKUP` | directory file handle, name of file/dir to look up | file handle |
| `NFSPROC_READ` | file handle, offset, count | data, attributes |
| `NFSPROC_WRITE` | file handle, offset, count, data | attributes |
| `NFSPROC_CREATE` | directory file handle, name of file, attributes | — |
| `NFSPROC_REMOVE` | directory file handle, name of file to be removed | — |
| `NFSPROC_MKDIR` | directory file handle, name of directory, attributes | file handle |
| `NFSPROC_RMDIR` | directory file handle, name of directory to be removed | — |
| `NFSPROC_READDIR` | directory handle, count of bytes to read, cookie | directory entries, cookie |
- The **root** file handle comes from the **mount protocol**.
- `READ`/`WRITE` carry the **offset** explicitly → no server-side state.

## 5. From Protocol to Distributed File System (Fig 49.5)
| Client | Server |
|---|---|
| `fd = open("/foo", ...)`: send `LOOKUP(rootdir FH, "foo")` | |
| | Receive LOOKUP, look for "foo" in root dir, return foo's FH + attributes |
| Receive reply; allocate a file descriptor in the open-file table; store foo's FH and current offset (0); return fd | |
| `read(fd, buffer, MAX)`: index the open-file table with fd → FH and offset; send `READ(FH, offset=0, count=MAX)` | |
| | Receive READ; use FH to get volume/inode; read inode from disk (or cache); compute block location from offset; read data; return data to client |
| Receive reply; update offset (0 + MAX); return data | |
| `read(fd, buffer, MAX)`: same, but offset = MAX → `READ(FH, MAX, MAX)` | ... |
| `close(fd)`: just free the descriptor in the open-file table — **no message to the server** | |
- The **client** keeps all the state (fd → FH + offset).
- A long path like `/home/remzi/foo.txt` → **three LOOKUPs** (home, remzi, foo.txt).

## 6. Handling Server Failure with Idempotent Operations (Fig 49.6)
| Case | What happened |
|---|---|
| 1 | Request **lost** on the way to the server |
| 2 | **Server down** when the request arrived |
| 3 | Server processed it, but the **reply was lost** |
- The client can't tell which → it simply **retries** after a timeout.
- Works because most operations are **idempotent** — doing it twice = doing it once:
| Operation | Idempotent? |
|---|---|
| `LOOKUP`, `READ` | ✅ Don't change state |
| `WRITE` (with explicit offset) | ✅ Writes the same data to the same place |
| `MKDIR` | ❌ Second attempt fails: "directory already exists" (the client may report a failure even though the directory was created) |

> 💡 **Idempotency is powerful**: when operations are idempotent, failure handling becomes "just retry" — useful far beyond NFS.

> 💡 **Perfect is the enemy of the good (Voltaire's Law)**: NFS accepts a few non-idempotent corner cases rather than a much more complex design.

## 7. Improving Performance: Client-Side Caching
- Clients cache file **data** and **metadata** in memory → repeat reads don't go to the server.
- **Write buffering**: `write()` returns once data is in the client's cache; sent to the server later.

## 8. The Cache Consistency Problem (Fig 49.7)
![OSTEP_CH49_cache_consistency|700](Picture/OSTEP_CH49_cache_consistency.png)
- C1 has F[v1] cached, C2 writes F[v2], C3 has nothing cached; the server eventually has F[v2].
| Sub-problem | Example | NFSv2 solution |
|---|---|---|
| **Update visibility** | C2's new version sits in C2's cache; C3 reads the server's old version | **Flush-on-close** (**close-to-open** consistency): on `close()`, flush all dirty pages to the server |
| **Stale cache** | C1 keeps reading its cached F[v1] after F[v2] is on the server | Before using cached contents, send **GETATTR**; if the file's modification time is newer → **invalidate** the cache |
- GETATTR flood (most files don't change) → **attribute cache**: attributes cached for a timeout (e.g., **3 seconds**) → but then a client may use stale data within that window → semantics become **murky**.

## 9. Implications on Server-Side Write Buffering
- The server must **commit writes to stable storage** (disk, or battery-backed memory) **before** replying success.
- Why: client writes blocks a, b, c (each a full block); server acks the write of b from memory, **crashes** before writing it, reboots; file = a (new), **old** b, c (new) — and the client thinks all succeeded.
- This makes writes slow → solutions: **battery-backed memory** on the server; file systems designed for fast synchronous writes (e.g., NetApp **WAFL**).

## 10. Key NFS Terms
| Term | Meaning |
|---|---|
| Stateless protocol | Server keeps no per-client state → simple, fast crash recovery |
| File handle | Volume ID + inode number + generation number |
| Idempotent operation | Can be retried safely |
| Flush-on-close | Make updates visible to others at `close()` |
| Attribute cache | Cache metadata for a short time → fewer GETATTRs, weaker consistency |
