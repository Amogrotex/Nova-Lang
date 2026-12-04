# Nova vs Python — benchmark results

> **Snapshot:** 2026-12-03, Nova v0.1.0 (C VM, `-O2`), CPython 3.13.18,
> Intel Xeon 2.60 GHz, 2 vCPU, Linux.
> Reproduce with `bench/run_bench.sh` (add `--selfhost` for the Nova-in-Nova
> VM, `--runs N` for more repetitions).
>
> Results depend on the machine and workload. See
> [Methodology](#methodology) and [Limitations](#limitations) below.

## Table of contents

- [Nova (C VM) vs CPython](#nova-c-vm-vs-cpython-default-sizes)
- [Nova-in-Nova VM vs the C VM](#nova-in-nova-vm-stage-1-vs-the-c-vm)
- [What changed](#what-changed)
- [Why the slow cases are slow](#why-the-slow-cases-are-slow)
- [Follow-up: cached immutable string hashes (2026-12-03)](#follow-up-cached-immutable-string-hashes-2026-12-03)
- [Follow-up: validated global-slot hints (2026-12-03)](#follow-up-validated-global-slot-hints-2026-12-03)
- [Memory: what the garbage collector saves](#memory-what-the-garbage-collector-saves)
- [Methodology](#methodology)
- [Limitations](#limitations)

## Nova (C VM) vs CPython, default sizes

| benchmark | what it does | Nova | Python | Nova / Python |
|-----------|--------------|------|--------|---------------|
| `fib`     | `fib(30)`, recursive | 0.167 s | 0.114 s | 1.46x |
| `calls`   | 5,000,000 calls of `add3(a, b, c)` in a loop | 0.677 s | 0.892 s | 0.76x |
| `loop`    | 5,000,000 iterations of `s = (s + i*i) % p` | 0.415 s | 0.847 s | 0.49x |
| `sieve`   | primes up to 2,000,000 (array reads/writes) | 0.839 s | 0.800 s | 1.05x |
| `array`   | push 2,000,000 numbers, then sum them by index | 0.348 s | 0.440 s | 0.79x |
| `dict`    | 500,000 inserts, then 500,000 lookups | 0.487 s | 0.498 s | 0.98x |
| `strings` | scan 1,000,000 characters, count two of them | 0.156 s | 0.087 s | 1.79x |
| `startup` | run `print(1)` 20 times, per run | 0.0016 s | 0.0190 s | 0.08x |

Below 1.00 means Nova is faster. Nova is in the same range as CPython 3.13:
clearly ahead on tight loops and plain calls, level on arrays and dictionaries,
behind on recursion and string scanning, and about 12x quicker to start.

The Python versions are written the way a Python programmer would write them
(`for i in range(n)`, `list.append`, `"".join`), which is the fastest plain
Python for these tasks; Nova has no `for … in`, so its loops count by hand.

## Nova-in-Nova VM (stage 1) vs the C VM

`selfhost/main.nv` running on the C VM, at reduced sizes, one run each:

| benchmark | size | C VM | Nova-in-Nova | Python | Nova-in-Nova / C VM |
|-----------|------|------|--------------|--------|---------------------|
| `fib`     | 24 | 0.0105 s | 0.505 s | 0.0068 s | 48x |
| `calls`   | 200,000 | 0.0424 s | 1.649 s | 0.0488 s | 39x |
| `loop`    | 200,000 | 0.0283 s | 1.004 s | 0.0333 s | 36x |
| `sieve`   | 100,000 | 0.0293 s | 1.422 s | 0.0395 s | 49x |
| `array`   | 100,000 | 0.0191 s | 0.854 s | 0.0222 s | 45x |
| `dict`    | 50,000 | 0.0386 s | 0.674 s | 0.0340 s | 17x |
| `strings` | 50,000 | 0.0078 s | 0.363 s | 0.0045 s | 46x |

The self-hosted VM is correct but 17–49x slower than the C VM, so it is not
usable for heavy work yet.

## What changed

Three optimizations, all behaviour-preserving (differential suite 103/103,
`--deep` 106/106):

1. **Single-character string cache in the C VM.** `s[i]` used to allocate a new
   one-character string on every access. The VM now creates each of the 256
   one-byte strings once (`vm_char_string` in `src/vm.c`) and reuses it for
   string indexing, one-character slices and `char_from()`. `strings` went from
   0.217 s to 0.156 s (2.63x → 1.79x against Python).
2. **Value constructors and comparisons inlined.** `nova_nil`, `nova_bool`,
   `nova_num`, `nova_obj_val`, `nova_is_truthy` and `nova_val_equal` are now
   `static inline` in `include/value.h`; the dispatch loop no longer makes a
   call for every pushed constant or comparison. `loop` 0.525 s → 0.415 s,
   `array` 0.415 s → 0.348 s, `calls` 0.744 s → 0.677 s.
3. **Nova-in-Nova dispatch.** The interpreter no longer writes `vm["ip"]` on
   every instruction, builtin handles are module-level constants instead of
   dictionary lookups, function values are recognised by a tag element
   (`FN_TAG`) instead of a type probe, and the opcode tests are grouped by
   range. The Nova-in-Nova VM is 1.4–1.7x faster on every benchmark
   (for example `fib` 0.867 s → 0.505 s, `sieve` 2.332 s → 1.422 s).

## Why the slow cases are slow

- **`strings`**: the allocation per character is gone (see above). What remains
  is one bytecode instruction per loop step plus two content comparisons per
  character, where CPython iterates the string in C and compares interned
  one-character strings by pointer.
- **`sieve`**: there is no way to create a pre-filled array in Nova, so the
  flags are built with two million `push` calls, while Python does
  `[1] * (n + 1)` in one C-level step. The marking loop itself is on par.
- **`fib`**: a Nova call pushes a frame of three values and does an arity
  check; CPython 3.13 inlines Python-to-Python calls.
- **Nova-in-Nova VM**: each value it handles is still a host array, dictionary
  or string, and each guest instruction costs several host instructions. The
  dispatch changes removed a good part of that overhead, not the underlying
  interpretive cost.

## Follow-up: cached immutable string hashes (2026-12-03)

`ObjString` now stores its FNV-1a hash on construction. Dictionary and global
lookup reuse that hash and still compare bytes when hashes match. This adds a
32-bit field (plus possible structure padding) per string and hashes strings
that may never be used as keys.

Measured on this environment against the saved pre-change executable: **seven
interleaved runs per workload, median internal timing**, matching checksums.
The global lookup case repeatedly reads a deliberately long identifier
(`bench/global_lookup.nv`), so its result is not a general speedup for all
Nova programs. The others are existing default-size benchmarks.

| workload | before | after | after / before |
|---|---:|---:|---:|
| repeated long global lookup | 0.336872 s | 0.158461 s | 0.470 |
| dict | 0.505345 s | 0.487896 s | 0.965 |
| strings | 0.162742 s | 0.138128 s | 0.849 |
| fib | 0.172907 s | 0.167484 s | 0.969 |

The larger global-lookup improvement is expected from avoiding repeated hashing
of that long name; smaller differences may include noise and machine effects.
The earlier Python comparison above predates this optimization. Also ran the
full benchmark suite after the change; its separate best-of-five results are
not directly interchangeable with the interleaved median comparison.

Correctness: `tests/t13_string_hash.nv` exercises equal strings, empty keys,
resizing, global access and an actual FNV-1a collision; the C unit test
`tests/string_hash_unit.c` checks exact cached hash values and collision,
update and delete behavior. The latter runs as part of `tests/run_tests.sh`.

## Follow-up: validated global-slot hints (2026-12-03)

Profiling the dictionary benchmark with a `-pg`-instrumented build identified
repeated dictionary probes as a substantial cost; many were global lookups.
Global name strings now remember their last successful global slot. Before
using a hint, the VM checks that the index is in range and the name in that
slot is identical or matches in hash, length, and bytes. The hash table remains
the fallback, including for misses, so a later declaration can be found and
hints cannot silently point to a different VM's global. Globals retain their
slots on redefinition and assignment. The hint is an `int` on each string; in
this 64-bit build `sizeof(ObjString)` remains 32 bytes (the field uses existing
padding), but layout and memory costs can vary by platform.

Measured here using optimized C builds of the parent commit and this change,
with `python3 bench/compare_runtime.py /tmp/nova-perf/before ./nova --runs 10`.
The script alternates execution order and reports the median of ten internal
benchmark timings per executable. All checksums matched. These are small,
workload-specific measurements on one machine, not a general speed guarantee;
repeated batches showed some variability, especially for loop and array.

| workload | before median | after median | after / before |
|---|---:|---:|---:|
| repeated long global lookup | 0.167136 s | 0.146292 s | 0.875 |
| dict | 0.489449 s | 0.456193 s | 0.932 |
| calls | 0.683745 s | 0.592629 s | 0.867 |
| loop | 0.432249 s | 0.408856 s | 0.946 |
| strings | 0.137255 s | 0.115444 s | 0.841 |
| fib | 0.166938 s | 0.155111 s | 0.929 |
| array | 0.325679 s | 0.268573 s | 0.825 |
| sieve | 0.785477 s | 0.734234 s | 0.935 |

Correctness: `tests/t14_global_cache.nv` checks reads, writes, late declaration,
redefinition and colliding identifiers in both the C and self-hosted VMs.
`tests/global_cache_unit.c` checks hash collisions, invalid/out-of-range
hints, index growth, reinitialization, and two VMs assigning different slots.
It is included in `tests/run_tests.sh` and also passed with AddressSanitizer
and UndefinedBehaviorSanitizer. The deep suite passed 113 checks; its stage-3
checks cover opcodes, main and dump, not the larger compiler or VM.

## Memory: what the garbage collector saves

The C runtime has a mark-and-sweep collector. These are peak resident sizes
of the same programs, measured on the machine above, with and without the
collector (`--gc-off`).

| program | what it does | collector on | collector off |
|---------|--------------|-------------:|--------------:|
| `gc_mem.nv` | 300,000 iterations, each building a string, an array and a dict that are dropped again | 2 MB | 171 MB |
| `gc_mem2.nv` on the Nova-in-Nova VM | 20,000 iterations of the same, one stage further down | 3 MB | 486 MB |
| stage-3 bootstrap of `selfhost/vm.nv` | the toolchain compiled and run by itself, twice | 17 MB | 1637 MB (and killed by the OOM killer) |

The last row is the one that matters for the bootstrap: without a collector
the third stage of `vm.nv` does not fit in memory, with one it needs 17 MB.

The collector is not free. A collection walks the whole live set, so a
program with a large live set pays for that pass every time the allocation
budget is used up. The budget doubles with the live set after every
collection, so the amortised cost stays constant.

## Methodology

- **Timing:** measured inside each program (`clock()` in Nova,
  `time.perf_counter()` in Python), best of 5 runs unless stated otherwise.
- **Correctness:** every benchmark checks that both languages print the same
  result (checksum / output comparison in `bench/run_bench.sh`).
- **Build:** Nova built with `-O2` (`make`), CPython 3.13.18.
- **Reproduce:**

  ```bash
  ./bench/run_bench.sh                  # Nova vs Python
  ./bench/run_bench.sh --runs 5         # best of five
  ./bench/run_bench.sh --selfhost        # include Nova-in-Nova at reduced sizes
  ./nova bench/global_lookup.nv         # targeted global-lookup benchmark
  ```

## Limitations

- Results are from a single machine (Intel Xeon 2.60 GHz, 2 vCPU, Linux) and
  a single snapshot date. They will differ on other hardware and workloads.
- Small differences (a few percent) may include noise and machine effects.
  Follow-up comparisons use interleaved / alternating runs and medians to
  reduce this, but are still workload-specific.
- The Python comparison predates the string-hash and global-slot
  optimizations; do not mix best-of-five and median tables directly.
- Benchmarks are microbenchmarks, not real-world applications. They do not
  measure I/O, GC pressure (Nova has no GC), or startup beyond `print(1)`.
