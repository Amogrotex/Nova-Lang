#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if ! command -v gcc >/dev/null || ! command -v ldd >/dev/null; then
    echo 'MSYS gcc and ldd are required. In MSYS2 MSYS run: pacman -S --needed gcc' >&2
    exit 1
fi
case "$(gcc -dumpmachine)" in
    *cygwin*|*msys*) ;;
    *) echo 'Use the MSYS compiler, not a MinGW/UCRT compiler. Open MSYS2 MSYS and install gcc.' >&2; exit 1 ;;
esac
runtime_version=$(sed -n 's/^#define NOVA_VERSION "\([^"]*\)"/\1/p' include/nova.h)
installer_version=$(sed -n 's/^#define NovaVersion "\([^"]*\)"/\1/p' windows/nova-setup.iss)
if [ -z "$runtime_version" ] || [ "$runtime_version" != "$installer_version" ]; then
    echo 'Version mismatch: update NOVA_VERSION and NovaVersion to the same value.' >&2
    exit 1
fi
mkdir -p windows/staging
rm -f windows/staging/nova.exe windows/staging/nova-update.ps1 windows/staging/msys-*.dll
# Every file in src/ is compiled, so a new source file can never be left out
# of the Windows build the way the collector's gc.c once was.
sources=$(ls src/*.c)
gcc -O2 -Wall -Wextra -Wno-unused-parameter -Wno-clobbered \
    -std=c11 -D_POSIX_C_SOURCE=200809L -Iinclude -Wl,--stack,8388608 \
    $sources \
    -lm -o windows/staging/nova.exe
cp windows/nova-update.ps1 windows/staging/nova-update.ps1
# Bundle the MSYS runtime DLLs that ldd reports. Windows system DLLs are not copied.
ldd windows/staging/nova.exe > windows/staging/dependencies.txt
cat windows/staging/dependencies.txt
while IFS= read -r dll; do
    [ -z "$dll" ] || cp -L "$dll" windows/staging/
done < <(awk '/=> \/usr\/bin\/msys-[^ ]+\.dll/ {print $3}' windows/staging/dependencies.txt | sort -u)
if [ ! -f windows/staging/msys-2.0.dll ]; then
    echo 'Missing MSYS2 runtime: ldd did not find /usr/bin/msys-2.0.dll.' >&2
    exit 1
fi
if grep -qi 'not found' windows/staging/dependencies.txt; then
    echo 'A runtime dependency was not found; installer build stopped.' >&2
    exit 1
fi
echo 'Build complete: windows/staging/nova.exe'
