# Security Policy

## Supported versions

| Version | Supported          |
| ------- | ------------------ |
| 0.2.x   | :white_check_mark:  |
| 0.1.x   | :x:                 |
| < 0.1.0 | :x:                 |

Nova is an experimental, pre-1.0 project. Security fixes are applied to
the latest `main` branch and the most recent release only.

## Reporting a vulnerability

**Please do not open a public issue for security vulnerabilities.**

Report privately via GitHub's **Report a vulnerability** button on the
repository's *Security* tab, or contact the maintainer through the
repository owner page.

Include:

- Affected version / commit and platform.
- A minimal reproduction (Nova program, commands, or input files).
- Impact assessment (e.g. code execution, information disclosure,
  denial of service) and any suggested fix.

We will acknowledge receipt, investigate, and coordinate a fix and
disclosure timeline with you. Please allow reasonable time for a patch
before public disclosure.

## Security boundaries — read this first

Nova is **not a sandbox**. Nova programs can:

- Read and write files (`read_file`, `write_file`).
- Execute shell commands and access the network through builtins and
  the bundled `requests` example (which invokes `curl` via the shell).
- Install packages from arbitrary Git repositories via `niv`.

**Never run untrusted Nova code or fetch untrusted URLs without your own
sandboxing and network policy.** In particular:

- The `requests` example does **not** block private/local network
  addresses and does not protect against SSRF. Apply an
  application-specific network policy. See
  [nova_pkg/requests/README.md](nova_pkg/requests/README.md).
- `niv` clones a moving default branch with no lockfile or
  commit-pinning. Inspect package sources and use trusted repositories.
  See [README.md](README.md#imports-and-packages).
- Releases are verified by SHA-256 checksum only; they are **not
  digitally signed**. Verify checksums before installing. See
  [windows/BUILDING.md](windows/BUILDING.md#version-checks-and-release-updates).

This project has not undergone an independent security audit. See
[.github/UPGRADE_NOTES.md](.github/UPGRADE_NOTES.md) for the scope of
the hardening work done to date.

## Denial of service

The runtime has a mark-and-sweep garbage collector, so a program that
allocates and drops objects in a loop does not grow without bound. It does
not, however, protect against the obvious attacks:

- The stack and the frame count are fixed (`STACK_MAX`, `FRAMES_MAX`), and a
  program that recurses too deeply gets a "call stack overflow" error.
- Deeply nested data structures are still bounded by the stack of the
  collector's marker, which is a worklist rather than the C stack, so
  marking itself does not overflow. Printing a very deeply nested value can
  still recurse.
- A program that keeps a very large live set alive will use the memory that
  live set needs. The collector frees what is unreachable, not what is
  reachable.

Run untrusted Nova code with an operating-system level limit on time and
memory, not with the runtime alone.
