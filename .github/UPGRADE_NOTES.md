# Upgrade research and boundaries

> **Date:** 2026-12-03
> **Scope:** Hardening of `niv` and the bundled HTTP example, plus runtime
> correctness fixes. This is not an independent security audit or a sandbox.
> See [SECURITY.md](../SECURITY.md) for reporting and boundaries.

## Table of contents

- [Research](#research)
- [Tests](#tests)
- [Runtime / source corrections](#runtime--source-corrections)
- [Performance note](#performance-note)

## Research

The 2026-12-03 upgrade prioritizes preserving user packages and reducing the
risks of shelling out from Niv and the bundled HTTP example.

- [OWASP OS Command Injection Defense](https://cheatsheetseries.owasp.org/cheatsheets/OS_Command_Injection_Defense_Cheat_Sheet.html)
  recommends avoiding shell command construction, separating command arguments,
  and validating inputs. Niv now uses argument-vector process execution, while
  the Nova requests example still needs a shell and uses strict validation and
  per-argument quoting.
- [Git clone documentation](https://git-scm.com/docs/git-clone) describes the
  shallow clone in use. Niv still clones a moving default branch: there is no
  lockfile or commit pinning yet, and Git configuration and transport helpers
  remain part of the user's trust environment.
- [Everything curl: URL globbing](https://everything.curl.dev/cmdline/urls/globbing.html)
  describes why `--globoff` prevents URL expansion into multiple transfers.
  [curl redirect protocol options](https://github.com/curl/curl/blob/master/docs/cmdline-opts/proto-redir.md)
  document restricting redirect schemes. The example does both, but cannot
  validate resolved addresses or redirect hosts and therefore is not an SSRF
  defense.
- [GitHub Actions secure use](https://docs.github.com/en/actions/reference/security/secure-use)
  recommends least-privilege tokens and reviewed, pinned actions. The added CI
  job uses read-only contents access; action version tags have not yet been
  converted to verified immutable commit pins.

## Tests

Tests cover both Nova compilers, two VMs, local Git repositories and a loopback
HTTP server. This is not an independent security audit or a sandbox.

## Runtime / source corrections

Runtime/source corrections include accurate dictionary live-entry counts after
deletion, tombstone-aware rehashing (avoiding unbounded growth during churn),
and reporting write and close failures from `write_file`. These have regression
tests; they do not add a language-level dictionary deletion API.

## Performance note

An eight-run interleaved sanity comparison against the prior build gave a
median 0.439836 s → 0.457974 s on the dictionary benchmark (about 4% slower),
while calls and strings were within about 2% on that run. This is a small,
noisy sample, not a universal performance conclusion; the change prioritizes
correct deletion and bounded tombstone churn.
