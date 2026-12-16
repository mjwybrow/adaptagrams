// Small shapes in a grid, with connectors between horizontal neighbours only,
// so each route stays near its two shapes. The scene comes from
// tests/scaling01.cpp of mjwybrow/adaptagrams#90.
//
// Each search explores a small part of the visibility graph, while the graph
// grows with the whole diagram. Work that each search does over the whole
// graph, such as clearing the search state of every vertex, takes most of
// the time here, though in a scene like performance01 it is a small share.
//
// Arguments: the number of columns and rows. Each pair of neighbours has
// five connectors, each between pins of its own class on facing sides.
//
// GridFewConnectors is the same grid with connectors in its middle row only:
// a large diagram in which few connectors are routed. Most of its routing is
// work on the whole diagram, which the connectors' own work hides in Grid:
// building the visibility graph, which covers every shape (every transaction
// builds it again), and checking each added shape against every pin
// (Router::adjustContainsWithAdd()), shapes × pins.

#include <vector>

#include "bench.h"

using namespace Avoid;

namespace {

const double kShapeSize = 100;
const double kShapeSpacing = 300;
const int kConnectorsPerPair = 5;

// Connectors join the neighbours of every row, or of the middle row only if
// `middleRowOnly` is set.
Router *makeGridScene(int cols, int rows, bool middleRowOnly)
{
    Router *router = new Router(OrthogonalRouting);
    router->setRoutingParameter(segmentPenalty, 10);
    router->setRoutingParameter(idealNudgingDistance, 8);

    std::vector<ShapeRef *> shapes(cols * rows);
    for (int r = 0; r < rows; ++r)
    {
        for (int c = 0; c < cols; ++c)
        {
            double x = c * kShapeSpacing;
            double y = r * kShapeSpacing;
            Rectangle rect(Point(x, y), Point(x + kShapeSize, y + kShapeSize));
            ShapeRef *shape = new ShapeRef(router, rect);
            shapes[r * cols + c] = shape;
            for (int k = 0; k < kConnectorsPerPair; ++k)
            {
                double relY = (k + 0.5) / kConnectorsPerPair;
                // Pins with one visibility direction are exclusive by
                // default; these are not, as in scaling01.cpp.
                ShapeConnectionPin *left = new ShapeConnectionPin(shape, k + 1,
                        ATTACH_POS_LEFT, relY, true, 0.0, ConnDirLeft);
                left->setExclusive(false);
                ShapeConnectionPin *right = new ShapeConnectionPin(shape,
                        k + 1, ATTACH_POS_RIGHT, relY, true, 0.0, ConnDirRight);
                right->setExclusive(false);
            }
        }
    }
    for (int r = 0; r < rows; ++r)
    {
        if (middleRowOnly && (r != rows / 2))
        {
            continue;
        }
        for (int c = 0; c + 1 < cols; ++c)
        {
            for (int k = 0; k < kConnectorsPerPair; ++k)
            {
                new ConnRef(router, ConnEnd(shapes[r * cols + c], k + 1),
                        ConnEnd(shapes[r * cols + c + 1], k + 1));
            }
        }
    }
    return router;
}

void Grid(benchmark::State& state)
{
    int cols = (int) state.range(0);
    int rows = (int) state.range(1);
    bench::runRouting(state,
            [=]() { return makeGridScene(cols, rows, false); });
}

void GridFewConnectors(benchmark::State& state)
{
    int cols = (int) state.range(0);
    int rows = (int) state.range(1);
    bench::runRouting(state,
            [=]() { return makeGridScene(cols, rows, true); });
}

}

BENCHMARK(Grid)->ArgNames({"cols", "rows"})->Args({20, 20})
    ->Unit(benchmark::kMillisecond);
BENCHMARK(GridFewConnectors)->ArgNames({"cols", "rows"})->Args({30, 40})
    ->Unit(benchmark::kMillisecond);
