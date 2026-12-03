#!/usr/bin/env python3
"""Interleaved Nova runtime comparison using benchmark-reported times.

Example: python3 bench/compare_runtime.py /tmp/nova-before ./nova --runs 9
Executables are compared on identical workloads; every result must match.
"""
import argparse
import os
import statistics
import subprocess
import sys

WORKLOADS = ("global_lookup", "dict", "calls", "loop", "strings", "fib", "array", "sieve")


def run(binary, workload):
    proc = subprocess.run([binary, f"bench/{workload}.nv"], text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True)
    values = {}
    for line in proc.stdout.splitlines():
        if line.startswith("result:"):
            values["result"] = line.split(":", 1)[1].strip()
        elif line.startswith("time:"):
            values["time"] = float(line.split(":", 1)[1].strip())
    if "result" not in values or "time" not in values or values["time"] <= 0:
        raise RuntimeError(f"Invalid benchmark output for {workload}: {proc.stdout!r}")
    return values


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before")
    parser.add_argument("after")
    parser.add_argument("--runs", type=int, default=9)
    parser.add_argument("workloads", nargs="*", choices=WORKLOADS)
    args = parser.parse_args()
    if args.runs < 2:
        parser.error("--runs must be at least 2")
    binaries = [os.path.abspath(args.before), os.path.abspath(args.after)]
    print("workload          before median    after median    after/before   checksum", flush=True)
    for name in args.workloads or WORKLOADS:
        times = [[], []]
        checksums = set()
        for iteration in range(args.runs):
            for side in ((0, 1) if iteration % 2 == 0 else (1, 0)):
                result = run(binaries[side], name)
                times[side].append(result["time"])
                checksums.add(result["result"])
        if len(checksums) != 1:
            raise RuntimeError(f"{name}: checksums differ: {checksums}")
        before, after = map(statistics.median, times)
        print(f"{name:16} {before:13.6f}s {after:13.6f}s {after/before:14.3f}  {checksums.pop()}", flush=True)


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, subprocess.CalledProcessError) as exc:
        print(exc, file=sys.stderr)
        sys.exit(1)
