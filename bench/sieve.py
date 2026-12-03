# sieve.py - Sieve of Eratosthenes: list reads and writes.
#   python3 bench/sieve.py [n]        (default 2000000)
import sys, time

n = int(sys.argv[1]) if len(sys.argv) > 1 else 2000000
t0 = time.perf_counter()
flags = [1] * (n + 1)
count = 0
for i in range(2, n + 1):
    if flags[i] == 1:
        count += 1
        j = i * i
        while j <= n:
            flags[j] = 0
            j += i
t1 = time.perf_counter()
print("result:", count)
print("time:", t1 - t0)
