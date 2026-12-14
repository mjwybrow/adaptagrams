#include <cstdio>
#include <string>

#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
/*
 * libavoid's phase timers (libavoid/timer.h), which exist only when built
 * with AVOID_PROFILE (CMake option of the same name). Without it the tests
 * are skipped.
 * */

using namespace Avoid;

#ifdef AVOID_PROFILE

namespace {

struct TimerLine {
    long long totalMs = -1;
    int calls = -1;
};

// The line of timer `name` that Timer::printAll() writes:
// "<name>:  <total ms> <calls> <avg ms> <max ms>".
TimerLine readTimer(Router *router, const std::string& name) {
    TimerLine line;
    FILE *fp = std::tmpfile();
    if (!fp) {
        ADD_FAILURE() << "tmpfile() failed";
        return line;
    }
    router->timers.printAll(fp);
    std::rewind(fp);
    char buffer[256];
    const std::string prefix = name + ":";
    while (std::fgets(buffer, sizeof(buffer), fp)) {
        if (std::string(buffer).compare(0, prefix.size(), prefix) == 0) {
            std::sscanf(buffer + prefix.size(), "%lld %d", &line.totalMs,
                    &line.calls);
            break;
        }
    }
    std::fclose(fp);
    return line;
}

// A router that aborts the transaction the first time it reports progress
// in phase `abortPhase`.
class AbortingRouter : public Router {
public:
    AbortingRouter(unsigned int abortPhase)
        : Router(OrthogonalRouting), m_abort_phase(abortPhase) {}

    bool aborted = false;

    bool shouldContinueTransactionWithProgress(unsigned int,
            unsigned int phaseNumber, unsigned int, double) override {
        if (phaseNumber == m_abort_phase && !aborted) {
            aborted = true;
            return false;
        }
        return true;
    }

private:
    unsigned int m_abort_phase;
};

// Two connectors between points, one horizontal and one vertical, crossing
// in the middle. With a crossing penalty this small, going around costs more
// than the crossing, so they cross after the initial routing and the
// crossing is found and rerouted.
void addCrossingConnectors(Router *router) {
    new ConnRef(router, ConnEnd(Point(0, 50)), ConnEnd(Point(100, 50)));
    new ConnRef(router, ConnEnd(Point(50, 0)), ConnEnd(Point(50, 100)));
}

}

// ---- Crossings timer: when it runs ---------------------------------------
// Router::improveCrossings() is timed when it has work to do, that is when
// crossingPenalty or fixedSharedPathPenalty is set (each alone here), and
// not at all when both are 0.

struct PenaltyCase {
    const char *name;
    double crossing;
    double fixedSharedPath;
    int expectedCalls;
};

class CrossingsTimer : public ::testing::TestWithParam<PenaltyCase> {};

TEST_P(CrossingsTimer, CountsOneCallPerTransactionWithAPenalty) {
    const PenaltyCase& c = GetParam();
    Router router(OrthogonalRouting);
    router.setRoutingParameter(crossingPenalty, c.crossing);
    router.setRoutingParameter(fixedSharedPathPenalty, c.fixedSharedPath);
    addCrossingConnectors(&router);
    router.processTransaction();

    EXPECT_EQ(readTimer(&router, "Crossings").calls, c.expectedCalls);
}

INSTANTIATE_TEST_SUITE_P(Penalties, CrossingsTimer, ::testing::Values(
        PenaltyCase{"crossingPenalty", 1, 0, 1},
        PenaltyCase{"fixedSharedPathPenalty", 0, 100, 1},
        PenaltyCase{"none", 0, 0, 0}),
        [](const ::testing::TestParamInfo<PenaltyCase>& info) {
            return std::string(info.param.name);
        });

// ---- Crossings timer: aborted transactions -------------------------------
// A transaction aborted inside improveCrossings() (from
// shouldContinueTransactionWithProgress()) leaves through an early return,
// which must stop the timer too. The transaction then goes on to nudging,
// whose TIMER_START fails an assertion in debug builds if a timer is still
// running. Covers both phases improveCrossings() reports progress in.

class CrossingsTimerAbort : public ::testing::TestWithParam<unsigned int> {};

TEST_P(CrossingsTimerAbort, StopsTheTimerWhenTheTransactionIsAborted) {
    AbortingRouter router(GetParam());
    router.setRoutingParameter(crossingPenalty, 1);
    addCrossingConnectors(&router);
    router.processTransaction();

    ASSERT_TRUE(router.aborted) << "the scene never reached the phase";
    EXPECT_EQ(readTimer(&router, "Crossings").calls, 1);
}

INSTANTIATE_TEST_SUITE_P(Phases, CrossingsTimerAbort, ::testing::Values(
        (unsigned int) TransactionPhaseCrossingDetection,
        (unsigned int) TransactionPhaseRerouteSearch),
        [](const ::testing::TestParamInfo<unsigned int>& info) {
            return std::string(info.param == TransactionPhaseCrossingDetection
                    ? "CrossingDetection" : "RerouteSearch");
        });

#else

TEST(PhaseTimers, NeedAvoidProfile) {
    GTEST_SKIP() << "built without AVOID_PROFILE";
}

#endif
