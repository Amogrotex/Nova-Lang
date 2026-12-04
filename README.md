# 🪐 Nova

[![CI](https://github.com/Amogrotex/Nova-Lang/actions/workflows/ci.yml/badge.svg)](https://github.com/Amogrotex/Nova-Lang/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Version: 0.1.0](https://img.shields.io/badge/version-0.2.0-blue.svg)](CHANGELOG.md)

**A small, bytecode-interpreted programming language built from scratch.**

Nova includes a C compiler and virtual machine, a Nova implementation of its
own compiler and VM, and `niv`, a Git-based package manager. It is an
experimental project focused on learning, bootstrapping, and language design.

> **Status: Experimental (v0.2.0).** Nova is not yet a general-purpose
> replacement for mature languages. See
> [Current limitations](#current-limitations) before using it in production.
> APIs and bytecode may change without notice.

```nova
fn greet(name) {
    return "Hello, " + name + "!";
}

print(greet("world"));
```

## Table of contents

- [At a glance](#at-a-glance)
- [Getting started](#getting-started)
  - [Requirements](#requirements)
  - [Build and run](#build-and-run)
  - [Install (optional)](#install-optional)
  - [Experimental Windows installer](#experimental-windows-installer)
- [Language tour](#language-tour)
- [Memory and the garbage collector](#memory-and-the-garbage-collector)
- [Imports and packages](#imports-and-packages)
- [Nova in Nova](#nova-in-nova)
- [Tests](#tests)
- [Benchmarks](#benchmarks)
- [Current limitations](#current-limitations)
- [Project layout](#project-layout)
- [Documentation](#documentation)
- [Contributing](#contributing)
- [Security](#security)
- [License](#license)

## At a glance

- A handwritten lexer, parser, bytecode compiler, and stack-based VM in C.
- Functions, recursion, arrays, dictionaries, string slicing, imports, and
  `try`/`catch`.
- A Nova-in-Nova compiler and VM in [`selfhost/`](selfhost/).
- Examples, differential tests, and [benchmarks](bench/RESULTS.md).
- `niv` installs packages from Git repositories.

## Getting started

### Requirements

- A C11 compiler (such as GCC or Clang), `make`, and the system math library.
- A POSIX-like environment, such as Linux, macOS, or Windows through WSL.
- Git for cloning the project and using `niv`.
- Python 3 is optional and used by the comparison benchmarks, not by Nova.

### Build and run

```bash
git clone https://github.com/Amogrotex/Nova-Lang.git
cd Nova-Lang
make

./nova --version
./nova -c 'print("Hello, Nova!");'
./nova examples/fizzbuzz.nv
```

Run `./nova` without arguments for the REPL. To run a file of your own:

```bash
./nova path/to/program.nv
```

Arguments after the file name are available to the program through `args()`.
Use `./nova --help` for command-line options.

### Install (optional)

```bash
sudo make install                 # /usr/local/bin by default
# Or install without sudo:
make install PREFIX="$HOME/.local"
```

Make sure the chosen `bin` directory is on your `PATH`. The install target
provides `nova` and the `niv` package-manager command. Uninstall with
`make uninstall` and the same `PREFIX`, if used.

### Experimental Windows installer

On Windows, `build-installer.bat` builds an MSYS2-based `Nova-Setup.exe` using
MSYS2 and Inno Setup. See [Windows build and release instructions](windows/BUILDING.md)
for prerequisites, installer options, updates, and important limitations.
GitHub Actions builds and smoke-tests the installer on a Windows runner;
further testing is needed before distributing it.

`nova --version` also checks the latest GitHub Release. For installed Windows
builds, `nova --update` downloads a published release installer after confirmation.
The updater requires both the installer and its SHA-256 checksum as release
assets; pushing commits alone does not publish an update.

## Language tour

Save the following as `tour.nv` and run it with `./nova tour.nv`:

```nova
// Variables, strings, and slicing
let name = "Nova";
print("Hello, " + name);
print(name[0:2]);                  // No

// Arrays and C-style loops
let numbers = [1, 2, 3];
numbers.push(4);
for (let i = 0; i < len(numbers); i = i + 1) {
    print(numbers[i]);
}

// Dictionaries
let person = {name: "Ada", age: 36};
person.age = 37;
print(person.name, person["age"]); // Ada 37

// Functions and recursion
fn fib(n) {
    if (n < 2) { return n; }
    return fib(n - 1) + fib(n - 2);
}
print(fib(10));                    // 55

// Errors
try {
    error("something went wrong");
} catch (message) {
    print("Caught: " + message);
}
```

Other builtins include `len`, `type`, `str`, `num`, `range`, `keys`, `has`,
`read_file`, `write_file`, `args`, `clock`, `gc`, and `gc_stats`. See
[`examples/`](examples/) and [`src/builtin.c`](src/builtin.c) for more examples
and the complete list. `clock()` measures elapsed time; it is not a wall-clock
date or timestamp.

## Memory and the garbage collector

Nova's C runtime has a precise mark-and-sweep collector. Objects that nothing
can reach any more are freed automatically; the collector runs at safe points
in the interpreter loop and between statements in the compiler, so a program
never sees a value that has been collected.

```nova
for (let i = 0; i < 1000000; i = i + 1) {
    let temporary = "garbage " + str(i);   // freed once it is unreachable
}
gc();                 // collect right now instead of waiting
print(gc_stats());    // {live_bytes, freed_bytes, collections, threshold, enabled}
```

Two command-line options help when you are chasing a memory problem:

```bash
nova --gc-stress program.nv   # collect at every safe point (slow, for testing)
nova --gc-off    program.nv   # turn the collector off entirely
```

The Nova-in-Nova VM in [`selfhost/`](selfhost/) runs on the same collector.
It releases the guest's dead stack slots when a frame returns and when `gc()`
is called, so the host can reclaim the memory behind them. `gc_stats()`
reports the host runtime's collector, so its numbers differ from the ones the
C VM reports for the same program.

## Imports and packages

```nova
import "mylib";
```

Nova searches for a module as `<script directory>/mylib.nv`, `./mylib.nv`,
then `./nova_pkg/mylib/mylib.nv`. A module runs once per VM. Imports currently
share the global namespace; they do not provide isolated module namespaces.

`niv` uses Git to install packages into `./nova_pkg/`:

```bash
./niv init
./niv install username/repository
./niv install https://example.com/user/repository.git
./niv list
./niv remove repository
./niv help
```

Niv supports GitHub `owner/repository` and `https://`, `http://`, `ssh://`,
`git://`, `file://`, and `git@host:path` sources. It invokes Git without a shell,
rejects path-like package names, and will not replace an existing package. The
`nova_pkg` root must be a real directory, not a symbolic link. Removing a package
uses the system `rm` tool; both Git and appropriate shell tools must be installed.
There is currently **no lockfile or commit-pinning support**: clone results can
change as upstream branches move. Inspect sources and use trusted repositories.

Nova includes file and shell builtins and does not sandbox programs. The bundled
[`requests`](nova_pkg/requests/README.md) example invokes `curl` through the
shell; it is not a native HTTP client. It accepts HTTP(S) URLs only, validates
headers and numeric timeouts, and limits redirect protocols, but does not block
private network addresses or protect an application against SSRF. Do not fetch
untrusted URLs without an application-specific network policy. See
[SECURITY.md](SECURITY.md) for the full security boundaries.

## Nova in Nova

The [`selfhost/`](selfhost/) directory contains a lexer, compiler, bytecode
dumper, and VM written in Nova. Run a program using that toolchain:

```bash
./nova selfhost/main.nv examples/fizzbuzz.nv
```

Compare bytecode listings from the C and Nova compilers:

```bash
./nova --dump examples/fizzbuzz.nv > /tmp/nova-c.dump
./nova selfhost/main.nv --dump examples/fizzbuzz.nv > /tmp/nova-selfhost.dump
diff /tmp/nova-c.dump /tmp/nova-selfhost.dump
```

Stage 1 and stage 2 listings match for the self-hosted source files in the
current differential tests. The deep tests also check stage 3 for a subset;
the largest stage-3 cases have not all been verified and can require substantial
memory. The C runtime remains necessary to bootstrap and run this toolchain.
See [ROADMAP.md](ROADMAP.md) for the self-hosting stages and status.

## Tests

```bash
make test                       # run examples
./tests/run_tests.sh --quick    # differential tests, faster selection
./tests/run_tests.sh            # includes stage-2 bootstrap checks
./tests/run_tests.sh --deep     # also checks a subset of stage 3
```

The differential suite compares bytecode, program behavior, and diagnostics
between the C and Nova implementations. It also runs offline Niv and local HTTP
integration tests when Python 3, Git, and curl are available (otherwise it reports
the affected tests as skipped). The deep run is slower and more memory-intensive. `make test` includes the bundled `requests` example, which
uses `curl`.

`make clean` removes compiled build artifacts but preserves `nova_pkg/` and
its installed packages.

## Benchmarks

```bash
./bench/run_bench.sh                  # Nova vs Python
./bench/run_bench.sh --runs 5         # best of five
./bench/run_bench.sh --selfhost        # include Nova-in-Nova at reduced sizes
./nova bench/global_lookup.nv         # targeted global-lookup benchmark
```

See [`bench/RESULTS.md`](bench/RESULTS.md) for measurements, methodology, and
limitations. Results depend on the machine and workload.

## Current limitations

Nova is a work in progress, not yet a general-purpose replacement for mature
languages. Notable current limitations include:

- No closures or anonymous function expressions.
- `for … in` is not implemented in the C compiler; use C-style loops instead.
- Strings are byte-oriented, and imports share a global namespace.
- Fixed stack and frame limits, and a small standard library.
- No lockfile or commit-pinning for `niv`; releases are not digitally signed.
- Windows installer is experimental (MSYS2 POSIX runtime, not native).
- The collector is not generational and does not move objects, so a program
  that keeps a very large live set pays for a full mark-and-sweep pass.

## Project layout

```text
include/       C headers
src/           C lexer, compiler, VM, builtins, and CLI
selfhost/      Nova lexer, compiler, bytecode dumper, and VM
examples/      Example programs
tests/         Differential and runtime tests
bench/         Benchmarks and recorded results
nova_pkg/      Bundled example package and installed packages
windows/       Windows installer build and release instructions
.github/       CI workflows and upgrade research notes
```

## Documentation

| Document | Description |
| --- | --- |
| [README.md](README.md) | This file — overview, quickstart, language tour |
| [Website](https://amogrotex.github.io/Nova-Lang/) | The project site, built from [`site/`](site/) |
| [ROADMAP.md](ROADMAP.md) | Self-hosting roadmap and working notes |
| [CHANGELOG.md](CHANGELOG.md) | Version history |
| [CONTRIBUTING.md](CONTRIBUTING.md) | How to contribute |
| [SECURITY.md](SECURITY.md) | Security policy and boundaries |
| [bench/RESULTS.md](bench/RESULTS.md) | Benchmark measurements and methodology |
| [windows/BUILDING.md](windows/BUILDING.md) | Windows installer and release process |
| [nova_pkg/requests/README.md](nova_pkg/requests/README.md) | Bundled HTTP example (`requests`) |
| [.github/UPGRADE_NOTES.md](.github/UPGRADE_NOTES.md) | Upgrade research and security boundaries |

## Contributing

Contributions are welcome. Please read [CONTRIBUTING.md](CONTRIBUTING.md)
before opening an issue or pull request.

## Security

Please read [SECURITY.md](SECURITY.md). Do not report vulnerabilities as
public issues.

## License

Nova is licensed under the [MIT License](LICENSE). See the `LICENSE` file
for the full text.
