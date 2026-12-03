# loop.py - tight counted loop: arithmetic and branching.
#   python3 bench/loop.py [n]        (default 5000000)
import sys, time

n = int(sys.argv[1]) if len(sys.argv) > 1 else 5000000
t0 = time.perf_counter()
s = 0
for i in range(n):
    s = (s + i * i) % 1000000007
t1 = time.perf_counter()
print("result:", s)
print("time:", t1 - t0)
