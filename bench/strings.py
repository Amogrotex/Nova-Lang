# strings.py - character-by-character string scan.
#   python3 bench/strings.py [n]        (default 1000000)
import sys, time

n = int(sys.argv[1]) if len(sys.argv) > 1 else 1000000

# Build the text outside the timed region.
parts = []
for i in range(n):
    if i % 7 == 0:
        parts.append("a")
    elif i % 3 == 0:
        parts.append("b")
    else:
        parts.append("c")
text = "".join(parts)

t0 = time.perf_counter()
na = nb = 0
for c in text:
    if c == "a":
        na += 1
    elif c == "b":
        nb += 1
t1 = time.perf_counter()
print("result:", na * 1000000 + nb)
print("time:", t1 - t0)
