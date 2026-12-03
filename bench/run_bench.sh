#!/usr/bin/env bash
# run_bench.sh - Nova vs Python on a handful of small benchmarks.
#
#   bench/run_bench.sh                every benchmark: Nova (C VM) vs python3
#   bench/run_bench.sh fib loop       only the named benchmarks
#   bench/run_bench.sh --runs 5       best of 5 runs instead of 3
#   bench/run_bench.sh --selfhost     also time the Nova-in-Nova VM
#                                     (selfhost/main.nv running on the C VM) at
#                                     a reduced size, beside the C VM and
#                                     python3 at the same size
#
# Every benchmark is the same algorithm in both languages. It prints
#   result: <checksum>
#   time:   <seconds>
# and takes an optional size argument. The checksums must agree.

set -u
cd "$(dirname "$0")/.."

NOVA=./nova
MAIN=selfhost/main.nv
PY=${PYTHON:-python3}
ALL="fib calls loop sieve array dict strings"
RUNS=3
SELFHOST=0
NAMES=""

while [ $# -gt 0 ]; do
    case "$1" in
        --runs) RUNS=$2; shift 2 ;;
        --selfhost) SELFHOST=1; shift ;;
        -h|--help) sed -n '2,15p' "$0"; exit 0 ;;
        *) NAMES="$NAMES $1"; shift ;;
    esac
done
[ -z "$NAMES" ] && NAMES=$ALL

run_nova() { $NOVA "$1" ${2:+"$2"} 2>&1; }
run_py()   { $PY "$1" ${2:+"$2"} 2>&1; }
run_self() { $NOVA $MAIN "$1" ${2:+"$2"} 2>&1; }

# best <runner> <file> [size]  ->  "<fastest time> <checksum>", or FAILED
best() {
    local runner=$1 file=$2 size=${3:-}
    local best="" res="" out t r i
    for ((i = 0; i < RUNS; i++)); do
        if [ -n "$size" ]; then out=$($runner "$file" "$size"); else out=$($runner "$file"); fi
        if [ $? -ne 0 ]; then echo "FAILED"; return 1; fi
        t=$(printf '%s\n' "$out" | awk '/^time:/ {print $2; exit}')
        r=$(printf '%s\n' "$out" | awk '/^result:/ {print $2; exit}')
        if [ -z "$t" ] || [ -z "$r" ]; then echo "FAILED"; return 1; fi
        if [ -z "$best" ] || awk "BEGIN { exit !($t < $best) }"; then best=$t; fi
        res=$r
    done
    echo "$best $res"
}

# Size used for the Nova-in-Nova VM, which is far slower than the C VM.
small_size() {
    case "$1" in
        fib)     echo 24 ;;
        calls)   echo 200000 ;;
        loop)    echo 200000 ;;
        sieve)   echo 100000 ;;
        array)   echo 100000 ;;
        dict)    echo 50000 ;;
        strings) echo 50000 ;;
        *)       echo "" ;;
    esac
}

printf '%s\n' "Nova ($($NOVA --version 2>/dev/null | head -1)) vs $($PY --version 2>&1) - best of $RUNS, seconds"
printf '%s\n' "ratio = nova / python; below 1.00 means Nova is faster"
printf '\n%-9s %13s %13s %11s\n' benchmark "nova (C VM)" python3 "nova/python"

fail=0
for b in $NAMES; do
    nv=$(best run_nova "bench/$b.nv")
    py=$(best run_py "bench/$b.py")
    if [ "$nv" = "FAILED" ] || [ "$py" = "FAILED" ]; then
        printf '%-9s %s\n' "$b" "FAILED (nova: $nv, python: $py)"
        fail=1
        continue
    fi
    nt=${nv% *}; nr=${nv#* }
    pt=${py% *}; pr=${py#* }
    if [ "$nr" != "$pr" ]; then
        printf '%-9s result mismatch: nova %s, python %s\n' "$b" "$nr" "$pr"
        fail=1
        continue
    fi
    awk -v n="$b" -v nt="$nt" -v pt="$pt" \
        'BEGIN { printf "%-9s %13.3f %13.3f %10.2fx\n", n, nt, pt, nt / pt }'
done

# Process start-up: time a trivial program from the shell.
startup() {
    local cmd=$1 i t0 t1
    t0=$(date +%s%N)
    for ((i = 0; i < 20; i++)); do eval "$cmd" > /dev/null 2>&1; done
    t1=$(date +%s%N)
    awk "BEGIN { printf \"%.4f\", ($t1 - $t0) / 20 / 1e9 }"
}
sn=$(startup "$NOVA -c 'print(1)'")
sp=$(startup "$PY -c 'print(1)'")
awk -v nt="$sn" -v pt="$sp" \
    'BEGIN { printf "%-9s %13.4f %13.4f %10.2fx\n", "startup", nt, pt, nt / pt }'

if [ $SELFHOST -eq 1 ]; then
    printf '\nNova-in-Nova VM (stage 1) at reduced sizes; one run each\n'
    printf '%-9s %9s %13s %14s %11s %10s\n' benchmark size "nova (C VM)" nova-in-nova python3 "nin/c"
    for b in $NAMES; do
        sz=$(small_size "$b")
        if [ -z "$sz" ]; then
            printf '%-9s (no reduced size defined)\n' "$b"
            continue
        fi
        saved=$RUNS; RUNS=1
        nv=$(best run_nova "bench/$b.nv" "$sz")
        sh=$(best run_self "bench/$b.nv" "$sz")
        py=$(best run_py "bench/$b.py" "$sz")
        RUNS=$saved
        if [ "$nv" = "FAILED" ] || [ "$sh" = "FAILED" ] || [ "$py" = "FAILED" ]; then
            printf '%-9s FAILED (nova: %s, nova-in-nova: %s, python: %s)\n' "$b" "$nv" "$sh" "$py"
            fail=1
            continue
        fi
        nt=${nv% *}; nr=${nv#* }
        st=${sh% *}; sr=${sh#* }
        pt=${py% *}; pr=${py#* }
        if [ "$nr" != "$sr" ] || [ "$nr" != "$pr" ]; then
            printf '%-9s result mismatch: nova %s, nova-in-nova %s, python %s\n' "$b" "$nr" "$sr" "$pr"
            fail=1
            continue
        fi
        awk -v n="$b" -v sz="$sz" -v nt="$nt" -v st="$st" -v pt="$pt" \
            'BEGIN { printf "%-9s %9s %13.4f %14.3f %11.4f %9.0fx\n", n, sz, nt, st, pt, st / nt }'
    done
fi

exit $fail
