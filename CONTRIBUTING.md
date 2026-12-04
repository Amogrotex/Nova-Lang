# Contributing to Nova

Thank you for your interest in contributing to Nova! This document explains
how to report bugs, propose features, and submit changes.

> **Status:** Nova is an experimental project (v0.2.0). APIs, bytecode, and
> the standard library may change without notice. See
> [Current limitations](README.md#current-limitations) in the README.

## Table of contents

- [Code of conduct](#code-of-conduct)
- [Getting started](#getting-started)
- [Reporting bugs](#reporting-bugs)
- [Proposing features](#proposing-features)
- [Development workflow](#development-workflow)
- [Coding style](#coding-style)
- [Tests](#tests)
- [Pull requests](#pull-requests)

## Code of conduct

Be respectful, constructive, and welcoming. Harassment or abusive behaviour
is not tolerated. Maintainers may remove disruptive content and restrict
participation at their discretion.

## Getting started

### Requirements

- A C11 compiler (GCC or Clang), `make`, and the system math library.
- A POSIX-like environment (Linux, macOS, or Windows via WSL / MSYS2).
- Git.
- Python 3 (optional, for benchmark comparison and integration tests).

### Build

```bash
git clone https://github.com/Amogrotex/Nova-Lang.git
cd Nova-Lang
make -j2
./nova --version
```

## Reporting bugs

Please open a GitHub issue and include:

1. **Version** — output of `./nova --version` and commit hash
   (`git rev-parse --short HEAD`).
2. **Environment** — OS, compiler (`cc --version`), CPU if relevant.
3. **Minimal reproduction** — the smallest `.nv` program that triggers the
   bug, plus exact commands to run it.
4. **Expected vs. actual** — what you expected, what happened, full error
   output and exit code.
5. **C vs. self-hosted** — if relevant, whether the bug occurs in the C VM,
   the Nova-in-Nova VM (`selfhost/`), or both. The differential suite in
   `tests/run_tests.sh` is designed to catch divergences.

Do not report security vulnerabilities as public issues — see
[SECURITY.md](SECURITY.md).

## Proposing features

Open an issue first to discuss the design before writing code, especially
for language or bytecode changes. Include:

- The problem you are solving.
- Proposed syntax / semantics, with examples.
- Impact on the C compiler/VM **and** the self-hosted compiler/VM
  (`selfhost/` must stay in sync — see [ROADMAP.md](ROADMAP.md)).
- Alternatives considered.

Small, focused proposals are more likely to be accepted than large rewrites.

## Development workflow

1. Fork the repository and create a feature branch from `main`.
2. Make focused changes. Keep C (`src/`, `include/`) and Nova
   (`selfhost/`) implementations in sync when touching the language.
3. Add or update tests (see below).
4. Run the full test suite locally before pushing.
5. Open a pull request against `main`.

## Coding style

### C (`src/`, `include/`)

- C11, compiled with `-O2 -Wall -Wextra` (see `Makefile`). The build must
  succeed with **no warnings**.
- Follow the existing style in the file you are editing: 4-space indent,
  `/* ---- Section ---- */` banners, `nova_` prefix for shared helpers.
- Keep headers (`include/*.h`) and implementations in sync.
- Do not add dependencies beyond the C standard library and libm without
  discussion.

### Nova (`selfhost/`, `examples/`, `tests/`)

- Mirror the C implementation's behaviour exactly — bytecode, output, exit
  status, and error messages must match. The differential tests enforce
  this.
- Do not use a builtin name (`print`, `len`, `str`, `error`, `type`,
  `args`, `globals`, …) for a top-level function or variable in the
  self-hosted toolchain; it would shadow the builtin the toolchain needs.

### Markdown

- Keep headings hierarchical, links relative and valid, and code blocks
  runnable. Test every command you document.

## The garbage collector

Nova's C runtime has a precise mark-and-sweep collector (`src/gc.c`). It is
exact, not conservative: an object is freed only when it cannot be reached
from an explicit root set. That makes it fast and predictable, but it also
means **every value the program can still see has to be held by a root**.

The roots are:

- the VM stack, up to the stack pointer;
- the globals (the names are objects too — they are the keys of the global
  index);
- the shared one-character strings;
- the VM's own dictionaries (the global index and the imported modules);
- the call frames — a frame keeps its function alive, and through the
  function its constant pool;
- the exception handlers (they point into the stack);
- the functions the compiler is still building;
- temporary roots (`gc_root_push` / `gc_root_pop`) for objects that only a C
  local holds.

Rules to follow when you change the runtime:

1. **Collection happens at safe points only** — the top of the interpreter
   loop and between statements in the compiler. Never collect from an
   allocation: an object could then be freed between its creation and the
   moment the program stores it somewhere reachable.
2. **A new kind of object has to be traced.** If it can hold another object,
   add it to `mark_children` in `src/gc.c`, and free what it owns in
   `free_object` there too.
3. **A new kind of root has to be marked.** If a value can survive a
   collection, it needs to be reachable from one of the roots above, or
   protected with `gc_root_push`.
4. **A value in a C local is not a root.** If a builtin or the compiler holds
   an object in a local variable, that object can be collected while the
   local is still live. Push it as a root, or make sure no collection can
   happen in between.
5. **Never free an object by hand.** The collector owns the object list;
   `vm_track` links a new object into it.

Run the tests with `--gc-stress` (collect at every safe point) when you touch
the runtime. The differential suite checks that the C VM and the
Nova-in-Nova VM still agree, and `tests/gc_unit.c` checks the collector
itself.

## Tests

```bash
make test                       # run examples
./tests/run_tests.sh --quick    # differential tests (fast)
./tests/run_tests.sh            # + stage-2 bootstrap checks
./tests/run_tests.sh --deep     # + subset of stage-3 checks (slow, high RAM)
```

All tests must pass before a pull request can be merged. If you change
compiler or VM behaviour, add a case to `tests/` (`t*.nv`, `bad/`, or
`rt/`) and, where relevant, a C unit test in `tests/*_unit.c`.

Benchmark changes should be documented in
[bench/RESULTS.md](bench/RESULTS.md) with methodology and caveats — see
that file for the expected format.

## Pull requests

- Keep PRs focused; one logical change per PR.
- Update documentation (`README.md`, `ROADMAP.md`, or the relevant
  sub-README) when behaviour changes.
- Ensure CI passes (`.github/workflows/ci.yml`).
- Describe what changed and how you tested it. Link related issues.

By contributing, you agree that your contributions are licensed under the
[MIT License](LICENSE).
