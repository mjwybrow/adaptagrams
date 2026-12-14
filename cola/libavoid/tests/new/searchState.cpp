#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * An A* search keeps lists on the vertices of the visibility graph, and
 * removes its entries when it ends. These tests check that nothing is left
 * behind, one scene for each way through the search. An entry left behind is
 * read by a later search after its memory was freed.
 */

using namespace Avoid;

class SearchState : public ::testing::TestWithParam<RouterFlag> {
protected:
    void SetUp() override {
        router = new Router(GetParam());
    }

    void TearDown() override {
        delete router;
    }

    ShapeRef *addShape(Point topLeft, Point bottomRight) {
        Rectangle rectangle(topLeft, bottomRight);
        ShapeRef *shape = new ShapeRef(router, rectangle);
        addCentrePin(shape, 1)->setExclusive(false);
        return shape;
    }

    void writeSvg(const std::string& test, int step) {
        const std::string routing =
                (GetParam() == OrthogonalRouting) ? "Orthogonal" : "PolyLine";
        router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/SearchState_" +
                test + "_" + routing + "-" + std::to_string(step));
    }

    Router *router;
};

INSTANTIATE_TEST_SUITE_P(Routing, SearchState,
        ::testing::Values(OrthogonalRouting, PolyLineRouting),
        [](const ::testing::TestParamInfo<RouterFlag>& info) {
            return info.param == OrthogonalRouting ? "Orthogonal" : "PolyLine";
        });

// Connectors between pins and between points, routed again after a shape in
// their way has moved.
TEST_P(SearchState, NoneAfterRoutingAndRerouting) {
    ShapeRef *left = addShape({ 0, 100 }, { 100, 200 });
    ShapeRef *right = addShape({ 600, 100 }, { 700, 200 });
    ShapeRef *middle = addShape({ 300, 50 }, { 400, 250 });
    new ConnRef(router, ConnEnd(left, 1), ConnEnd(right, 1));
    new ConnRef(router, ConnEnd(Point(150, 180)), ConnEnd(Point(550, 120)));

    router->processTransaction();
    ASSERT_EQ(verticesWithSearchState(router), 0u);

    router->moveShape(middle, 0, 60);
    router->processTransaction();
    ASSERT_EQ(verticesWithSearchState(router), 0u);
}

// A connector with two checkpoints is searched leg by leg, and each leg after
// the first starts from the end of the one before.
TEST_P(SearchState, NoneAfterRoutingThroughCheckpoints) {
    ShapeRef *middle = addShape({ 300, 0 }, { 400, 300 });
    ConnRef *conn = new ConnRef(router, ConnEnd(Point(0, 150)),
            ConnEnd(Point(700, 140)));
    const Point first(200, 350), second(500, -50);
    conn->setRoutingCheckpoints({ Checkpoint(first), Checkpoint(second) });
    Point neighbour;

    router->processTransaction();
    writeSvg("Checkpoints", 1);
    ASSERT_TRUE(routePointBefore(conn->displayRoute(), first, neighbour));
    ASSERT_TRUE(routePointBefore(conn->displayRoute(), second, neighbour));
    ASSERT_EQ(verticesWithSearchState(router), 0u);

    router->moveShape(middle, 0, 20);
    router->processTransaction();
    writeSvg("Checkpoints", 2);
    ASSERT_TRUE(routePointBefore(conn->displayRoute(), first, neighbour));
    ASSERT_TRUE(routePointBefore(conn->displayRoute(), second, neighbour));
    ASSERT_EQ(verticesWithSearchState(router), 0u);
}

// A search that finds no path: the destination is walled in. The walls have
// no pins, which would open a way through them.
TEST_P(SearchState, NoneWhenNoPathIsFound) {
    const Point walls[][2] = {
        { { 280, 80 }, { 420, 120 } }, { { 280, 180 }, { 420, 220 } },
        { { 280, 90 }, { 320, 210 } }, { { 380, 90 }, { 420, 210 } },
    };
    for (const auto& wall : walls) {
        Rectangle rectangle(wall[0], wall[1]);
        new ShapeRef(router, rectangle);
    }
    ConnRef *conn = new ConnRef(router, ConnEnd(Point(0, 150)),
            ConnEnd(Point(350, 150)));

    router->processTransaction();
    ASSERT_FALSE(conn->hasValidRoute());
    ASSERT_EQ(verticesWithSearchState(router), 0u);
}

// With a crossing penalty, connectors that cross are searched a second time.
// The transaction is first aborted during that stage, then run to the end.
TEST(SearchStateCrossings, NoneAfterAbortedAndCompletedRerouting) {
    AbortingRouter router(TransactionPhaseRerouteSearch);
    router.setRoutingParameter(crossingPenalty, 1);
    ConnRef *across = new ConnRef(&router, ConnEnd(Point(0, 50)),
            ConnEnd(Point(100, 50)));
    ConnRef *down = new ConnRef(&router, ConnEnd(Point(50, 0)),
            ConnEnd(Point(50, 100)));

    router.processTransaction();
    ASSERT_TRUE(router.aborted);
    ASSERT_EQ(verticesWithSearchState(&router), 0u);

    across->makePathInvalid();
    down->makePathInvalid();
    router.setRoutingParameter(crossingPenalty, 2);
    router.processTransaction();
    ASSERT_EQ(verticesWithSearchState(&router), 0u);
}

// A search large enough to need more than one block of search nodes (a block
// holds 5000), so that the cleanup has to go through each. The shapes are
// staggered and the routing is polyline, so every vertex sees many others.
TEST(SearchStateLargeSearch, NoneAfterSearchOfSeveralBlocks) {
    Router router(PolyLineRouting);
    const int size = 12;
    for (int row = 0; row < size; ++row) {
        for (int col = 0; col < size; ++col) {
            const double x = col * 100 + (row % 2) * 50;
            const double y = row * 100;
            Rectangle rectangle(Point(x, y), Point(x + 60, y + 60));
            new ShapeRef(&router, rectangle);
        }
    }
    new ConnRef(&router, ConnEnd(Point(-20, -20)),
            ConnEnd(Point(size * 100 + 40, size * 100)));

    router.processTransaction();
    ASSERT_EQ(verticesWithSearchState(&router), 0u);
}
