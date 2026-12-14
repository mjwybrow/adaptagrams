#include "bench.h"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace Avoid;

namespace bench {

// noinline keeps the function a symbol of its own, which Callgrind's
// --toggle-collect=bench::route* in tools/bench-compare.sh needs.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#elif defined(_MSC_VER)
__declspec(noinline)
#endif
void route(Router *router)
{
    router->processTransaction();
}

// The connectors of `router` without a route, or 0.
static size_t unroutedConnectors(Router *router)
{
    size_t count = 0;
    for (ConnRefList::const_iterator it = router->connRefs.begin();
            it != router->connRefs.end(); ++it)
    {
        if ((*it)->displayRoute().size() < 2)
        {
            ++count;
        }
    }
    return count;
}

// The benchmark's name and arguments, e.g. "FanIn/24". state.name() has no
// arguments.
static std::string runName(const benchmark::State& state)
{
    std::string name = state.name();
    for (size_t i = 0; i < state.range_size(); ++i)
    {
        name += "/" + std::to_string(state.range(i));
    }
    return name;
}

void runRouting(benchmark::State& state,
        const std::function<Router *()>& makeScene)
{
    // The last router lives until after the loop, so that its phase timers
    // can be printed.
    Router *router = nullptr;
    for (auto _ : state)
    {
        state.PauseTiming();
        delete router;
        router = makeScene();
        state.ResumeTiming();

        route(router);

        state.PauseTiming();
        size_t unrouted = unroutedConnectors(router);
        if (unrouted > 0)
        {
            state.SkipWithError((std::to_string(unrouted) +
                    " connectors have no route").c_str());
        }
        state.ResumeTiming();
        if (unrouted > 0)
        {
            break;
        }
    }
#ifdef AVOID_PROFILE
    if (router)
    {
        // Timer::print() writes: total ms, calls, average ms, maximum ms.
        fprintf(stderr, "%s, phase timers of the last iteration "
                "(total ms, calls, avg ms, max ms):\n", runName(state).c_str());
        router->timers.printAll(stderr);
    }
#endif
    const char *svgDir = getenv("LIBAVOID_BENCH_SVG");
    if (router && svgDir && *svgDir)
    {
        std::string name = runName(state);
        for (char& c : name)
        {
            if (c == '/' || c == ':')
            {
                c = '_';
            }
        }
        router->outputDiagramSVG(std::string(svgDir) + "/" + name);
    }
    delete router;
}

Random::Random(uint32_t seed)
    : m_state(seed ? seed : 1)
{
}

uint32_t Random::below(uint32_t n)
{
    m_state ^= m_state << 13;
    m_state ^= m_state >> 17;
    m_state ^= m_state << 5;
    return m_state % n;
}

}
