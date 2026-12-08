# CH49 HW – Sun's Network File System (trace analysis)

> **Context.** Homework for CH49 (NFS). This is a **measurement** homework: you analyse a real NFS trace. The repo ships **`sampleTrace.csv`**, 1000 records from the **Berkeley Auspex** traces (SNIA IOTTA). Its format is simpler than the one the chapter's questions assume:
> ```
> 748339266.480440 Open READ FID: 321e00000002988b OFF: 0 SIZE: 1011712 HOST: 2082
> <unix time>      <op> <READ|WRITE|RW> FID: <file id> OFF: <offset> SIZE: <bytes> HOST: <client>
> ```
> There are **no request/reply pairs, XIDs or user IDs**, so Q3 (users) and Q6 (latency) are answered with what the trace has. Everything was computed with `HW/code/dist-nfs/analyze.py`.

## Problem 1
**Q:** From the timestamps, how long a period does the trace cover, and when was it taken?

**Ans:**
```
first: 748339266.48 → Sat 1993-09-18 08:01:06 UTC
last : 748339384.27 → Sat 1993-09-18 08:03:04 UTC
span : 117.8 s, 1000 records (~8.5 ops/s)
```
A ~2-minute window on a **Saturday morning in September 1993** (the Auspex study era; weekend, so light load).

## Problem 2
**Q:** Count each operation type and sort by frequency. Does NFS live up to its reputation?

**Ans:**
| Operation | Count | % |
|---|---|---|
| **Attr READ** (GETATTR) | **512** | 51.2% |
| Block READ | 389 | 38.9% |
| Open READ | 63 | 6.3% |
| Dir READ | 19 | 1.9% |
| Close READ | 10 | 1.0% |
| Dir RW | 6 | 0.6% |
| Open RW | 1 | 0.1% |
**Yes.** More than half of all requests are **attribute checks**: clients revalidating their caches (the "GETATTR storm" the chapter describes, §49.8). Actual data reads are fewer than 40%, and in this sample there are **no data writes** at all.

## Problem 3
**Q:** What is the distribution of file sizes? How many users/clients, and do a few dominate? What else is in the GETATTR info?

**Ans:**
- 184 distinct files are touched. 40 have a known size (from Open/Attr records): **mean 3.6 MB, median 272 KB, max 32 MB**. Most files are small and a few are huge, the classic skewed distribution.
- There are no user IDs in this format. By **client host**, 52 machines appear, but **2 of them (4152 and 2012) issue 41%** of the requests (see Problem 5).
- The Attr records carry file size and offset 0. A real GETATTR reply also returns mtime/ctime, which is exactly what the client compares to decide whether its cached data is stale.

## Problem 4
**Q:** For a given file, is access sequential or random?

**Ans:** A Block access counts as sequential if it starts exactly where the previous access to that file (by the same op) ended:
```
Block accesses after the first one per file:  sequential 253 (67%)   random 122 (33%)
busiest file 561e00000003601a: 232 reads by host 4152, OFF 0 → 1024 → 2048 … (1 KB each)
```
**Mostly sequential.** The busiest file is read straight through in 1 KB pieces (block sizes seen: 1 KB × 232, 8 KB × 95, 4 KB × 58). This matches the chapter's finding that whole-file sequential reads dominate.

## Problem 5
**Q:** Compute a traffic matrix: how many clients, and how many requests per client? Do a few dominate?

**Ans:** **52 clients.** Top 5:

| Host | Requests | Share |
|---|---|---|
| 4152 | 233 | 23.3% |
| 2012 | 173 | 17.3% |
| 2084 | 93 | 9.3% |
| 2181 | 75 | 7.5% |
| 2188 | 46 | 4.6% |
**Yes, heavily skewed.** The top 2 hosts send 41% of the traffic and the top 5 send 62%. 30+ clients send fewer than 10 requests each. (All requests go to one server, so the matrix is a single column.)

## Problem 6
**Q:** Using request/reply IDs, compute the latency of each request. Plot the distribution and report mean, min and max.

**Ans:** This trace has **no replies or XIDs**, so per-request latency can't be computed. The closest available measure is **inter-arrival time** between requests:
```
mean 117.9 ms   median 7.8 ms   min 0 µs   max 2.93 s
```
That's very bursty: most requests come in tight bursts (a client reading a file), separated by long idle gaps. With the full Ellard-style traces (which have `call`/`reply` and XIDs), you would pair `reply.xid == call.xid` and compute `t_reply − t_call`.

## Problem 7
**Q:** Find evidence of retried requests caused by lost requests or replies.

**Ans:** Identical records (same op, file, offset, size and host) repeated within 1 s: **98** (Attr 57, Block 30, Dir 11). Most are **not** retries:
- Repeated **Attr** is normal cache revalidation (e.g., `ls` and `open` both stat the file, 4 ms apart).
- True **retransmissions** show up as the same XID being re-sent after the client's RPC timeout (~0.7–1.1 s in NFSv2). This trace has no XIDs, so the 30 duplicate Block reads 4–250 ms apart can't be told apart from an application re-reading the block.

Conclusion: there's no conclusive evidence of retries in this sample. Detecting them requires XIDs.

## Problem 8
**Q:** What other questions would be interesting to ask of such traces?

**Ans:**
- How effective is client caching? E.g., the read/GETATTR ratio, and how often an attribute check found the file unchanged.
- What is the read:write ratio over a full **weekday**, not 2 weekend minutes?
- How long do files live (create → delete)? How much written data is overwritten or deleted before it would have been flushed (which supports write-back caching)?
- Diurnal load patterns; per-client working sets; how often two clients share a file (consistency conflicts).
- How would AFS-style callbacks change the GETATTR count?
