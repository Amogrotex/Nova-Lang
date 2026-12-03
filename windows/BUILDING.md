# Experimental Windows installer and updates

This builds a Windows EXE against the MSYS2 POSIX runtime, not a standalone
native Windows port. GitHub Actions builds and silently installs it on a Windows
runner, then checks that the installed executable runs a simple program. This
is a smoke test, not complete validation; test thoroughly before distributing.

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
are retained for 30 days and are not automatically GitHub Releases.

The installer can add Nova
to the user's PATH, create a Start menu folder shortcut, and register Nova in
**Open with** for `.nv` files; these are setup choices. It does not override an
existing default `.nv` application. Open a new terminal after changing PATH.
The uninstaller does **not** remove the PATH entry, to avoid removing an entry
that was present before installation. Remove it manually if no longer wanted.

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

**No GitHub Release is currently published.** The updater will report that
until one is created; pushing to `main` alone does not create an update.

## Publish a release

1. Update `NOVA_VERSION` in `include/nova.h` and `NovaVersion` in
   `windows/nova-setup.iss` to the same version. Commit and test the source.
2. Build and test the installer with `build-installer.bat` on Windows.
3. Create a GitHub Release with a tag matching the version, for example
   `v0.1.1`, and publish it (not as a draft or prerelease).
4. Attach **both** generated files, with these exact names:
   `Nova-Setup.exe` and `Nova-Setup.exe.sha256`.
5. Test `nova --version` and `nova --update` from an older installation.

Release tags must be `vMAJOR.MINOR.PATCH` (or without the `v`), optionally with
a suffix such as `-rc.1`. A different latest tag is not necessarily newer;
verify release ordering before accepting an update.
