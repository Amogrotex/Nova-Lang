# calls.py - non-recursive function calls in a loop.
#   python3 bench/calls.py [n]        (default 5000000)
import sys, time


def add3(a, b, c):
    return a + b + c


n = int(sys.argv[1]) if len(sys.argv) > 1 else 5000000
t0 = time.perf_counter()
s = 0
for i in range(n):
    s = add3(s, i, 1) % 1000000007
t1 = time.perf_counter()
print("result:", s)
print("time:", t1 - t0)
