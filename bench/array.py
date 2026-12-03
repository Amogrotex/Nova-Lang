# array.py - list building and traversal.
#   python3 bench/array.py [n]        (default 2000000)
import sys, time

n = int(sys.argv[1]) if len(sys.argv) > 1 else 2000000
t0 = time.perf_counter()
xs = []
for i in range(n):
    xs.append(i * 3)
s = 0
for i in range(n):
    s += xs[i]
t1 = time.perf_counter()
print("result:", s)
print("time:", t1 - t0)
