# Changelog

All notable changes to Nova will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

> Nova is pre-1.0 (currently `0.2.x`). APIs and bytecode may change in
> minor releases. See [README.md](README.md#current-limitations) for
> current limitations.

## [Unreleased]

- No unreleased changes yet.

## [0.2.0] - 2026-12-04

### Added

- A precise mark-and-sweep garbage collector in the C runtime
  (`src/gc.c`, `include/gc.h`). Objects that nothing can reach any more are
  freed automatically; collection happens at safe points in the interpreter
  loop and between statements in the compiler, so a program never observes a
  value that has been collected.
- `gc()` builtin: run the collector now. `gc_stats()` builtin: report the
  live bytes, the freed bytes, the number of collections and the threshold.
- `--gc-stress` command-line option (collect at every safe point) and
  `--gc-off` (turn the collector off).
- The Nova-in-Nova VM releases the guest's dead stack slots when a frame
  returns and when `gc()` is called, so the host collector can reclaim the
  memory behind them.
- `tests/t16_gc.nv` (differential test) and `tests/gc_unit.c` (C unit test).
- The project website (`site/`), built to `docs/` and deployed to GitHub
  Pages by `.github/workflows/pages.yml`.
- `LICENSE`: the MIT text the README already claimed. Its absence was a
  legal blocker.
- `CHANGELOG.md`: the release history, in Keep a Changelog format.
- `CONTRIBUTING.md`: how to report bugs, propose features, the coding style
  for C and for Nova, the test commands, and the invariants the garbage
  collector relies on.
- `SECURITY.md`: supported versions, how to report a vulnerability privately,
  and the security boundaries -- Nova is not a sandbox, the bundled
  requests example is not an SSRF defence, niv has no lockfile, releases
  are checksummed but not signed.

### Fixed

- The chunk of a compiled function was never freed. It is now released with
  the function it belongs to.

### Changed

- The stage-3 bootstrap of `selfhost/vm.nv` needs about 17 MB of memory
  instead of more than 1.6 GB, because the collector reclaims the objects
  the toolchain leaves behind. See [ROADMAP.md](ROADMAP.md).
- The README, ROADMAP, benchmark results, Windows build notes, the `requests`
  readme and the upgrade notes were rewritten for release: table of
  contents, status headers, and the caveats that were already implied
  stated up front.

## [0.1.0] - 2026-12-03

Initial public release of the Nova programming language.

### Added

- Handwritten lexer, Pratt parser, bytecode compiler, and stack-based VM
  in C (`src/`, `include/`), built with `make` (C11, `-O2`).
- Language features: functions, recursion, arrays, dictionaries, string
  slicing (`x[a:b]`), imports, and `try`/`catch`.
- Builtins including `len`, `type`, `str`, `num`, `range`, `keys`, `has`,
  `read_file`, `write_file`, `args`, `clock`, `write`, `globals`, `join`,
  and `exit` (see `src/builtin.c`).
- CLI: REPL, `nova <file.nv> [args...]`, `nova -c <code>`,
  `nova --dump <file>`, `nova --version`, `nova --help`.
- `niv`, a Git-based package manager (`./niv init|install|list|remove`),
  dispatching on `argv[0]` from the same binary.
- Nova-in-Nova (self-hosted) toolchain in `selfhost/`: lexer, compiler,
  bytecode dumper, and VM written in Nova. Stage-1 and stage-2 bytecode
  listings match for the self-hosted sources (fixpoint reached).
- Examples in `examples/`, differential test suite in `tests/`
  (bytecode, behaviour, diagnostics, runtime errors, bootstrap), and
  benchmarks in `bench/` with recorded results in `bench/RESULTS.md`.
- Experimental Windows installer (`build-installer.bat`, Inno Setup,
  MSYS2) with GitHub Actions build + smoke test and `nova --update`
  support. See [windows/BUILDING.md](windows/BUILDING.md).
- Bundled `requests` HTTP example package in `nova_pkg/requests/`
  (curl-based; see its README for security limitations).
- GitHub Actions CI (`.github/workflows/ci.yml`) running
  `tests/run_tests.sh --quick` on Ubuntu.

### Performance

- Single-character string cache in the C VM.
- Inlined value constructors/comparisons in `include/value.h`.
- Cached immutable string hashes (FNV-1a) for dictionary/global lookup.
- Validated global-slot hints for repeated global lookups.
- See [bench/RESULTS.md](bench/RESULTS.md) for measurements and
  methodology.

### Known limitations

- No garbage collector; objects are retained until the VM exits.
- No closures or anonymous functions; no `for...in` in the C compiler.
- Byte-oriented strings; imports share a global namespace.
- No lockfile or commit-pinning for `niv`; no signed releases
  (SHA-256 checksum only).
- Windows build is experimental (MSYS2 POSIX runtime, not native).

[Unreleased]: https://github.com/Amogrotex/Nova-Lang/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/Amogrotex/Nova-Lang/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/Amogrotex/Nova-Lang/releases/tag/v0.1.0
