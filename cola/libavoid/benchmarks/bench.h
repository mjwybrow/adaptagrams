// Shared code of the libavoid benchmarks.

#ifndef AVOID_BENCHMARKS_BENCH_H
#define AVOID_BENCHMARKS_BENCH_H

#include <cstdint>
#include <functional>

#include <benchmark/benchmark.h>

#include "libavoid/libavoid.h"

namespace bench {

// Routes the scene in `router` (processTransaction()). This is the only code
// the benchmarks time. It is defined in its own translation unit and never
// inlined, so that tools/bench-compare.sh can count the instructions it
// executes with Callgrind's --toggle-collect option.
void route(Avoid::Router *router);

// Runs the benchmark loop of `state`. Each iteration builds a router with
// `makeScene`, routes it with route() and checks that every connector has a
// route; only route() is timed. Skips the benchmark with an error if a
// connector has no route.
//
// With AVOID_PROFILE (CMake option of the same name), prints the phase
// timers of the last iteration's router to stderr after the loop.
//
// If the environment variable LIBAVOID_BENCH_SVG names a directory, writes
// the last iteration's routes there as <name>_<arg>_<arg>....svg, e.g.
// FanIn_24.svg, with '/' and ':' in the name replaced by '_'.
void runRouting(benchmark::State& state,
        const std::function<Avoid::Router *()>& makeScene);

// A deterministic pseudo-random number generator (xorshift32), so that a
// generated scene is the same on every platform and standard library.
class Random
{
    public:
        explicit Random(uint32_t seed);
        // A number in [0, n). `n` must be greater than 0.
        uint32_t below(uint32_t n);
    private:
        uint32_t m_state;
};

}

#endif
