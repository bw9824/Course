# CH50 HW – The Andrew File System (`afs.py`)

> **Context.** Homework for CH50 (AFS). `afs.py` simulates AFSv2 **whole-file caching with callbacks**:
> - On `open`, a client fetches the whole file (unless it has a valid cached copy).
> - Reads and writes go to the **local copy**.
> - On `close` after a write, the client sends the whole file back (`putfile`), and the server **breaks the callbacks** of every other client caching that file (`invalidate`).
>
> Flags:
> - `-C` clients, `-n` steps, `-f` files, `-r` read ratio, `-s` seed
> - `-A` explicit actions per client (`oa1` = open file a as fd 1, `r1` read, `w1` write, `c1` close)
> - `-S` schedule (a string of client ids, one per step)
> - `-d` detail level (1 server, 2 invalidations, 4 cache), `-c` answers
>
> In the simulator, a write by client *i* sets the file's value to *i* + 1 (c0 writes 1, c1 writes 2), so you can tell whose version survived.

## Problem 1
**Q:** Run a few simple cases (vary `-s`, `-f`, `-C`, `-r`, `-n`) and predict what each client reads.

**Ans:** Rules for prediction:
1. `open` → if there's no valid cached copy, **fetch** the server's current value.
2. `read`/`write` → use the **local copy only**. Another client's close does **not** change a file that's **already open** here.
3. `close` after a write → the server takes this client's whole file, and every other cache is invalidated.

Example (`-s 1 -C 2 -n 2 -f 1`): c0 opens a and writes 0→1; c1 opens a (fetches **0**, since c0 hasn't closed). c0 closes → server a = 1 → callback **invalidates c1's cache**, but c1's file is still open, so **c1 still reads 0**. Only c1's next open fetches 1. Finally c1 re-opens (fetches 1), writes 2 and closes → server a = 2.

## Problem 2
**Q:** Predict every callback the server makes (use `-d 3`). What exactly causes one?

**Ans:**
```
 open:a [fd:0]                              (c0)
getfile:a c:c0 [0]                          ← server records a callback promise for c0
 write:0 0 -> 1
 open:a [fd:0]                              (c1)
getfile:a c:c1 [0]                          ← callback promise for c1
 close:0                                    (c0, dirty)
putfile:a c:c0 [1]
callback: c:c1 file:a                       ← c1 holds a callback on a, c0 updated it
 invalidate a                               (c1)
```
**A callback happens exactly when a client closes a file it modified (putfile), and some *other* client holds a callback on that file** (it fetched the file and the promise hasn't been broken). The writer itself gets no callback. A client that already lost its callback gets no second one.

## Problem 3
**Q:** Predict the exact cache state at each step (`-d 7`).

**Ans:** Each client's cache entry is `{data, dirty, refcnt, valid}`:
- `open`: refcnt + 1. On a miss, `data` = the server value and `valid` = True.
- `write`: `data` + 1, `dirty` = True.
- `close`: refcnt − 1. If dirty → putfile, then `dirty` = False.
- Being called back: **`valid` = False**, but `data` is kept and still used by any open file descriptor. The next `open` with `valid = False` re-fetches.
```
invalidate file:a cache: {'a': {'data': 0, 'dirty': False, 'refcnt': 1, 'valid': True}}
→ c1 keeps reading data 0 through its open fd until it closes and re-opens
```

## Problem 4
**Q:** `-A oa1:w1:c1,oa1:r1:c1` (c0 writes, c1 reads). Under a random schedule, what values can c1 read? Over all interleavings, how many read 1 and how many read 0?

**Ans:** c1 can read **0 or 1**. It reads 1 **only if c1's `open` happens after c0's `close`**; that's the only way c1 fetches the new version. Running all **20** interleavings of 3 + 3 steps:
```
read 1: 1 interleaving   (000111: c0 does open, write, close before c1 starts)
read 0: 19 interleavings
```
Even if c1's `read` comes after c0's close, it still sees 0 if c1 **opened** before that close. AFS gives **open-to-close (session) semantics**, not per-read consistency.

## Problem 5
**Q:** Same actions with `-S 01`, `-S 100011`, `-S 011100`, etc. What does c1 read?

**Ans:**
| Schedule | c1's open is… | c1 reads |
|---|---|---|
| `01` (alternate) | before c0's close | **0** |
| `100011` | first | **0** |
| `011100` | before c0's close | **0** |
| `111000` | before c0 even starts | **0** |
| `000111` | after c0's close | **1** |

## Problem 6
**Q:** `-A oa1:w1:c1,oa1:w1:c1` (both clients write). What happens with `-S 011100` and `-S 010011`? What decides the final value?

**Ans:**
![OSTEP_HW_CH50_afs|750](../Picture/OSTEP_HW_CH50_afs.png)

| Schedule | Writes | Final server value |
|---|---|---|
| `011100` | c0: 0 → 1, c1: 0 → 2 (both on their own copy of version 0) | **2** (c1 closes last) |
| `010011` | c0: 0 → 1, c1: 0 → 2 | **2** (c1 closes last) |
| `001101` | c0: 0 → 1, c1: 0 → 2 | **2** |
| `110001` | c1: 0 → 2, c0: 0 → 1 | **1** (c0 closes last) |
Both clients start from the same version 0, so one update is **lost**. The final value is whichever whole file was uploaded **last**. **Last closer wins.** AFS does no merging: its whole-file write-back on close means concurrent writers overwrite each other, and the application must use locking if it cares.
