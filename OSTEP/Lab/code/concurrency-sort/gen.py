# gen.py N file - N random 100-byte records (random signed 4-byte key + payload)
import os, sys, struct, random
n = int(sys.argv[1]); random.seed(n)
with open(sys.argv[2], 'wb') as f:
    for i in range(n):
        f.write(struct.pack('<i', random.randint(-2**31, 2**31 - 1)) + os.urandom(96))
