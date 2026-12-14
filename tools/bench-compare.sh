#!/usr/bin/env bash
# Compares the speed and memory use of libavoid between two versions, on the
# workloads of cola/libavoid/benchmarks/, and prints a Markdown table.
#
# Usage:
#   tools/bench-compare.sh [options] BASE [HEAD]
#
#   BASE, HEAD  Git revisions, e.g. master, v2.0.0, a commit id. HEAD
#               defaults to the working tree, uncommitted changes included.
#
# Both versions route the same input: the benchmark and scene sources
# (cola/libavoid/benchmarks/, cola/libavoid/tests/scenes/) always come from
# HEAD, and only libavoid's own sources (cola/libavoid/*.cpp and *.h) from
# each version. A BASE whose API those sources don't compile against can't be
# compared.
#
# For each workload, the table gives:
#   wall          wall time per routing, median of the rounds (Google
#                 Benchmark's own timing; base and head run alternately).
#                 Noisy: use it to see large changes only. If the ranges
#                 of the rounds of base and head overlap, the change is
#                 within the noise and shown as "~ (+x.xx%)".
#   instructions  instructions executed by the routing alone, counted by
#                 valgrind --tool=callgrind. Nearly deterministic, so it shows
#                 changes of well under 1% that wall time hides.
#   heap          peak heap of the whole benchmark process, which routes the
#                 workload once, from valgrind --tool=massif.
#
# Options:
#   -m LIST   Measures, comma-separated: wall, instructions, heap (default
#             all three).
#   -f REGEX  Only the workloads matching REGEX (a Google Benchmark filter).
#             List them with: libavoid_benchmarks --benchmark_list_tests.
#   -r N      Wall-time rounds (default 5).
#   -t PCT    Fail (exit 1) if a workload executes more than PCT percent more
#             instructions in HEAD than in BASE.
#   -o FILE   Also write the table to FILE.
#   -j N      Valgrind runs in parallel (default: number of CPUs).
#
# Exit status: 0, 1 if a workload is over the -t threshold, 2 on a usage or
# build error.
#
# Needs CMake, a C++17 compiler, python3 and, for instructions and heap,
# valgrind and setarch (util-linux), so Linux. Sources and builds are cached in build/bench-compare (override
# with BENCH_COMPARE_CACHE); delete it to start over.

set -euo pipefail

usage() {
    sed -n '2,/^$/s/^# \{0,1\}//p' "$0" >&2
    exit 2
}

REPO=$(git rev-parse --show-toplevel)
CACHE=${BENCH_COMPARE_CACHE:-$REPO/build/bench-compare}
JOBS=$(nproc 2>/dev/null || echo 4)
MEASURES=wall,instructions,heap
FILTER=.
ROUNDS=5
THRESHOLD=
OUTPUT=
while getopts "m:f:r:t:o:j:h" opt; do
    case $opt in
        m) MEASURES=$OPTARG ;;
        f) FILTER=$OPTARG ;;
        r) ROUNDS=$OPTARG ;;
        t) THRESHOLD=$OPTARG ;;
        o) OUTPUT=$OPTARG ;;
        j) JOBS=$OPTARG ;;
        *) usage ;;
    esac
done
shift $((OPTIND - 1))
[ $# -ge 1 ] && [ $# -le 2 ] || usage
BASE_REV=$1
HEAD_REV=${2:-}

has_measure() { [[ ",$MEASURES," == *",$1,"* ]]; }
for m in ${MEASURES//,/ }; do
    case $m in
        wall|instructions|heap) ;;
        *) echo "unknown measure: $m" >&2; exit 2 ;;
    esac
done
if { has_measure instructions || has_measure heap; } &&
        ! { command -v valgrind && command -v setarch; } >/dev/null; then
    echo "valgrind and setarch are needed for instructions and heap (or pass -m wall)" >&2
    exit 2
fi
if [ -n "$THRESHOLD" ] && ! has_measure instructions; then
    echo "-t needs the instructions measure" >&2
    exit 2
fi

# Prints the cola/libavoid directory of version $1 (a revision, or empty for
# the working tree). A revision is exported once, by commit id, with git
# archive.
source_dir() {
    local rev=$1
    if [ -z "$rev" ]; then
        echo "$REPO/cola/libavoid"
        return
    fi
    local sha
    sha=$(git -C "$REPO" rev-parse --verify --quiet "$rev^{commit}") ||
        { echo "not a revision: $rev" >&2; return 1; }
    local dir=$CACHE/src/$sha
    if [ ! -f "$dir/.complete" ]; then
        rm -rf "$dir"
        mkdir -p "$dir"
        git -C "$REPO" archive "$sha" cola/libavoid | tar -x -C "$dir"
        touch "$dir/.complete"
    fi
    echo "$dir/cola/libavoid"
}

# A short name of version $1 for build directories and the table.
version_key() {
    if [ -z "$1" ]; then echo work; else git -C "$REPO" rev-parse --short=12 "$1^{commit}"; fi
}

describe() {
    if [ -z "$1" ]; then
        echo "working tree (on $(git -C "$REPO" rev-parse --short=12 HEAD))"
    else
        echo "$1 ($(version_key "$1"))"
    fi
}

# Builds the benchmarks of $2 (a cola/libavoid directory) against the
# libavoid sources in $1, in build directory $3; prints the executable.
build() {
    local lib_dir=$1 bench_dir=$2 build_dir=$3
    local generator=()
    command -v ninja >/dev/null && generator=(-G Ninja)
    mkdir -p "$build_dir"
    if [ ! -f "$build_dir/CMakeCache.txt" ]; then
        cmake -S "$bench_dir/benchmarks" -B "$build_dir" "${generator[@]}" \
            -DCMAKE_BUILD_TYPE=Release -DLIBAVOID_SOURCE_DIR="$lib_dir" \
            > "$build_dir/configure.log" 2>&1 ||
            { echo "configuring $build_dir failed, see $build_dir/configure.log" >&2; return 1; }
    fi
    cmake --build "$build_dir" --target libavoid_benchmarks -j "$JOBS" \
        > "$build_dir/build.log" 2>&1 ||
        { echo "building $build_dir failed:" >&2; grep -m 10 -E "error|Error" "$build_dir/build.log" >&2;
          echo "(full log: $build_dir/build.log)" >&2; return 1; }
    local exe=$build_dir/libavoid_benchmarks
    [ -x "$exe" ] || exe=$build_dir/Release/libavoid_benchmarks
    echo "$exe"
}

head_dir=$(source_dir "$HEAD_REV") || exit 2
base_dir=$(source_dir "$BASE_REV") || exit 2
head_key=$(version_key "$HEAD_REV")
base_key=$(version_key "$BASE_REV")
[ -f "$head_dir/benchmarks/CMakeLists.txt" ] ||
    { echo "$(describe "$HEAD_REV") has no cola/libavoid/benchmarks" >&2; exit 2; }

echo "Building base: $(describe "$BASE_REV")" >&2
base_exe=$(build "$base_dir" "$head_dir" "$CACHE/build/$base_key--bench-$head_key") || exit 2
echo "Building head: $(describe "$HEAD_REV")" >&2
head_exe=$(build "$head_dir" "$head_dir" "$CACHE/build/$head_key--bench-$head_key") || exit 2

OUT=$CACHE/results/$(date +%Y%m%d-%H%M%S)-$base_key-$head_key
mkdir -p "$OUT"

mapfile -t WORKLOADS < <("$head_exe" --benchmark_filter="$FILTER" --benchmark_list_tests)
[ ${#WORKLOADS[@]} -gt 0 ] || { echo "no workload matches $FILTER" >&2; exit 2; }
printf '%s\n' "${WORKLOADS[@]}" > "$OUT/workloads.txt"

if has_measure wall; then
    for round in $(seq 1 "$ROUNDS"); do
        # Alternate which side runs first, so that a drift of the machine's
        # speed affects both alike.
        if [ $((round % 2)) = 1 ]; then sides="base head"; else sides="head base"; fi
        for side in $sides; do
            echo "Wall time, round $round/$ROUNDS: $side" >&2
            exe=$base_exe; [ "$side" = head ] && exe=$head_exe
            "$exe" --benchmark_filter="$FILTER" \
                --benchmark_out="$OUT/wall-$side-$round.json" \
                --benchmark_out_format=json > "$OUT/wall-$side-$round.log" 2>&1 ||
                { echo "the benchmarks failed, see $OUT/wall-$side-$round.log" >&2; exit 2; }
        done
    done
fi

# Escapes a workload name for an exact Google Benchmark filter.
exact_filter() {
    printf '^%s$' "$(printf '%s' "$1" | sed 's/[][\.*^$+?(){}|]/\\&/g')"
}

# Runs one valgrind measurement: $1 tool, $2 side, $3 workload index.
valgrind_run() {
    local tool=$1 side=$2 index=$3
    local exe=$base_exe; [ "$side" = head ] && exe=$head_exe
    local name=${WORKLOADS[$index]}
    local prefix=$OUT/$tool-$side-$index
    local tool_args=()
    case $tool in
        # Count only bench::route(), the routing; see benchmarks/bench.h.
        callgrind) tool_args=(--callgrind-out-file="$prefix.out" "--toggle-collect=bench::route*") ;;
        massif) tool_args=(--massif-out-file="$prefix.out") ;;
    esac
    # Google Benchmark re-executes the program with ASLR off unless it is
    # off already, and Valgrind loses the process at that exec: it then
    # writes no results. setarch -R starts it with ASLR off.
    setarch "$(uname -m)" -R valgrind --tool="$tool" "${tool_args[@]}" "$exe" \
        --benchmark_filter="$(exact_filter "$name")" --benchmark_min_time=1x \
        --benchmark_out="$prefix.json" --benchmark_out_format=json \
        > "$prefix.log" 2>&1 && [ -s "$prefix.out" ] ||
        { echo "valgrind --tool=$tool failed for $side $name, see $prefix.log" >&2; return 1; }
}
export -f valgrind_run exact_filter
export base_exe head_exe OUT

run_valgrind() {
    local tool=$1
    echo "valgrind --tool=$tool: ${#WORKLOADS[@]} workloads x 2, $JOBS in parallel" >&2
    # Workload names are passed by index, so that no shell quoting is needed.
    local i
    for i in "${!WORKLOADS[@]}"; do echo "base $i"; echo "head $i"; done |
        WORKLOADS_FILE="$OUT/workloads.txt" xargs -P "$JOBS" -L 1 bash -c \
            'mapfile -t WORKLOADS < "$WORKLOADS_FILE"; valgrind_run '"$tool"' "$0" "$1"'
}
has_measure instructions && { run_valgrind callgrind || exit 2; }
has_measure heap && { run_valgrind massif || exit 2; }

# The table script exits with 1 if a workload is over the threshold, and
# with another status if it fails.
status=0
python3 - "$OUT" "$ROUNDS" "${THRESHOLD:-}" "$MEASURES" \
        "$(describe "$BASE_REV")" "$(describe "$HEAD_REV")" > "$OUT/table.md" <<'EOF' || status=$?
import json, math, os, re, statistics, sys

out, rounds, threshold, measures, base_name, head_name = sys.argv[1:]
rounds = int(rounds)
threshold = float(threshold) if threshold else None
measures = measures.split(',')
workloads = open(os.path.join(out, 'workloads.txt')).read().split('\n')
workloads = [w for w in workloads if w]

def load_json(path):
    with open(path) as f:
        return json.load(f)

def to_ms(b):
    factor = {'ns': 1e-6, 'us': 1e-3, 'ms': 1.0, 's': 1e3}[b['time_unit']]
    return b['real_time'] * factor

# wall[side][name] = [ms per round]
wall = {'base': {}, 'head': {}}
if 'wall' in measures:
    for side in wall:
        for r in range(1, rounds + 1):
            for b in load_json(os.path.join(out, f'wall-{side}-{r}.json'))['benchmarks']:
                if b.get('run_type', 'iteration') == 'iteration' and not b.get('error_occurred'):
                    wall[side].setdefault(b['name'], []).append(to_ms(b))

def callgrind_ir(side, i):
    # With --toggle-collect, "totals" counts the routing only. Divide by the
    # iterations Google Benchmark ran (1 with --benchmark_min_time=1x).
    prefix = os.path.join(out, f'callgrind-{side}-{i}')
    total = None
    with open(prefix + '.out') as f:
        for line in f:
            if line.startswith('totals:') or line.startswith('summary:'):
                total = int(line.split()[1])
    runs = load_json(prefix + '.json')['benchmarks']
    iterations = runs[0]['iterations'] if runs else 1
    return None if total is None else total / iterations

def massif_peak(side, i):
    peak = 0
    with open(os.path.join(out, f'massif-{side}-{i}.out')) as f:
        for line in f:
            m = re.match(r'mem_heap_B=(\d+)', line)
            if m:
                peak = max(peak, int(m.group(1)))
    return peak

def delta(b, h):
    if b is None or h is None or b == 0:
        return None
    return (h - b) / b * 100

def fmt_delta(d, over=False):
    if d is None:
        return 'n/a'
    # No "-0.00%" for a change too small to show.
    s = '0.00%' if abs(d) < 0.005 else f'{d:+.2f}%'
    return f'**{s}** :x:' if over else s

def fmt_ms(values):
    if not values:
        return 'n/a'
    med = statistics.median(values)
    spread = (max(values) - min(values)) / 2 / med * 100 if med else 0
    # At least 3 significant digits, without an exponent: 1,150 ms, 25.7 ms,
    # 0.412 ms.
    decimals = max(0, 2 - math.floor(math.log10(med))) if med > 0 else 0
    return f'{med:,.{decimals}f} ms ±{spread:.1f}%'

def fmt_wall_delta(b, h):
    if not b or not h:
        return 'n/a'
    s = fmt_delta(delta(statistics.median(b), statistics.median(h)))
    # Overlapping ranges of the rounds: the change is within the noise.
    if min(b) <= max(h) and min(h) <= max(b):
        return f'~ ({s})'
    return s

header = ['Workload']
if 'wall' in measures:
    header += ['Wall base', 'Wall head', 'Δ wall']
if 'instructions' in measures:
    header += ['Instructions base', 'Instructions head', 'Δ instructions']
if 'heap' in measures:
    header += ['Peak heap base', 'Peak heap head', 'Δ heap']

rows = []
over = []
for i, name in enumerate(workloads):
    row = [f'`{name}`']
    if 'wall' in measures:
        b, h = wall['base'].get(name), wall['head'].get(name)
        row += [fmt_ms(b), fmt_ms(h), fmt_wall_delta(b, h)]
    if 'instructions' in measures:
        b, h = callgrind_ir('base', i), callgrind_ir('head', i)
        d = delta(b, h)
        is_over = threshold is not None and d is not None and d > threshold
        if is_over:
            over.append(name)
        row += [f'{b / 1e6:,.1f} M' if b is not None else 'n/a',
                f'{h / 1e6:,.1f} M' if h is not None else 'n/a',
                fmt_delta(d, is_over)]
    if 'heap' in measures:
        b, h = massif_peak('base', i), massif_peak('head', i)
        row += [f'{b / 2**20:,.2f} MiB', f'{h / 2**20:,.2f} MiB', fmt_delta(delta(b, h))]
    rows.append(row)

print('### libavoid benchmarks')
print()
print(f'Base: {base_name}  ')
print(f'Head: {head_name}')
print()
print('| ' + ' | '.join(header) + ' |')
print('|' + '|'.join(['---'] + ['--:'] * (len(header) - 1)) + '|')
for row in rows:
    print('| ' + ' | '.join(row) + ' |')
print()
notes = []
if 'wall' in measures:
    notes.append(f'Wall: median of {rounds} round{"s" if rounds != 1 else ""}, ± half the range. '
                 '"~": the ranges of base and head overlap, so the change is within the noise. '
                 'Noisy on shared machines; not checked.')
if 'instructions' in measures:
    notes.append('Instructions: executed by the routing (Router::processTransaction()), from Callgrind.')
if 'heap' in measures:
    notes.append('Peak heap: of the whole benchmark process routing the workload once, from Massif.')
for n in notes:
    print(f'- {n}')
if threshold is not None:
    print()
    if over:
        print(f'**{len(over)} workload(s) execute more than {threshold:g}% more instructions than the base.**')
    else:
        print(f'No workload executes more than {threshold:g}% more instructions than the base.')
sys.exit(1 if over else 0)
EOF
[ "$status" -le 1 ] || { echo "making the table failed" >&2; exit 2; }
cat "$OUT/table.md"
[ -z "$OUTPUT" ] || cp "$OUT/table.md" "$OUTPUT"
echo "(results: $OUT)" >&2
exit $status
