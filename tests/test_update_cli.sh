#!/usr/bin/env bash
# Deterministic POSIX tests: no network calls or real installer launches.
set -eu
cd "$(dirname "$0")/.."
case "$(uname -s)" in
  CYGWIN*|MSYS*) echo 'POSIX curl checks skipped on MSYS/Cygwin'; exit 0 ;;
esac
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat > "$tmp/curl" <<'CURL'
#!/bin/sh
if [ "${FAKE_FAIL:-0}" = 1 ]; then exit 22; fi
printf '%s\n' '{"tag_name":"v1.2.3"}'
CURL
chmod +x "$tmp/curl"
version=$(sed -n 's/^#define NOVA_VERSION "\([^"]*\)"/\1/p' include/nova.h)
[ -n "$version" ]
result=$(PATH="$tmp:$PATH" ./nova --version)
printf '%s\n' "$result" | grep -F "Nova v$version" >/dev/null
printf '%s\n' "$result" | grep -F 'Latest GitHub release: v1.2.3' >/dev/null
result=$(FAKE_FAIL=1 PATH="$tmp:$PATH" ./nova --version)
printf '%s\n' "$result" | grep -F 'GitHub release check unavailable' >/dev/null
if ./nova --update > "$tmp/update.out" 2>&1; then
    echo 'Expected update to fail on non-Windows builds' >&2; exit 1
fi
grep -F 'only for the Windows installer' "$tmp/update.out" >/dev/null
echo 'update CLI tests passed'
