# The Andrew File System (AFS)

> Context: Another distributed file system, from CMU (Satyanarayanan et al., 1980s). Main goal: **scale** — how to design a server that supports as many clients as possible? Unlike NFS (CH49): **whole-file caching** on the client's **local disk**, **callbacks** instead of polling, and simple **user-visible** consistency semantics. Client code: **Venus**; server: **Vice**.

## 1. AFS Version 1
| Step | What happens |
|---|---|
| `open()` | Client sends the **full pathname** to the server; **Fetch** the **entire file**; store it on the **local disk** |
| `read()` / `write()` | Purely **local** — no network traffic |
| `close()` | If modified, **Store** the whole file back to the server |
| Next `open()` | **TestAuth**: ask the server if the file changed; if not, use the local copy |

### AFSv1 protocol highlights (Fig 50.1)
| Message | Purpose |
|---|---|
| `TestAuth` | Test whether a file has changed (validate cache entries) |
| `GetFileStat` | Get the stat info for a file |
| `Fetch` | Fetch the contents of a file |
| `Store` | Store this file on the server |
| `SetFileStat` | Set the stat info for a file |
| `ListDir` | List the contents of a directory |

> 💡 **Measure then build (Patterson's Law)**: the AFS designers measured the prototype to find what limited scaling before redesigning.

## 2. Problems with Version 1
| Problem | Effect |
|---|---|
| **Path-traversal costs** too high | Server walks every full pathname → server **CPU** becomes the bottleneck |
| Too many **TestAuth** messages | Like NFS GETATTRs — mostly answering "file not changed" |
| Load imbalance | Some servers overloaded (fixed later with **volumes** that can move) |
| One process per client on the server | Context-switch overhead |
- AFSv1 handled only about **20 clients** per server.

## 3. Improving the Protocol (AFSv2)
| Fix | Idea |
|---|---|
| **Callback** | The server **promises** to inform the client when a file it caches is modified → no more polling. State moves to the server |
| **FID** (file identifier) | Like an NFS file handle: **volume ID + file ID + uniquifier** (for reuse). Replaces pathnames in requests |
| Client walks the path itself | Fetch each directory, cache it, set a callback on it |

## 4. AFS Version 2: Reading a File (Fig 50.2)
![OSTEP_CH50_afs_callbacks|800](Picture/OSTEP_CH50_afs_callbacks.png)
```
open("/home/remzi/notes.txt"):
  Fetch(home's FID, "remzi")      → server returns remzi's FID + contents; client caches it; callback set
  Fetch(remzi's FID, "notes.txt") → server returns the file; client caches it on local disk; callback set
  return a file descriptor
read()/write():  local only
close():         if dirty → Store(FID, data) to the server
next open():     callback still valid → use the local copy, no server interaction at all
```
- Most file accesses involve **no server communication** (like local performance).

> 💡 **Cache consistency is not a panacea**: AFS/NFS consistency doesn't replace concurrency control — apps that share files and need precise updates must still use locks or other mechanisms.

## 5. Cache Consistency
| Scenario | AFS behavior |
|---|---|
| Processes on **different** machines | Updates become visible on the server (and to others) **when the file is closed**; the server then **breaks callbacks** of other clients caching it → they re-fetch on the next open |
| Processes on the **same** machine | Writes visible **immediately** to other local processes (normal UNIX semantics) |
| Concurrent writers on different machines | **Last writer wins** (actually "last closer wins"): the whole file from the last `close()` replaces the server's copy — never a mix of blocks (unlike NFS) |

### Cache consistency timeline (Fig 50.3, simplified)
| Time | Client1: P1 | Client1: P2 | Client2: P3 | Server disk | Comment |
|---|---|---|---|---|---|
| 1 | open(F) | | | A | File created |
| 2 | write(B) | | | A | |
| 3 | | open(F), read() → **B** | | A | Local processes see writes immediately |
| 4 | close() | | | **B** | Store on close |
| 5 | | | open(F), read() → **B** | B | Remote process sees it after close |
| 6 | | | write(C), close() | **C** | |
| 7 | open(F), read() → **C** | | | C | Callback broken → re-fetch |
| 8 | write(D) | | write(E) | C | Both write their own copies |
| 9 | close() | | | **D** | |
| 10 | | | close() | **E** | **Last closer wins** |

## 6. Crash Recovery
| Crash | Recovery |
|---|---|
| **Client** crash/reboot | It may have missed callback breaks → treat its cache as **suspect**: send **TestAuth** before using cached files |
| **Server** crash | Callbacks are kept **in memory** → lost. Clients must realize the server crashed (server tells them, or clients detect it with periodic **heartbeat** messages) and treat caches as suspect |
- More complex than NFS's stateless recovery — the cost of callbacks.

## 7. Scale and Performance of AFSv2
- About **50 clients** per server (vs ~20 for AFSv1). Client-side performance often close to local disk.

### AFS vs NFS (Fig 50.4)
- Notation: file sizes in blocks: **N_s** (small), **N_m** (medium), **N_L** (large); latencies **L_net**, **L_disk**, **L_mem** with L_net > L_disk > L_mem; small/medium files fit in client memory, large files fit only on the local disk.
| Workload | NFS | AFS | AFS / NFS |
|---|---|---|---|
| Small file, sequential read | N_s·L_net | N_s·L_net | 1 |
| Small file, sequential re-read | N_s·L_mem | N_s·L_mem | 1 |
| Medium file, sequential read | N_m·L_net | N_m·L_net | 1 |
| Medium file, sequential re-read | N_m·L_mem | N_m·L_mem | 1 |
| Large file, sequential read | N_L·L_net | N_L·L_net | 1 |
| Large file, sequential re-read | N_L·L_net | N_L·L_disk | **L_disk / L_net** (AFS wins: local disk cache) |
| Large file, single read | L_net | N_L·L_net | **N_L** (NFS wins: AFS fetches the whole file) |
| Small file, sequential write | N_s·L_net | N_s·L_net | 1 |
| Large file, sequential write | N_L·L_net | N_L·L_net | 1 |
| Large file, sequential overwrite | N_L·L_net | 2·N_L·L_net | **2** (NFS wins: AFS first fetches the old file) |
| Large file, single write | L_net | 2·N_L·L_net | **2·N_L** (NFS wins) |

> 💡 **The importance of workload**: AFS assumed files are rarely shared and usually accessed **whole and sequentially** — true for the measured workloads, so its design choices paid off.

## 8. AFS: Other Improvements
- A true **global namespace**: every client sees the same file names.
- **Security**: authenticates users (Kerberos-style), plus flexible **access control lists**.
- **Volumes**: units that admins can move between servers for **load balancing**.

## 9. Summary
| | NFS | AFS |
|---|---|---|
| Caching | Blocks, in client memory | **Whole files**, on client **local disk** |
| Consistency check | GETATTR polling + attribute cache | **Callbacks** from the server |
| Server state | **Stateless** | Stateful (callback lists) |
| Crash recovery | Simple: just retry | More complex (suspect caches) |
| Visibility of updates | Flush-on-close, murky within attribute timeout | On close; **last closer wins** |
- AFS is less used today, but its ideas (callbacks, close-to-open consistency) influenced **NFSv4**.
