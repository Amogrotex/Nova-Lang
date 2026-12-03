# fib.py - recursive Fibonacci: function-call overhead.
#   python3 bench/fib.py [n]        (default 30)
import sys, time


def fib(n):
    if n < 2:
        return n
    return fib(n - 1) + fib(n - 2)


n = int(sys.argv[1]) if len(sys.argv) > 1 else 30
t0 = time.perf_counter()
r = fib(n)
t1 = time.perf_counter()
print("result:", r)
print("time:", t1 - t0)
