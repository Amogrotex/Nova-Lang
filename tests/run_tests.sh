#!/usr/bin/env bash
# Differential test suite for Nova's self-hosting toolchain.
#
#   tests/run_tests.sh            run everything
#   tests/run_tests.sh --quick    skip the stage-2 self-compilation
#   tests/run_tests.sh --deep     also run the stage-3 self-compilation (slow)
#
# 1. bytecode    every program must compile to the same bytes with the C
#                compiler and with the Nova-in-Nova compiler (--dump diff)
# 2. behaviour   every program must print the same on the C VM and on the
#                Nova-in-Nova VM, and exit with the same status
# 3. diagnostics programs in tests/bad must be rejected by both compilers
# 4. runtime     programs in tests/rt must fail at run time with the same
#                message on both VMs
# 5. bootstrap   selfhost/*.nv compiled by the stage-1 and by the stage-2
#                compiler must be byte-identical (the self-hosting fixpoint)
# 6. deep        (--deep only) the stage-2 toolchain compiles and runs a third
#                copy of itself; its bytecode must match stage 1 as well
#
# "Stage 1" is selfhost/*.nv compiled by the C compiler and run on the C VM.
# "Stage 2" is selfhost/*.nv compiled by stage 1 and run on the stage-1 VM.

set -u
cd "$(dirname "$0")/.."

NOVA=./nova
MAIN=selfhost/main.nv
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

quick=0
deep=0
[ "${1:-}" = "--quick" ] && quick=1
[ "${1:-}" = "--deep" ] && deep=1

pass=0
fail=0
failed_names=""

ok()   { pass=$((pass + 1)); }
bad()  { fail=$((fail + 1)); failed_names="$failed_names $1"; printf '  FAIL %s: %s\n' "$1" "$2"; }
section() { printf '\n== %s ==\n' "$1"; }

# Programs that need the network or print timings are not comparable.
skip_run() {
    case "$1" in
        *bench.nv|*http_demo.nv) return 0 ;;
    esac
    return 1
}

section "1+2. bytecode and behaviour: C toolchain vs Nova-in-Nova"
for f in tests/t*.nv examples/*.nv selfhost/*.nv; do
    name=$(basename "$f")

    # --- bytecode ---
    $NOVA --dump "$f" > "$TMP/c.dump" 2> "$TMP/c.dump.err"; rc_c=$?
    $NOVA $MAIN --dump "$f" > "$TMP/nv.dump" 2> "$TMP/nv.dump.err"; rc_nv=$?
    if [ $rc_c -ne $rc_nv ]; then
        bad "$name" "dump exit codes differ (C=$rc_c nova=$rc_nv)"
    elif ! cmp -s "$TMP/c.dump" "$TMP/nv.dump"; then
        bad "$name" "bytecode differs"
        diff "$TMP/c.dump" "$TMP/nv.dump" | head -8 | sed 's/^/      /'
    else
        ok
    fi

    # --- behaviour ---
    if skip_run "$f"; then continue; fi
    $NOVA "$f" > "$TMP/c.out" 2> "$TMP/c.err"; rc_c=$?
    $NOVA $MAIN "$f" > "$TMP/nv.out" 2> "$TMP/nv.err"; rc_nv=$?
    if [ $rc_c -ne $rc_nv ]; then
        bad "$name" "exit codes differ (C=$rc_c nova=$rc_nv)"
        sed 's/^/      /' "$TMP/nv.err" | head -5
    elif [ $rc_c -ne 0 ]; then
        # Both failed. The C VM reports on stderr, the Nova toolchain on
        # stdout; make sure the Nova toolchain said something too.
        if [ ! -s "$TMP/nv.out" ] && [ ! -s "$TMP/nv.err" ]; then
            bad "$name" "the Nova toolchain failed silently"
        else
            ok
        fi
    elif ! cmp -s "$TMP/c.out" "$TMP/nv.out"; then
        bad "$name" "output differs"
        diff "$TMP/c.out" "$TMP/nv.out" | head -8 | sed 's/^/      /'
    else
        ok
    fi
done
printf '  %d checks passed, %d failed\n' "$pass" "$fail"

section "3. diagnostics: programs that must not compile"
p3=$pass; f3=$fail
for f in tests/bad/*.nv; do
    name=$(basename "$f")
    # The first line of the C compiler's report is
    # "<file>:<line>: Error: <message>"; the Nova-in-Nova compiler has to
    # print the same line (on stdout).
    $NOVA "$f" > /dev/null 2> "$TMP/c.err"; rc_c=$?
    timeout 20 $NOVA $MAIN "$f" > "$TMP/nv.out" 2> /dev/null; rc_nv=$?
    c_line=$(head -1 "$TMP/c.err")
    nv_line=$(head -1 "$TMP/nv.out")
    if [ $rc_c -eq 0 ]; then
        bad "$name" "the C compiler accepted it"
    elif [ $rc_nv -eq 0 ]; then
        bad "$name" "the Nova-in-Nova compiler accepted it"
    elif [ $rc_nv -eq 124 ]; then
        bad "$name" "the Nova-in-Nova compiler hung"
    elif [ "$c_line" != "$nv_line" ]; then
        bad "$name" "diagnostics differ"
        printf '      C   : %s\n      Nova: %s\n' "$c_line" "$nv_line"
    else
        ok
    fi
done
printf '  %d checks passed, %d failed\n' "$((pass - p3))" "$((fail - f3))"

section "4. runtime errors: programs that must fail the same way"
p4=$pass; f4=$fail
for f in tests/rt/*.nv; do
    name=$(basename "$f")
    $NOVA "$f" > "$TMP/c.out" 2> "$TMP/c.err"; rc_c=$?
    $NOVA $MAIN "$f" > "$TMP/nv.out" 2> "$TMP/nv.err"; rc_nv=$?
    # The C VM writes "<file>:<line>: Runtime Error: <msg>" to stderr.
    msg=$(sed -n 's/.*Runtime Error: //p' "$TMP/c.err" | head -1)
    if [ $rc_c -eq 0 ]; then
        bad "$name" "the C VM did not fail"
    elif [ $rc_c -ne $rc_nv ]; then
        bad "$name" "exit codes differ (C=$rc_c nova=$rc_nv)"
    elif [ -n "$msg" ] && ! grep -qF "Runtime Error: $msg" "$TMP/nv.out"; then
        bad "$name" "message differs (C: $msg)"
        head -3 "$TMP/nv.out" | sed 's/^/      /'
    else
        ok
    fi
done
printf '  %d checks passed, %d failed\n' "$((pass - p4))" "$((fail - f4))"

if [ $quick -eq 1 ]; then
    section "5. bootstrap (skipped: --quick)"
else
    section "5. bootstrap: stage-1 and stage-2 images of the toolchain"
    p5=$pass; f5=$fail
    for f in selfhost/*.nv; do
        name=$(basename "$f")
        $NOVA $MAIN --dump "$f" > "$TMP/s1.dump" 2> "$TMP/s1.err"; rc1=$?
        # stage 2 = the toolchain compiled by stage 1, running on the
        # stage-1 VM, compiling the toolchain again.
        timeout 300 $NOVA $MAIN $MAIN --dump "$f" > "$TMP/s2.dump" 2> "$TMP/s2.err"; rc2=$?
        if [ $rc1 -ne 0 ] || [ $rc2 -ne 0 ]; then
            bad "$name" "self-compilation failed (stage1=$rc1 stage2=$rc2)"
            sed 's/^/      /' "$TMP/s2.err" | head -5
        elif ! cmp -s "$TMP/s1.dump" "$TMP/s2.dump"; then
            bad "$name" "stage-1 and stage-2 bytecode differ"
            diff "$TMP/s1.dump" "$TMP/s2.dump" | head -8 | sed 's/^/      /'
        else
            ok
            printf '  %-16s stage1 == stage2 (%s bytes of listing)\n' \
                "$name" "$(wc -c < "$TMP/s1.dump" | tr -d ' ')"
        fi
    done
    # And the stage-2 toolchain has to behave like stage 1.
    $NOVA examples/fizzbuzz.nv > "$TMP/c.out" 2>&1
    timeout 300 $NOVA $MAIN $MAIN examples/fizzbuzz.nv > "$TMP/s2.out" 2>&1
    if cmp -s "$TMP/c.out" "$TMP/s2.out"; then
        ok
        printf '  %-16s stage-2 toolchain runs fizzbuzz like the C VM\n' "fizzbuzz"
    else
        bad "fizzbuzz" "stage-2 toolchain output differs"
        diff "$TMP/c.out" "$TMP/s2.out" | head -8 | sed 's/^/      /'
    fi
    printf '  %d checks passed, %d failed\n' "$((pass - p5))" "$((fail - f5))"
fi

if [ $deep -eq 1 ]; then
    section "6. deep bootstrap: a third copy of the toolchain, compiled and run by stage 2"
    p6=$pass; f6=$fail
    # Three levels of interpretation, so this is slow and memory hungry (the
    # C VM has no garbage collector). Only the small files are checked here;
    # lexer.nv needs about 1.5 GB, vm.nv and compiler.nv more than 2 GB.
    for f in selfhost/opcodes.nv selfhost/main.nv selfhost/dump.nv; do
        name=$(basename "$f")
        $NOVA $MAIN --dump "$f" > "$TMP/s1.dump" 2> "$TMP/s1.err"; rc1=$?
        timeout 900 $NOVA $MAIN $MAIN $MAIN --dump "$f" > "$TMP/s3.dump" 2> "$TMP/s3.err"; rc3=$?
        if [ $rc1 -ne 0 ] || [ $rc3 -ne 0 ]; then
            bad "$name" "stage 3 failed (stage1=$rc1 stage3=$rc3)"
            sed 's/^/      /' "$TMP/s3.err" | head -5
        elif ! cmp -s "$TMP/s1.dump" "$TMP/s3.dump"; then
            bad "$name" "stage-1 and stage-3 bytecode differ"
            diff "$TMP/s1.dump" "$TMP/s3.dump" | head -8 | sed 's/^/      /'
        else
            ok
            printf '  %-16s stage1 == stage3 (%s bytes of listing)\n' \
                "$name" "$(wc -c < "$TMP/s1.dump" | tr -d ' ')"
        fi
    done
    printf '  %d checks passed, %d failed\n' "$((pass - p6))" "$((fail - f6))"
fi

section "C runtime: string hash and dictionary collision unit test"
if ${CC:-cc} -std=c11 -D_POSIX_C_SOURCE=200809L -Iinclude \
    tests/string_hash_unit.c src/value.c src/core.c -lm -o "$TMP/string_hash_unit" \
    > "$TMP/hash-build.log" 2>&1 && "$TMP/string_hash_unit" > "$TMP/hash-unit.log" 2>&1; then
    ok
    echo '  string hash unit passed'
else
    bad 'string_hash_unit' 'build or test failed'
    cat "$TMP/hash-build.log" "$TMP/hash-unit.log" 2>/dev/null | sed 's/^/      /'
fi

section "C runtime: validated global cache unit test"
if ${CC:-cc} -std=c11 -D_POSIX_C_SOURCE=200809L -Iinclude \
    tests/global_cache_unit.c src/core.c src/value.c src/chunk.c src/lexer.c \
    src/compiler.c src/vm.c src/gc.c src/builtin.c src/niv.c src/diag.c -lm \
    -o "$TMP/global_cache_unit" > "$TMP/cache-build.log" 2>&1 && \
    "$TMP/global_cache_unit" > "$TMP/cache-unit.log" 2>&1; then
    ok
    echo '  global cache unit passed'
else
    bad 'global_cache_unit' 'build or test failed'
    cat "$TMP/cache-build.log" "$TMP/cache-unit.log" 2>/dev/null | sed 's/^/      /'
fi

section "C runtime: garbage collector unit test"
if ${CC:-cc} -std=c11 -D_POSIX_C_SOURCE=200809L -Iinclude \
    tests/gc_unit.c src/core.c src/value.c src/chunk.c src/lexer.c \
    src/compiler.c src/vm.c src/gc.c src/builtin.c src/niv.c src/diag.c -lm \
    -o "$TMP/gc_unit" > "$TMP/gc-build.log" 2>&1 && \
    "$TMP/gc_unit" > "$TMP/gc-unit.log" 2>&1; then
    ok
    echo '  gc unit passed'
else
    bad 'gc_unit' 'build or test failed'
    cat "$TMP/gc-build.log" "$TMP/gc-unit.log" 2>/dev/null | sed 's/^/      /'
fi

section "C runtime: the collector does not change what a program sees"
if $NOVA tests/t16_gc.nv > "$TMP/gc-normal.out" 2>&1 && \
   $NOVA --gc-stress tests/t16_gc.nv > "$TMP/gc-stress.out" 2>&1 && \
   $NOVA --gc-off    tests/t16_gc.nv > "$TMP/gc-off.out"    2>&1; then
    if diff -q "$TMP/gc-normal.out" "$TMP/gc-stress.out" >/dev/null && \
       diff -q "$TMP/gc-normal.out" "$TMP/gc-off.out"    >/dev/null; then
        ok
        echo '  collector on, stressed and off produce the same output'
    else
        bad 'gc_modes' 'the output differs between the collector modes'
        diff "$TMP/gc-normal.out" "$TMP/gc-stress.out" | sed 's/^/      /'
    fi
else
    bad 'gc_modes' 'a collector mode failed to run'
fi

section "Package manager and local HTTP integration"
if command -v python3 >/dev/null 2>&1 && command -v git >/dev/null 2>&1; then
    if python3 tests/test_niv.py > "$TMP/niv.log" 2>&1; then
        ok; sed 's/^/  /' "$TMP/niv.log"
    else
        bad 'niv_integration' 'offline package manager test failed'
        sed 's/^/      /' "$TMP/niv.log"
    fi
else
    echo '  skipped niv integration (requires Python 3 and Git)'
fi
if command -v python3 >/dev/null 2>&1 && command -v curl >/dev/null 2>&1; then
    if python3 tests/test_requests.py > "$TMP/requests.log" 2>&1; then
        ok; sed 's/^/  /' "$TMP/requests.log"
    else
        bad 'requests_integration' 'local HTTP integration test failed'
        sed 's/^/      /' "$TMP/requests.log"
    fi
else
    echo '  skipped requests integration (requires Python 3 and curl)'
fi
if [ -e /dev/full ]; then
    if "$NOVA" -c 'assert(write_file("/dev/full", "x") == false);' > "$TMP/write.log" 2>&1; then
        ok; echo '  write_file reports a failed write/close'
    else
        bad 'write_file_failure' 'failure was not reported'
        sed 's/^/      /' "$TMP/write.log"
    fi
fi

section "CLI: release update checks"
if bash tests/test_update_cli.sh > "$TMP/update-cli.log" 2>&1; then
    ok
    sed 's/^/  /' "$TMP/update-cli.log"
else
    bad 'update_cli' 'release check tests failed'
    sed 's/^/      /' "$TMP/update-cli.log"
fi

printf '\nTOTAL: %d passed, %d failed\n' "$pass" "$fail"
if [ $fail -ne 0 ]; then
    printf 'failed:%s\n' "$failed_names"
    exit 1
fi
exit 0
