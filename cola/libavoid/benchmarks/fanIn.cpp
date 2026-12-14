// Many connectors into a few shapes: two hubs above rows of sources, each
// source connected to both hubs, each connector end on a pin of its own.
// This is the kind of scene in which #38 showed a 2.4-3.4x slowdown
// (https://github.com/Aksem/adaptagrams/issues/38): there a network diagram,
// with switches as the hubs and servers as the sources. The routing settings
// are those of that report (mjwybrow/adaptagrams#88).
//
// Argument: the number of sources; the scene has twice as many connectors.
// The connectors cross a lot, and with crossingPenalty set most of the time
// goes into rerouting crossing connectors, which grows fast with their number
// (in a Release build: 24 sources 0.3 s, 48 sources 3 s, 92 sources 38 s).
// So the scene is smaller than the 184 connectors of #38.

#include "bench.h"

using namespace Avoid;

namespace {

const int kSourcesPerRow = 12;
const double kSourceWidth = 60;
const double kSourceHeight = 30;
const double kSourceSpacingX = 100;
const double kSourceSpacingY = 80;
const double kHubHeight = 40;
// Distance between neighbouring pins on a hub.
const double kHubPinSpacing = 10;
const double kHubGap = 160;
const double kHubsToSources = 200;

Router *makeFanInScene(int sourceCount)
{
    Router *router = new Router(OrthogonalRouting);
    router->setRoutingParameter(crossingPenalty, 24);
    router->setRoutingParameter(fixedSharedPathPenalty, 100);
    router->setRoutingParameter(idealNudgingDistance, 8);
    router->setRoutingParameter(shapeBufferDistance, 12);
    router->setRoutingOption(nudgeOrthogonalSegmentsConnectedToShapes, true);
    router->setRoutingOption(nudgeSharedPathsWithCommonEndPoint, true);
    router->setRoutingOption(performUnifyingNudgingPreprocessingStep, true);
    router->setRoutingOption(improveHyperedgeRoutesMovingJunctions, true);

    // The hubs, side by side, each with a pin on its bottom side for every
    // source.
    double hubWidth = (sourceCount + 1) * kHubPinSpacing;
    ShapeRef *hubs[2];
    for (int h = 0; h < 2; ++h)
    {
        double x = h * (hubWidth + kHubGap);
        Rectangle rect(Point(x, 0), Point(x + hubWidth, kHubHeight));
        hubs[h] = new ShapeRef(router, rect);
        for (int i = 0; i < sourceCount; ++i)
        {
            new ShapeConnectionPin(hubs[h], i + 1,
                    (i + 1) * kHubPinSpacing, ATTACH_POS_MAX_OFFSET, false,
                    0.0, ConnDirDown);
        }
    }

    // The sources, in rows under the hubs, centred under both. Each has two
    // pins on its top side, one for each hub.
    double sourcesWidth = (kSourcesPerRow - 1) * kSourceSpacingX + kSourceWidth;
    double left = (2 * hubWidth + kHubGap - sourcesWidth) / 2;
    for (int i = 0; i < sourceCount; ++i)
    {
        double x = left + (i % kSourcesPerRow) * kSourceSpacingX;
        double y = kHubHeight + kHubsToSources +
                (i / kSourcesPerRow) * kSourceSpacingY;
        Rectangle rect(Point(x, y), Point(x + kSourceWidth, y + kSourceHeight));
        ShapeRef *source = new ShapeRef(router, rect);
        for (int h = 0; h < 2; ++h)
        {
            new ShapeConnectionPin(source, h + 1, 0.3 + 0.4 * h,
                    ATTACH_POS_TOP, true, 0.0, ConnDirUp);
            new ConnRef(router, ConnEnd(source, h + 1),
                    ConnEnd(hubs[h], i + 1));
        }
    }
    return router;
}

void FanIn(benchmark::State& state)
{
    int sources = (int) state.range(0);
    bench::runRouting(state, [=]() { return makeFanInScene(sources); });
}

}

BENCHMARK(FanIn)->ArgName("sources")->Arg(24)->Unit(benchmark::kMillisecond);
