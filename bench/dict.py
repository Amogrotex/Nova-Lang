# dict.py - dictionary inserts and lookups.
#   python3 bench/dict.py [n]        (default 500000)
import sys, time

n = int(sys.argv[1]) if len(sys.argv) > 1 else 500000
t0 = time.perf_counter()
d = {}
for i in range(n):
    d["k" + str(i)] = i * 2
s = 0
for i in range(n):
    s += d["k" + str(i)]
t1 = time.perf_counter()
print("result:", s)
print("time:", t1 - t0)
