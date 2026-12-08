# check.py in out - verify out is a sorted permutation of in (by signed int key)
import sys, struct, collections
def recs(p):
    d = open(p, 'rb').read(); return [d[i:i+100] for i in range(0, len(d), 100)]
a, b = recs(sys.argv[1]), recs(sys.argv[2])
keys = [struct.unpack('<i', r[:4])[0] for r in b]
assert len(a) == len(b), 'length differs'
assert all(keys[i] <= keys[i+1] for i in range(len(keys)-1)), 'not sorted'
assert collections.Counter(a) == collections.Counter(b), 'records changed'
print('OK', len(b), 'records sorted')
