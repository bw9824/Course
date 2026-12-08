# analyze.py - answer the OSTEP dist-nfs trace questions on sampleTrace.csv
# line format: <unix time> <kind> <READ|WRITE> FID: <fid> OFF: <off> SIZE: <size> HOST: <host>
import sys, datetime, collections, statistics
rows = []
for line in open(sys.argv[1]):
    f = line.split()
    rows.append(dict(t=float(f[0]), kind=f[1], rw=f[2], fid=f[4], off=int(f[6]), size=int(f[8]), host=f[10]))

t0, t1 = rows[0]['t'], rows[-1]['t']
utc = lambda t: datetime.datetime.fromtimestamp(t, datetime.timezone.utc).strftime('%a %Y-%m-%d %H:%M:%S UTC')
print(f"Q1 period: {utc(t0)} -> {utc(t1)}  = {t1 - t0:.1f} s, {len(rows)} records")

ops = collections.Counter(f"{r['kind']} {r['rw']}" for r in rows)
print("Q2 ops:", ops.most_common())

sizes = {}
for r in rows:
    if r['kind'] in ('Open', 'Attr') and r['size'] > 0: sizes[r['fid']] = r['size']
print(f"Q3 files with a known size: {len(sizes)}, mean {statistics.mean(sizes.values()):.0f} B, "
      f"median {statistics.median(sizes.values()):.0f} B, max {max(sizes.values())} B")
print("Q3 distinct files touched:", len({r['fid'] for r in rows}))

# Q4 sequentiality per file: a Block access is sequential if it starts where the previous one ended
seq = collections.Counter(); last = {}
for r in rows:
    if r['kind'] != 'Block': continue
    k = (r['fid'], r['rw'])
    if k in last: seq['seq' if r['off'] == last[k] else 'random'] += 1
    last[k] = r['off'] + r['size']
print("Q4 block accesses (after first per file):", dict(seq))
top = collections.Counter(r['fid'] for r in rows if r['kind'] == 'Block').most_common(3)
print("Q4 busiest files (block ops):", top)

hosts = collections.Counter(r['host'] for r in rows)
print("Q5 hosts:", len(hosts), hosts.most_common())

# Q6 no request/reply IDs in this trace -> inter-arrival time instead
gaps = [b['t'] - a['t'] for a, b in zip(rows, rows[1:])]
print(f"Q6 inter-arrival: mean {statistics.mean(gaps)*1e3:.2f} ms, median {statistics.median(gaps)*1e3:.2f} ms, "
      f"min {min(gaps)*1e6:.0f} us, max {max(gaps):.2f} s")

# Q7 retries: identical (kind, rw, fid, off, size, host) repeated within 1 s
seen = {}; dup = []
for r in rows:
    k = (r['kind'], r['rw'], r['fid'], r['off'], r['size'], r['host'])
    if k in seen and r['t'] - seen[k] < 1.0: dup.append((r['t'] - seen[k], k))
    seen[k] = r['t']
print("Q7 identical repeats within 1 s:", len(dup), dup[:3])
