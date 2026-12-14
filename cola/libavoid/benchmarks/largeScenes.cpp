// The large scenes of the tests performance01, slowrouting and
// reallyslowrouting (cola/libavoid/tests/scenes/), routed from scratch.

#include "bench.h"
#include "scenes/scenes.h"

static void LargeScene(benchmark::State& state, Avoid::Router *(*makeScene)())
{
    bench::runRouting(state, makeScene);
}

BENCHMARK_CAPTURE(LargeScene, performance01, &AvoidScenes::performance01)
    ->Unit(benchmark::kMillisecond);
BENCHMARK_CAPTURE(LargeScene, slowrouting, &AvoidScenes::slowRouting)
    ->Unit(benchmark::kMillisecond);
BENCHMARK_CAPTURE(LargeScene, reallyslowrouting, &AvoidScenes::reallySlowRouting)
    ->Unit(benchmark::kMillisecond);
