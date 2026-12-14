#!/usr/bin/env bash
# Runs a repro program or a gtest test file against libavoid built from
# several versions of the source, in debug and release builds, and prints
# the results side by side.
#
# Use it to check that a bug test fails without the fix (AGENTS.md, "Check
# that a bug test fails without the fix"), and to tell a new problem from
# one that was already there.
#
# Usage:
#   tools/compare-builds.sh [-r REVS] [-b BUILDS] [-n LINES] repro FILE.cpp [ARGS...]
#   tools/compare-builds.sh [-r REVS] [-b BUILDS] [-n LINES] gtest NAME [GTEST_ARGS...]
#
#   repro FILE.cpp  A program with main(). It is compiled against the
#                   headers of each version, so it must use their API.
#   gtest NAME      cola/libavoid/tests/new/NAME.cpp from the working tree,
#                   with helpers.cpp, against each version of libavoid. Pass
#                   e.g. --gtest_filter=... after NAME. SVGs go to the cache,
#                   not to cola/libavoid/tests/output.
#
#   -r REVS    Comma-separated versions of cola/libavoid (default
#              HEAD,index,work):
#                work   the working tree
#                index  the staged files
#                REV    any git revision, e.g. HEAD, master, 863075f7
#              A version can take single files from another one:
#                work+cola/libavoid/mtst.cpp@index
#              is the working tree with mtst.cpp as staged.
#   -b BUILDS  Comma-separated: debug (-O0, ASan and UBSan, as CI's Debug
#              build with ADAPTAGRAMS_SANITIZE=ON) and release (-O3
#              -DNDEBUG). Default: debug,release.
#   -n LINES   Lines of each output to print (default 15, 0 for all).
#   -e         gtest mode: run each test in its own process, so that a test
#              that aborts or crashes doesn't hide the tests after it. The
#              summary then lists the tests that failed and that crashed.
#
# gtest mode links the gtest libraries of the CMake builds in build/dbg and
# build/rel (override with GTEST_DEBUG_DIR and GTEST_RELEASE_DIR): build one
# of the test targets there first.
#
# Builds are cached in build/compare (override with COMPARE_BUILDS_CACHE)
# and rebuilt only when their sources change.

set -euo pipefail

usage() {
    sed -n '2,/^$/s/^# \{0,1\}//p' "$0" >&2
    exit 2
}

REPO=$(git rev-parse --show-toplevel)
CACHE=${COMPARE_BUILDS_CACHE:-$REPO/build/compare}
GTEST_DEBUG_DIR=${GTEST_DEBUG_DIR:-$REPO/build/dbg}
GTEST_RELEASE_DIR=${GTEST_RELEASE_DIR:-$REPO/build/rel}
JOBS=$(nproc 2>/dev/null || echo 4)

REVS="HEAD,index,work"
BUILDS="debug,release"
LINES=15
EACH=0
while getopts "r:b:n:eh" opt; do
    case $opt in
        r) REVS=$OPTARG ;;
        b) BUILDS=$OPTARG ;;
        n) LINES=$OPTARG ;;
        e) EACH=1 ;;
        *) usage ;;
    esac
done
shift $((OPTIND - 1))
[ $# -ge 2 ] || usage
MODE=$1
TARGET=$2
shift 2
case $MODE in
    repro)
        TARGET=$(realpath "$TARGET")
        [ -f "$TARGET" ] || { echo "no such file: $TARGET" >&2; exit 2; } ;;
    gtest)
        [ -f "$REPO/cola/libavoid/tests/new/$TARGET.cpp" ] ||
            { echo "no such test: cola/libavoid/tests/new/$TARGET.cpp" >&2; exit 2; } ;;
    *) usage ;;
esac

LIB_STD=-std=c++11     # as cola/CMakeLists.txt builds libavoid
TEST_STD=-std=c++17
flags_for() {
    case $1 in
        debug) echo "-g -O0 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" ;;
        release) echo "-O3 -DNDEBUG" ;;
        *) echo "unknown build: $1" >&2; exit 2 ;;
    esac
}

# Writes the files of cola/libavoid at version $1 to directory $2 (as
# $2/cola/libavoid/...).
export_version() {
    local rev=$1 dir=$2
    rm -rf "$dir"
    mkdir -p "$dir"
    case $rev in
        work)
            (cd "$REPO" && git ls-files -co --exclude-standard -z cola/libavoid |
                xargs -0 cp --parents -t "$dir") ;;
        index)
            (cd "$REPO" && git ls-files -z cola/libavoid |
                xargs -0 git checkout-index --prefix="$dir/" --) ;;
        *)
            (cd "$REPO" && git archive "$rev" cola/libavoid) | tar -x -C "$dir" ;;
    esac
}

# Copies one file at version $2 into the exported tree $3.
export_file() {
    local path=$1 rev=$2 dir=$3
    mkdir -p "$dir/$(dirname "$path")"
    case $rev in
        work) cp "$REPO/$path" "$dir/$path" ;;
        index) (cd "$REPO" && git show ":$path") > "$dir/$path" ;;
        *) (cd "$REPO" && git show "$rev:$path") > "$dir/$path" ;;
    esac
}

# Exports version spec $1 (REV or REV+PATH@REV+...) and prints its
# directory. The directory is replaced only if the content changed, so the
# object files in it stay valid.
prepare_version() {
    local spec=$1
    local name
    name=$(echo "$spec" | tr '/@+:' '__~-')
    local dir=$CACHE/src/$name
    local tmp=$CACHE/src/.tmp-$name
    local base=${spec%%+*}
    export_version "$base" "$tmp"
    if [ "$spec" != "$base" ]; then
        local rest=${spec#*+} part
        IFS='+' read -ra parts <<< "$rest"
        for part in "${parts[@]}"; do
            export_file "${part%@*}" "${part##*@}" "$tmp"
        done
    fi
    if [ -d "$dir" ] && diff -rq "$tmp/cola" "$dir/cola" >/dev/null 2>&1; then
        rm -rf "$tmp"
    else
        rm -rf "$dir"
        mv "$tmp" "$dir"
    fi
    echo "$dir"
}

# Builds libavoid.a from source directory $1 in build $2; prints its path.
build_lib() {
    local src=$1 build=$2
    local obj=$CACHE/obj/$(basename "$src")-$build
    mkdir -p "$obj"
    local flags
    flags=$(flags_for "$build")
    cat > "$obj/Makefile" <<EOF
SRCS := \$(wildcard $src/cola/libavoid/*.cpp)
OBJS := \$(patsubst $src/cola/libavoid/%.cpp,%.o,\$(SRCS))
libavoid.a: \$(OBJS)
	ar rcs \$@ \$^
%.o: $src/cola/libavoid/%.cpp
	\$(CXX) $LIB_STD $flags -I$src/cola -MMD -MP -c \$< -o \$@
-include \$(OBJS:.o=.d)
EOF
    # Called in an `if !` condition, where set -e is off: return explicitly,
    # or a failed build would report the library cached by an earlier run.
    make -s -C "$obj" -j"$JOBS" libavoid.a >&2 || return 1
    echo "$obj/libavoid.a"
}

# Builds the program to run for source $1 in build $2; prints its path.
build_program() {
    local src=$1 build=$2 lib=$3
    local flags
    flags=$(flags_for "$build")
    local out=$CACHE/run/$(basename "$src")-$build
    mkdir -p "$out"
    if [ "$MODE" = repro ]; then
        g++ $TEST_STD $flags -I"$src/cola" "$TARGET" "$lib" -o "$out/program" ||
            return 1
    else
        local gdir
        if [ "$build" = debug ]; then gdir=$GTEST_DEBUG_DIR; else gdir=$GTEST_RELEASE_DIR; fi
        local gsrc=$gdir/_deps/googletest-src
        [ -f "$gdir/lib/libgtest.a" ] ||
            { echo "no gtest in $gdir/lib: build a test target there first" >&2; return 1; }
        mkdir -p "$out/images/output"
        local tests=$REPO/cola/libavoid/tests
        g++ $TEST_STD $flags -I"$src/cola" -I"$tests/new" \
            -I"$gsrc/googletest/include" -I"$gsrc/googlemock/include" \
            -DIMAGE_OUTPUT_PATH="\"$out/images/\"" \
            -DTEST_DATA_PATH="\"$tests/\"" \
            "$tests/new/$TARGET.cpp" "$tests/new/helpers.cpp" "$lib" \
            "$gdir/lib/libgmock.a" "$gdir/lib/libgtest_main.a" \
            "$gdir/lib/libgtest.a" -pthread -o "$out/program" || return 1
    fi
    echo "$out/program"
}

describe_status() {
    local rc=$1
    if [ "$rc" -gt 128 ]; then
        echo "signal $(kill -l $((rc - 128)) 2>/dev/null || echo $((rc - 128)))"
    else
        echo "exit $rc"
    fi
}

declare -a SUMMARY
IFS=',' read -ra rev_list <<< "$REVS"
IFS=',' read -ra build_list <<< "$BUILDS"
for rev in "${rev_list[@]}"; do
    src=$(prepare_version "$rev")
    for build in "${build_list[@]}"; do
        label="$rev / $build"
        log=$CACHE/run/$(basename "$src")-$build/output.txt
        mkdir -p "$(dirname "$log")"
        if ! lib=$(build_lib "$src" "$build") ||
                ! program=$(build_program "$src" "$build" "$lib" 2>"$log"); then
            echo "===== $label: does not build"
            head -n 20 "$log"
            SUMMARY+=("$label|does not build|")
            continue
        fi
        if [ "$MODE" = gtest ] && [ "$EACH" = 1 ]; then
            # Each test in its own process; GTEST_ARGS (e.g. a filter)
            # choose the tests.
            passed=0
            failed_tests=""
            crashed_tests=""
            # gtest lists disabled tests too; keep them only if asked to run
            # them.
            skip_disabled=1
            for arg in "$@"; do
                [ "$arg" = --gtest_also_run_disabled_tests ] && skip_disabled=0
            done
            : > "$log"
            while read -r test; do
                if [ "$skip_disabled" = 1 ] && [[ $test == *DISABLED_* ]]; then
                    continue
                fi
                set +e
                # The last --gtest_filter wins.
                "$program" "$@" --gtest_filter="$test" >> "$log" 2>&1
                trc=$?
                set -e
                if [ "$trc" = 0 ]; then
                    passed=$((passed + 1))
                elif [ "$trc" -gt 128 ]; then
                    crashed_tests="$crashed_tests $test ($(describe_status "$trc"))"
                else
                    failed_tests="$failed_tests $test"
                fi
            done < <("$program" "$@" --gtest_list_tests |
                    awk '/^[^ ]/{suite=$1} /^  /{print suite $1}')
            echo "===== $label: $passed passed"
            [ -n "$failed_tests" ] && echo "  failed:$failed_tests"
            [ -n "$crashed_tests" ] && echo "  crashed:$crashed_tests"
            detail="$passed passed"
            [ -n "$failed_tests" ] && detail="$detail; failed:$failed_tests"
            [ -n "$crashed_tests" ] && detail="$detail; crashed:$crashed_tests"
            SUMMARY+=("$label|tests|$detail")
            echo "      (full output: $log)"
            continue
        fi
        set +e
        "$program" "$@" > "$log" 2>&1
        rc=$?
        set -e
        status=$(describe_status "$rc")
        echo "===== $label: $status"
        if [ "$LINES" = 0 ]; then cat "$log"; else head -n "$LINES" "$log"; fi
        detail=""
        if [ "$MODE" = gtest ]; then
            detail=$(grep -E "^\[  (PASSED|FAILED)  \] [0-9]+ test" "$log" | tr '\n' ' ' || true)
            failed=$(grep -E "^\[  FAILED  \] [^0-9]" "$log" | sed 's/^\[  FAILED  \] //; s/, where GetParam.*//; s/ ([0-9]* ms)$//' | sort -u | tr '\n' ' ' || true)
            [ -n "$failed" ] && detail="$detail failed: $failed"
            if [ "$rc" -gt 128 ]; then
                # The test that was running when the program died.
                running=$(grep -E "^\[ RUN      \]" "$log" | tail -n 1 | sed 's/^\[ RUN      \] //' || true)
                detail="in $running: "
            fi
        fi
        assertion=$(grep -m1 -E "Assertion .* failed|ERROR: AddressSanitizer|runtime error" "$log" | sed 's/^.*\(Assertion\|ERROR\|runtime error\)/\1/' || true)
        SUMMARY+=("$label|$status|$detail$assertion")
        echo "      (full output: $log)"
    done
done

echo
echo "===== summary"
for row in "${SUMMARY[@]}"; do
    IFS='|' read -r label status detail <<< "$row"
    printf '%-40s %-16s %s\n' "$label" "$status" "$detail"
done
