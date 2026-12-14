// Hyperedges between the shapes of a grid, routed orthogonally. The
// benchmarks at the end of the file differ in how the hyperedges are
// registered and improved.

#include <cmath>
#include <vector>

#include "bench.h"

using namespace Avoid;

namespace {

enum class Registration
{
    JunctionNoImprovement,
    JunctionMovingJunctions,
    JunctionAddingAndDeletingJunctions,
    Rerouter
};

const double kShapeSize = 40;
// Distance between the left (top) sides of neighbouring shapes. Channels of
// kSpacing - kShapeSize run between the shapes.
const double kSpacing = 100;
const unsigned int kPinClass = 1;
// Terminals of a hyperedge are at most this many rows and columns from its
// first terminal, so that hyperedges stay local, as in drawn diagrams.
const int kReach = 2;

struct GridScene
{
    Router *router;
    std::vector<ShapeRef *> shapes;
    int columns;
};

// A grid of `shapeCount` square shapes, each with a pin in the middle of each
// side, all four in class kPinClass and shared by any number of connectors,
// in a router for orthogonal routing.
GridScene makeGrid(int shapeCount)
{
    GridScene scene;
    scene.router = new Router(OrthogonalRouting);
    // Keep routes off the shapes' sides, as drawn diagrams do.
    scene.router->setRoutingParameter(shapeBufferDistance, 8);
    scene.router->setRoutingParameter(idealNudgingDistance, 4);
    scene.columns = (int) std::ceil(std::sqrt((double) shapeCount));
    for (int i = 0; i < shapeCount; ++i)
    {
        double x = (i % scene.columns) * kSpacing;
        double y = (i / scene.columns) * kSpacing;
        Rectangle rect(Point(x, y), Point(x + kShapeSize, y + kShapeSize));
        ShapeRef *shape = new ShapeRef(scene.router, rect);
        const struct { double x, y; ConnDirFlags dir; } sides[] = {
            { ATTACH_POS_CENTRE, ATTACH_POS_TOP, ConnDirUp },
            { ATTACH_POS_CENTRE, ATTACH_POS_BOTTOM, ConnDirDown },
            { ATTACH_POS_LEFT, ATTACH_POS_CENTRE, ConnDirLeft },
            { ATTACH_POS_RIGHT, ATTACH_POS_CENTRE, ConnDirRight },
        };
        for (const auto& side : sides)
        {
            ShapeConnectionPin *pin = new ShapeConnectionPin(shape, kPinClass,
                    side.x, side.y, true, 0.0, side.dir);
            pin->setExclusive(false);
        }
        scene.shapes.push_back(shape);
    }
    return scene;
}

// `count` distinct shape indices of `scene`, at most kReach rows and columns
// from the first one.
std::vector<int> pickTerminals(const GridScene& scene, int count,
        bench::Random& random)
{
    int shapeCount = (int) scene.shapes.size();
    int first = (int) random.below(shapeCount);
    std::vector<int> picked(1, first);
    int firstRow = first / scene.columns;
    int firstColumn = first % scene.columns;
    // Candidates near the first shape, in a deterministic order.
    std::vector<int> nearby;
    for (int i = 0; i < shapeCount; ++i)
    {
        if (i != first && std::abs(i / scene.columns - firstRow) <= kReach &&
                std::abs(i % scene.columns - firstColumn) <= kReach)
        {
            nearby.push_back(i);
        }
    }
    while ((int) picked.size() < count && !nearby.empty())
    {
        size_t index = random.below((uint32_t) nearby.size());
        picked.push_back(nearby[index]);
        nearby.erase(nearby.begin() + index);
    }
    return picked;
}

// The crossing of the channels nearest to the centre of `terminals`, which no
// shape covers.
Point junctionPosition(const GridScene& scene, const std::vector<int>& terminals)
{
    double x = 0, y = 0;
    for (int index : terminals)
    {
        x += (index % scene.columns) * kSpacing + kShapeSize / 2;
        y += (index / scene.columns) * kSpacing + kShapeSize / 2;
    }
    x /= terminals.size();
    y /= terminals.size();
    const double channel = (kSpacing + kShapeSize) / 2;
    return Point(std::round((x - channel) / kSpacing) * kSpacing + channel,
            std::round((y - channel) / kSpacing) * kSpacing + channel);
}

Router *makeHyperedgeScene(Registration registration, int shapeCount,
        int hyperedgeCount, int terminalCount)
{
    GridScene scene = makeGrid(shapeCount);
    Router *router = scene.router;
    router->setRoutingOption(improveHyperedgeRoutesMovingJunctions,
            registration == Registration::JunctionMovingJunctions);
    router->setRoutingOption(
            improveHyperedgeRoutesMovingAddingAndDeletingJunctions,
            registration == Registration::JunctionAddingAndDeletingJunctions);

    bench::Random random(12345);
    for (int h = 0; h < hyperedgeCount; ++h)
    {
        std::vector<int> terminals =
                pickTerminals(scene, terminalCount, random);
        if (registration == Registration::Rerouter)
        {
            ConnEndList ends;
            for (int index : terminals)
            {
                ends.push_back(ConnEnd(scene.shapes[index], kPinClass));
            }
            router->hyperedgeRerouter()->registerHyperedgeForRerouting(ends);
        }
        else
        {
            JunctionRef *junction = new JunctionRef(router,
                    junctionPosition(scene, terminals));
            for (int index : terminals)
            {
                new ConnRef(router, ConnEnd(junction),
                        ConnEnd(scene.shapes[index], kPinClass));
            }
        }
    }
    return router;
}

void Hyperedges(benchmark::State& state, Registration registration)
{
    int shapes = (int) state.range(0);
    int hyperedges = (int) state.range(1);
    int terminals = (int) state.range(2);
    bench::runRouting(state, [=]() {
        return makeHyperedgeScene(registration, shapes, hyperedges, terminals);
    });
}

// Arguments of every benchmark below: the number of shapes, of hyperedges and
// of terminals in each hyperedge.
void hyperedgeSizes(benchmark::Benchmark *b)
{
    b->ArgNames({ "shapes", "hyperedges", "terminals" });
    b->Args({ 64, 16, 4 });
    b->Args({ 256, 64, 6 });
    b->Unit(benchmark::kMillisecond);
}

}

// Each hyperedge is a junction with a connector to each terminal, and both
// hyperedge improvement options are off, so the hyperedge improver doesn't
// run: the base cost that the next two benchmarks add to.
BENCHMARK_CAPTURE(Hyperedges, junctionNoImprovement,
        Registration::JunctionNoImprovement)->Apply(hyperedgeSizes);

// Junctions as above, with improveHyperedgeRoutesMovingJunctions on: the
// hyperedge improver may move the junctions.
BENCHMARK_CAPTURE(Hyperedges, junctionMovingJunctions,
        Registration::JunctionMovingJunctions)->Apply(hyperedgeSizes);

// Junctions as above, with
// improveHyperedgeRoutesMovingAddingAndDeletingJunctions on: the hyperedge
// improver may also add and delete junctions.
BENCHMARK_CAPTURE(Hyperedges, junctionAddingAndDeletingJunctions,
        Registration::JunctionAddingAndDeletingJunctions)->Apply(hyperedgeSizes);

// Each hyperedge is a list of terminals given to HyperedgeRerouter, which
// builds its tree with the minimum terminal spanning tree code (mtst.cpp).
// The improvement options are off, so the hyperedge improver doesn't run
// afterwards.
BENCHMARK_CAPTURE(Hyperedges, rerouter,
        Registration::Rerouter)->Apply(hyperedgeSizes);
