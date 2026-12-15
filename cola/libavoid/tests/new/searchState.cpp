#include <set>
#include <string>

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

// ---- Hyperedge rerouting --------------------------------------------------
// Orthogonal hyperedge rerouting builds a minimum terminal spanning tree. It
// sets pathNext and other fields on the router's vertices, some to temporary
// vertices that it frees when the tree is done. A later search reads
// pathNext of the vertex it starts from, and must not find the tree's.
// Reproduces https://github.com/Aksem/adaptagrams/issues/59.

namespace {

// The number of vertices of `router` that refer to memory outside its graph:
// a pathNext or orthogonal partner that isn't in the router's vertex list,
// such as a vertex that was freed, or any tree root pointer, which only the
// spanning tree sets, to memory it frees when it ends. The count misses a
// pointer to freed memory that a new vertex reuses: AddressSanitizer catches
// the read then.
size_t verticesReferringOutsideTheGraph(Router *router) {
    std::set<const VertInf *> live;
    for (VertInf *vertex = router->vertices.connsBegin();
            vertex != router->vertices.end(); vertex = vertex->lstNext) {
        live.insert(vertex);
    }
    size_t count = 0;
    for (const VertInf *vertex : live) {
        count += (vertex->pathNext && !live.count(vertex->pathNext)) ||
                (vertex->m_orthogonalPartner &&
                        !live.count(vertex->m_orthogonalPartner)) ||
                vertex->treeRootPointer();
    }
    return count;
}

enum class Registration { Terminals, Junction };

struct HyperedgeCase {
    Registration registration;
    bool improve;  // improveHyperedgeRoutesMovingJunctions
};

std::string hyperedgeCaseName(
        const ::testing::TestParamInfo<HyperedgeCase>& info) {
    return std::string(info.param.registration == Registration::Terminals ?
                    "Terminals" : "Junction") +
            (info.param.improve ? "_Improved" : "_NotImproved");
}

}  // namespace

// Three shapes with a centre pin each, at (0, 0), (400, 0) and (200, 300),
// 60 wide and high, and a hyperedge between their pins. The parameter says
// whether the hyperedge is registered for rerouting as a list of terminals
// or through a junction at (230, 100) that the pins are connected to, and
// whether the hyperedge improver runs after the rerouting.
class SearchStateAfterHyperedgeRerouting
        : public ::testing::TestWithParam<HyperedgeCase> {
protected:
    void SetUp() override {
        router = new Router(OrthogonalRouting);
        router->setRoutingOption(improveHyperedgeRoutesMovingJunctions,
                GetParam().improve);
        router->setRoutingOption(
                improveHyperedgeRoutesMovingAddingAndDeletingJunctions, false);
        const double corners[3][2] = { { 0, 0 }, { 400, 0 }, { 200, 300 } };
        if (GetParam().registration == Registration::Junction) {
            junction = new JunctionRef(router, Point(230, 100));
        }
        for (const auto& corner : corners) {
            Rectangle rectangle(Point(corner[0], corner[1]),
                    Point(corner[0] + 60, corner[1] + 60));
            ShapeRef *shape = new ShapeRef(router, rectangle);
            addCentrePin(shape, 1, ConnDirAll);
            terminals.push_back(ConnEnd(shape, 1));
            if (junction) {
                new ConnRef(router, ConnEnd(shape, 1), ConnEnd(junction));
            }
        }
    }

    void TearDown() override {
        delete router;
    }

    void registerHyperedge() {
        if (junction) {
            router->hyperedgeRerouter()->registerHyperedgeForRerouting(
                    junction);
        } else {
            router->hyperedgeRerouter()->registerHyperedgeForRerouting(
                    terminals);
        }
    }

    Router *router;
    ConnEndList terminals;
    JunctionRef *junction = nullptr;
};

// A connector from a free point between the terminals, where the tree turns,
// is routed again in the transaction after the rerouting. Without the fix,
// with the terminals registered as a list, pathNext of the connector's
// source vertex pointed to a temporary vertex of the tree, and its search
// read the freed vertex. With a junction, only the count of vertices
// referring outside the graph failed.
TEST_P(SearchStateAfterHyperedgeRerouting, ConnectorWhereTheTreeTurns) {
    ConnRef *conn = new ConnRef(router, ConnEnd(Point(230, 150)),
            ConnEnd(Point(230, 500)));
    Rectangle blockRectangle(Point(150, 400), Point(310, 450));
    ShapeRef *block = new ShapeRef(router, blockRectangle);
    router->processTransaction();

    registerHyperedge();
    router->processTransaction();
    EXPECT_EQ(verticesReferringOutsideTheGraph(router), 0u);
    ASSERT_EQ(conn->src()->pathNext, nullptr);

    // Moving the block routes the connector again.
    router->moveShape(block, 0, 10);
    router->processTransaction();
    EXPECT_TRUE(conn->hasValidRoute());
}

// A connector from a free point on a straight part of the tree is routed
// again in the transaction after the rerouting, which regenerates the
// orthogonal visibility graph and so frees the vertices the tree went
// through. Without the fix, pathNext of the connector's source vertex
// pointed to one of them in every case.
TEST_P(SearchStateAfterHyperedgeRerouting, ConnectorOnAStraightPartOfTheTree) {
    ConnRef *conn = new ConnRef(router, ConnEnd(Point(180, 30)),
            ConnEnd(Point(100, 30)));
    Rectangle blockRectangle(Point(150, 600), Point(310, 650));
    ShapeRef *block = new ShapeRef(router, blockRectangle);
    router->processTransaction();

    registerHyperedge();
    router->processTransaction();
    EXPECT_EQ(verticesReferringOutsideTheGraph(router), 0u);
    ASSERT_EQ(conn->src()->pathNext, nullptr);

    // The connector is routed again with the block moved.
    router->moveShape(block, 0, 10);
    conn->setEndpoints(ConnEnd(Point(180, 30)), ConnEnd(Point(100, 30)));
    router->processTransaction();
    EXPECT_TRUE(conn->hasValidRoute());
}

// With a crossing penalty, two crossing connectors are routed again after
// the rerouting, in the same transaction. One starts from a free point
// between the terminals, where the tree turns. Without the fix, a search
// read a freed temporary vertex of the tree in every case.
TEST_P(SearchStateAfterHyperedgeRerouting,
        CrossingConnectorsInTheSameTransaction) {
    router->setRoutingParameter(crossingPenalty, 200);
    ConnRef *conn = new ConnRef(router, ConnEnd(Point(230, 150)),
            ConnEnd(Point(230, 500)));
    ConnRef *crossing = new ConnRef(router, ConnEnd(Point(100, 200)),
            ConnEnd(Point(330, 200)));
    router->processTransaction();

    registerHyperedge();
    router->processTransaction();
    EXPECT_EQ(verticesReferringOutsideTheGraph(router), 0u);
    EXPECT_TRUE(conn->hasValidRoute());
    EXPECT_TRUE(crossing->hasValidRoute());
}

INSTANTIATE_TEST_SUITE_P(Registrations, SearchStateAfterHyperedgeRerouting,
        ::testing::Values(
                HyperedgeCase{ Registration::Terminals, false },
                HyperedgeCase{ Registration::Terminals, true },
                HyperedgeCase{ Registration::Junction, false },
                HyperedgeCase{ Registration::Junction, true }),
        hyperedgeCaseName);
