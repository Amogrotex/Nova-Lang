# Experimental Windows installer and updates

> **Status: Experimental.** This builds a Windows EXE against the MSYS2
> POSIX runtime, not a standalone native Windows port. GitHub Actions
> builds and silently installs it on a Windows runner, then checks that
> the installed executable runs a simple program. This is a smoke test,
> not complete validation; test thoroughly before distributing.
> See [SECURITY.md](../SECURITY.md) for release verification notes.

## Table of contents

- [Prerequisites](#prerequisites)
- [Build](#build)
- [Version checks and release updates](#version-checks-and-release-updates)
- [Publish a release automatically](#publish-a-release-automatically)

## Prerequisites

1. Install MSYS2, normally at `C:\msys64`.
2. Open **MSYS2 MSYS** (not UCRT64/MINGW), update it with `pacman -Syu`, then
   install the MSYS compiler with `pacman -S --needed gcc`.
3. Install Inno Setup 6, including the `ISCC.exe` compiler.
4. Make sure Windows PowerShell is available. Git is needed to clone Nova and
   for `niv` package installation.

If MSYS2 or Inno Setup is installed somewhere nonstandard, set `MSYS2_ROOT` to
its installation directory and `ISCC` to the full path to `ISCC.exe` before
running the batch file.

## Build

From Command Prompt or PowerShell in the repository directory:

```bat
build-installer.bat
```

The batch file builds `windows/staging/nova.exe`, copies detected MSYS runtime
DLLs, runs Inno Setup, and creates:

- `installer-output/Nova-Setup.exe`
- `installer-output/Nova-Setup.exe.sha256`

It does not install the result or publish a release. Alternatively, the
**Build Windows installer** GitHub Actions workflow builds and smoke-tests the
installer on pushes, pull requests, and manual runs. Download the
`Nova-Windows-Installer` artifact from a successful run's summary. Artifacts
are retained for 30 days. A push of a matching version tag also automatically
publishes a GitHub Release after the Windows build and smoke test pass.

The installer can add Nova to the user's PATH, create a Start menu folder
shortcut, and register Nova in **Open with** for `.nv` files; these are setup
choices. It does not override an existing default `.nv` application. Open a
new terminal after changing PATH. The uninstaller does **not** remove the
PATH entry, to avoid removing an entry that was present before installation.
Remove it manually if no longer wanted.

Test installation, PATH, Open With, uninstallation, updates, `nova -c`, and your
programs on a clean Windows machine before distributing. The POSIX runtime may
require more than its DLL for features such as shell execution and `niv`; those
features also need appropriate MSYS tools and Git. Review the MSYS2 runtime's
license and redistribution requirements before shipping.

## Version checks and release updates

```text
nova --version
nova --update
```

`--version` prints the installed version and checks GitHub's latest published
release. It remains usable when the check fails. On non-Windows builds it uses
`curl`; on this Windows build it uses Windows PowerShell.

`--update` is currently implemented for the MSYS Windows installer only. It
checks GitHub Releases, asks for confirmation, downloads the setup and its
SHA-256 file from the Nova-Lang repository, verifies the hash, then starts the
installer. It does not silently install or update from an arbitrary branch.
A checksum checks integrity, not publisher identity; releases are not currently
signed. The installer still needs normal user interaction. Temporary update
files may remain in the system temp directory.

Pushing to `main` alone does not create an update. A published GitHub Release
must exist before the updater can find it.

## Publish a release automatically

1. Set `NOVA_VERSION` in `include/nova.h` and `NovaVersion` in
   `windows/nova-setup.iss` to the same version. Commit, test and push it.
2. Create and push the matching version tag, for example:

   ```bash
   git tag v0.1.1
   git push origin v0.1.1
   ```

3. The Windows workflow checks both version fields, builds the installer and
   smoke-tests it. Only after those succeed, a separate job creates a draft
   GitHub Release, uploads `Nova-Setup.exe` and `Nova-Setup.exe.sha256`, and
   publishes it. A normal `main` push builds artifacts but does not publish.
4. Check the Actions run and test `nova --version` and `nova --update` from an
   older installation before relying on the release.

Use tags like `v0.1.1`; suffixes such as `v0.1.1-rc.1` are published as
prereleases and do not appear in GitHub's latest stable release endpoint.
The workflow refuses to overwrite an existing release. If a failed run leaves
an incomplete draft, inspect and remove or finish it manually before retrying.
A different latest tag is not necessarily newer; verify the version before
accepting an update. Checksums are not digital signatures.
