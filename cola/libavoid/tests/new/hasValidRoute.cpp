#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * Test ConnRef::hasValidRoute() and ConnRef::hasCrossingObstacles().
 *
 * hasValidRoute() — false when the router fell back to a direct straight
 *                    line (A* found no path).
 * hasCrossingObstacles() — true when the route crosses any obstacle the
 *                           connector is not attached to.
 */

using namespace Avoid;

class HasValidRoute : public ::testing::Test {
protected:
    void SetUp() override {
        router = new Router(OrthogonalRouting);
        router->setRoutingParameter(RoutingParameter::shapeBufferDistance, 16);
        router->setRoutingParameter(RoutingParameter::segmentPenalty, 50);
        router->setRoutingParameter(RoutingParameter::idealNudgingDistance, 16);
    }

    void TearDown() override {
        delete router;
    }

    ShapeRef* addShape(Point topLeft, Point bottomRight, unsigned int shapeId) {
        Rectangle shapeRectangle(topLeft, bottomRight);
        ShapeRef *shape = new ShapeRef(router, shapeRectangle, shapeId);
        addCentrePin(shape, 100)->setExclusive(false);
        return shape;
    }

    ConnRef* connectShapes(ShapeRef *shape1, ShapeRef *shape2) {
        ConnEnd srcEnd(shape1, 100);
        ConnEnd dstEnd(shape2, 100);
        return new ConnRef(router, srcEnd, dstEnd);
    }

    Router *router;
};

// --- hasValidRoute tests ---

TEST_F(HasValidRoute, FalseBeforeProcessTransaction) {
    ShapeRef *left = addShape({ 100, 100 }, { 200, 200 }, 1);
    ShapeRef *right = addShape({ 400, 100 }, { 500, 200 }, 2);
    ConnRef *conn = connectShapes(left, right);

    EXPECT_FALSE(conn->hasValidRoute());
}

TEST_F(HasValidRoute, TrueForUnobstructedPath) {
    ShapeRef *left = addShape({ 100, 100 }, { 200, 200 }, 1);
    ShapeRef *right = addShape({ 400, 100 }, { 500, 200 }, 2);
    ConnRef *conn = connectShapes(left, right);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HasValidRoute_TrueForUnobstructedPath");

    EXPECT_TRUE(conn->hasValidRoute());
}

TEST_F(HasValidRoute, TrueWhenObstacleAvoidable) {
    ShapeRef *left = addShape({ 100, 100 }, { 200, 200 }, 1);
    ShapeRef *right = addShape({ 500, 100 }, { 600, 200 }, 2);
    // Obstacle in the middle, but leaves room above/below.
    addShape({ 300, 120 }, { 400, 180 }, 3);

    ConnRef *conn = connectShapes(left, right);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HasValidRoute_TrueWhenObstacleAvoidable");

    EXPECT_TRUE(conn->hasValidRoute());
}

TEST_F(HasValidRoute, FalseWhenPinDirectionsPreventRouting) {
    // Pins point away from each other, and blocking shapes prevent
    // the router from going around, so no valid path exists.
    ShapeRef *left = addShape({ 100, 100 }, { 200, 200 }, 1);
    ShapeRef *right = addShape({ 400, 100 }, { 500, 200 }, 2);

    // Left pin only allows ConnDirLeft (away from right shape).
    addCentrePin(left, 200, ConnDirLeft)->setExclusive(false);
    // Right pin only allows ConnDirRight (away from left shape).
    addCentrePin(right, 200, ConnDirRight)->setExclusive(false);

    // Block the left pin's outward direction with a wall to its left.
    addShape({ 0, 50 }, { 84, 250 }, 10);
    // Block the right pin's outward direction with a wall to its right.
    addShape({ 516, 50 }, { 600, 250 }, 11);
    // Block above and below to close off all escape routes.
    addShape({ 0, 0 }, { 600, 84 }, 12);
    addShape({ 0, 216 }, { 600, 300 }, 13);

    ConnEnd srcEnd(left, 200);
    ConnEnd dstEnd(right, 200);
    ConnRef *conn = new ConnRef(router, srcEnd, dstEnd);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HasValidRoute_FalseWhenPinDirectionsPreventRouting");

    EXPECT_FALSE(conn->hasValidRoute());
}

// --- hasCrossingObstacles tests ---

TEST_F(HasValidRoute, NoCrossingObstaclesForUnobstructedPath) {
    ShapeRef *left = addShape({ 100, 100 }, { 200, 200 }, 1);
    ShapeRef *right = addShape({ 400, 100 }, { 500, 200 }, 2);
    ConnRef *conn = connectShapes(left, right);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HasValidRoute_NoCrossingObstaclesForUnobstructedPath");

    EXPECT_FALSE(conn->hasCrossingObstacles());
}

TEST_F(HasValidRoute, NoCrossingObstaclesWhenAvoidable) {
    ShapeRef *left = addShape({ 100, 100 }, { 200, 200 }, 1);
    ShapeRef *right = addShape({ 500, 100 }, { 600, 200 }, 2);
    addShape({ 300, 120 }, { 400, 180 }, 3);

    ConnRef *conn = connectShapes(left, right);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HasValidRoute_NoCrossingObstaclesWhenAvoidable");

    EXPECT_FALSE(conn->hasCrossingObstacles());
}

TEST_F(HasValidRoute, CrossingObstaclesWhenShapeEnclosed) {
    // A small shape fully inside a large obstacle — the route must
    // cross the enclosing obstacle to reach the inner shape's pin.
    ShapeRef *inner = addShape({ 20, 20 }, { 30, 30 }, 1);
    addShape({ 0, 0 }, { 50, 50 }, 2);
    ShapeRef *outside = addShape({ 100, 100 }, { 200, 200 }, 3);

    ConnRef *conn = connectShapes(inner, outside);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HasValidRoute_CrossingObstaclesWhenShapeEnclosed");

    EXPECT_TRUE(conn->hasCrossingObstacles());
}

TEST_F(HasValidRoute, CrossingObstaclesWhenDestinationEnclosed) {
    ShapeRef *outside = addShape({ 100, 100 }, { 200, 200 }, 1);
    addShape({ 300, 0 }, { 500, 300 }, 2);
    ShapeRef *inner = addShape({ 380, 120 }, { 420, 180 }, 3);

    ConnRef *conn = connectShapes(outside, inner);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HasValidRoute_CrossingObstaclesWhenDestinationEnclosed");

    EXPECT_TRUE(conn->hasCrossingObstacles());
}

TEST_F(HasValidRoute, NoCrossingObstaclesAfterEnclosingRemoved) {
    ShapeRef *inner = addShape({ 20, 20 }, { 30, 30 }, 1);
    ShapeRef *enclosing = addShape({ 0, 0 }, { 50, 50 }, 2);
    ShapeRef *outside = addShape({ 100, 100 }, { 200, 200 }, 3);

    ConnRef *conn = connectShapes(inner, outside);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HasValidRoute_NoCrossingObstaclesAfterEnclosingRemoved-1");
    EXPECT_TRUE(conn->hasCrossingObstacles());

    router->deleteShape(enclosing);
    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HasValidRoute_NoCrossingObstaclesAfterEnclosingRemoved-2");

    EXPECT_FALSE(conn->hasCrossingObstacles());
}

TEST_F(HasValidRoute, MultipleConnectorsCrossingIndependent) {
    // Enclosed shape — route to it must cross the enclosing obstacle.
    ShapeRef *inner = addShape({ 20, 20 }, { 30, 30 }, 1);
    addShape({ 0, 0 }, { 50, 50 }, 2);

    // Free shapes — route between them is obstacle-free.
    ShapeRef *freeLeft = addShape({ 100, 100 }, { 200, 200 }, 3);
    ShapeRef *freeRight = addShape({ 400, 100 }, { 500, 200 }, 4);

    ConnRef *crossingConn = connectShapes(inner, freeRight);
    ConnRef *freeConn = connectShapes(freeLeft, freeRight);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HasValidRoute_MultipleConnectorsCrossingIndependent");

    EXPECT_TRUE(crossingConn->hasCrossingObstacles());
    EXPECT_FALSE(freeConn->hasCrossingObstacles());
}

// --- hasValidRoute after an aborted transaction ---

// Two polyline connectors cross around a shape, with a crossing penalty, and
// the transaction is aborted while crossing connectors are rerouted. What an
// aborted transaction promises about routes isn't decided; whatever it is, a
// connector without a route doesn't report a valid one.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/62: one of the two
// connectors has an empty route and hasValidRoute() true. Disabled until it
// is fixed.
TEST(HasValidRouteAfterAbort, DISABLED_FalseForAConnectorWithoutARoute) {
    AbortingRouter router(TransactionPhaseRerouteSearch, PolyLineRouting);
    router.setRoutingParameter(segmentPenalty, 10);
    router.setRoutingParameter(crossingPenalty, 50);
    Rectangle rectangle(Point(180, 180), Point(220, 220));
    new ShapeRef(&router, rectangle);
    ConnRef *a = new ConnRef(&router, ConnEnd(Point(0, 100)),
            ConnEnd(Point(400, 300)));
    ConnRef *b = new ConnRef(&router, ConnEnd(Point(0, 300)),
            ConnEnd(Point(400, 100)));

    router.processTransaction();
    ASSERT_TRUE(router.aborted);

    for (ConnRef *conn : { a, b }) {
        if (conn->displayRoute().size() < 2) {
            EXPECT_FALSE(conn->hasValidRoute()) << "connector " << conn->id()
                    << ": " << routeToString(conn->displayRoute());
        }
    }
}

// --- hasValidRoute of connectors that hyperedge routing creates ---

// A hyperedge registered with the HyperedgeRerouter as a list of three
// terminals. Two of them are walled-in pins as in
// FalseWhenPinDirectionsPreventRouting, which no route can reach; the third
// is free. The test doesn't use that test's fixture: with the pin it adds to
// every shape and its routing parameters, a Release build completes the
// transaction and the test passes. What the rerouter does with such a
// hyperedge isn't decided: it may leave it as it is, or connect the
// terminals it can't reach with a route that isn't valid. Either way, the
// transaction completes, no terminal is left out while others are
// connected, and no connector to an unreachable pin reports a valid route.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/92: Debug builds fail
// `origTerminals.size() == 1` in MinimumTerminalSpanningTree, and Release
// builds crash. Disabled until it is fixed.
TEST(HasValidRouteHyperedgeRerouting,
        DISABLED_FalseForConnectorsToUnreachablePins) {
    Router router(OrthogonalRouting);
    router.setRoutingParameter(shapeBufferDistance, 16);
    auto addShape = [&](Point topLeft, Point bottomRight) {
        Rectangle rectangle(topLeft, bottomRight);
        return new ShapeRef(&router, rectangle);
    };
    ShapeRef *left = addShape({ 100, 100 }, { 200, 200 });
    addCentrePin(left, 1, ConnDirLeft);
    ShapeRef *right = addShape({ 400, 100 }, { 500, 200 });
    addCentrePin(right, 1, ConnDirRight);
    addShape({ 0, 50 }, { 84, 250 });
    addShape({ 516, 50 }, { 600, 250 });
    addShape({ 0, 0 }, { 600, 84 });
    addShape({ 0, 216 }, { 600, 300 });
    ShapeRef *third = addShape({ 250, 400 }, { 290, 440 });
    addCentrePin(third, 1, ConnDirAll);

    ConnEndList terminals = { ConnEnd(left, 1), ConnEnd(right, 1),
            ConnEnd(third, 1) };
    router.hyperedgeRerouter()->registerHyperedgeForRerouting(terminals);
    router.processTransaction();

    ConnRefList created =
            router.hyperedgeRerouter()->newAndDeletedObjectLists(0)
            .newConnectorList;
    if (created.empty()) {
        return;
    }
    for (ShapeRef *terminal : { left, right, third }) {
        bool connected = false;
        for (ConnRef *conn : created) {
            auto ends = conn->endpointConnEnds();
            connected = connected || ends.first.shape() == terminal ||
                    ends.second.shape() == terminal;
        }
        EXPECT_TRUE(connected) << "shape " << terminal->id();
    }
    for (ConnRef *conn : created) {
        auto ends = conn->endpointConnEnds();
        for (ShapeRef *unreachable : { left, right }) {
            if (ends.first.shape() == unreachable ||
                    ends.second.shape() == unreachable) {
                EXPECT_FALSE(conn->hasValidRoute()) << "connector "
                        << conn->id() << " to shape " << unreachable->id();
            }
        }
    }
}

// A junction with a fixed position joins five shapes, and hyperedge
// improvement may add and delete junctions. It splits the junction and
// creates connectors between the junctions. Every shape can be reached, so
// every connector has a valid route.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/67: the two
// connectors the improver creates report hasValidRoute() false until the next
// transaction. Disabled until it is fixed.
TEST(HasValidRouteHyperedgeImprovement,
        DISABLED_TrueForConnectorsImprovementCreates) {
    Router router(OrthogonalRouting);
    router.setRoutingOption(
            improveHyperedgeRoutesMovingAddingAndDeletingJunctions, true);
    const double corners[5][2] = {
        { 0, 180 }, { 180, 400 }, { 180, 0 }, { 500, 100 }, { 500, 260 } };
    std::vector<ShapeRef *> shapes;
    for (const auto& corner : corners) {
        Rectangle rectangle(Point(corner[0], corner[1]),
                Point(corner[0] + 40, corner[1] + 40));
        shapes.push_back(new ShapeRef(&router, rectangle));
        addCentrePin(shapes.back(), 1, ConnDirAll);
    }
    JunctionRef *junction = new JunctionRef(&router, Point(200, 200));
    junction->setPositionFixed(true);
    for (ShapeRef *shape : shapes) {
        new ConnRef(&router, ConnEnd(junction), ConnEnd(shape, 1));
    }

    router.processTransaction();

    ASSERT_FALSE(router.newAndDeletedObjectListsFromHyperedgeImprovement()
            .newConnectorList.empty()) << "the junction wasn't split";
    for (ConnRef *conn : router.connRefs) {
        EXPECT_TRUE(conn->hasValidRoute()) << "connector " << conn->id()
                << ": " << routeToString(conn->displayRoute());
    }
}

// ---- State of the connectors HyperedgeRerouter creates ---------------------
// A hyperedge over four terminals, registered as a list of terminals; one of
// them, `inner`, lies inside the shape of another, `outer`, so the hyperedge
// has to run through `outer`. Right after the transaction that reroutes it,
// each new connector must report the state normal routing gives it:
// route() has at least two points (setFixedExistingRoute() and crossing
// improvement read it), needsRepaint() is true, and a connector that runs
// through `outer` without being attached to it reports
// hasCrossingObstacles().
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/66: until the next
// transaction routes them again, the new connectors have an empty route(),
// report needsRepaint() false, and report no crossing. Disabled until it is
// fixed.
TEST(HyperedgeRerouterRouteState, DISABLED_NewConnectorsReportTheirRoute) {
    Router router(OrthogonalRouting);
    auto addShape = [&](double x, double y, double size) {
        Rectangle rect(Point(x, y), Point(x + size, y + size));
        ShapeRef *shape = new ShapeRef(&router, rect);
        addCentrePin(shape, 1, ConnDirAll);
        return shape;
    };
    ShapeRef *outer = addShape(0, 0, 200);
    ShapeRef *inner = addShape(20, 20, 40);
    ShapeRef *right = addShape(400, 0, 40);
    ShapeRef *below = addShape(400, 300, 40);
    router.processTransaction();

    ConnEndList terminals = { ConnEnd(inner, 1), ConnEnd(outer, 1),
            ConnEnd(right, 1), ConnEnd(below, 1) };
    size_t index =
            router.hyperedgeRerouter()->registerHyperedgeForRerouting(terminals);
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/HyperedgeRerouterRouteState_NewConnectorsReportTheirRoute");

    const Box outerBox = outer->polygon().offsetBoundingBox(0);
    HyperedgeNewAndDeletedObjectLists lists =
            router.hyperedgeRerouter()->newAndDeletedObjectLists(index);
    ASSERT_FALSE(lists.newConnectorList.empty());
    for (ConnRef *conn : lists.newConnectorList) {
        SCOPED_TRACE("connector " + std::to_string(conn->id()) + ": " +
                routeToString(conn->displayRoute()));
        EXPECT_GE(conn->route().size(), 2u);
        EXPECT_TRUE(conn->needsRepaint());

        std::pair<ConnEnd, ConnEnd> ends = conn->endpointConnEnds();
        bool attachedToOuter = ends.first.shape() == outer ||
                ends.second.shape() == outer;
        bool throughOuter = false;
        for (const Point& p : conn->displayRoute().ps) {
            throughOuter = throughOuter || (p.x > outerBox.min.x &&
                    p.x < outerBox.max.x && p.y > outerBox.min.y &&
                    p.y < outerBox.max.y);
        }
        if (throughOuter && !attachedToOuter) {
            EXPECT_TRUE(conn->hasCrossingObstacles());
        }
    }
}

// ---- The route of an orthogonal connector that no path reaches -------------

namespace {

struct FallbackCase {
    std::string name;
    // The walled-in end is a shape's pin; otherwise it's a free point.
    bool pinEnd;
    // The walled-in end is the connector's source; otherwise its destination.
    bool walledInSource;
    // The other end lines up with the walled-in one, so that a straight line
    // between them is orthogonal.
    bool aligned;
};

std::string fallbackCaseName(
        const ::testing::TestParamInfo<FallbackCase>& info) {
    return info.param.name;
}

void PrintTo(const FallbackCase& param, std::ostream* os) {
    *os << param.name;
}

class OrthogonalFallbackRoute : public ::testing::TestWithParam<FallbackCase> {
};

}  // namespace

// Four shapes form a closed wall around (100, 100)-(200, 200); one end of an
// orthogonal connector lies inside, at (150, 150) or on the centre pin of a
// shape there, and the other outside. No path exists, and the connector
// reports hasValidRoute() false. Its route still joins its two ends, with
// only horizontal and vertical segments, as for every orthogonal connector:
// nudging relies on that (see #73).
//
// The cases where the two ends don't line up reproduce
// analysis/orthogonal-fallback-route: the route is a single diagonal segment
// between the two ends. They are disabled until it is fixed.
TEST_P(OrthogonalFallbackRoute, IsOrthogonal) {
    const FallbackCase& param = GetParam();
    Router router(OrthogonalRouting);
    // ShapeRef takes a non-const polygon, so each wall is copied.
    const Rectangle walls[] = {
        Rectangle(Point(80, 80), Point(220, 100)),
        Rectangle(Point(80, 200), Point(220, 220)),
        Rectangle(Point(80, 80), Point(100, 220)),
        Rectangle(Point(200, 80), Point(220, 220)),
    };
    for (Rectangle wall : walls) {
        new ShapeRef(&router, wall);
    }
    ConnEnd inside(Point(150, 150));
    if (param.pinEnd) {
        Rectangle innerRect(Point(130, 130), Point(170, 170));
        ShapeRef *inner = new ShapeRef(&router, innerRect);
        addCentrePin(inner, 1, ConnDirAll);
        inside = ConnEnd(inner, 1);
    }
    ConnEnd outside(Point(400, param.aligned ? 150 : 300));
    ConnRef *conn = param.walledInSource ?
            new ConnRef(&router, inside, outside) :
            new ConnRef(&router, outside, inside);
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/OrthogonalFallbackRoute_IsOrthogonal_" + param.name);

    EXPECT_FALSE(conn->hasValidRoute());
    const Polygon& route = conn->displayRoute();
    ASSERT_GE(route.size(), 2u);
    const Point& insidePoint = param.walledInSource ?
            route.at(0) : route.at(route.size() - 1);
    const Point& outsidePoint = param.walledInSource ?
            route.at(route.size() - 1) : route.at(0);
    EXPECT_TRUE(insidePoint.equals(Point(150, 150)))
            << routeToString(route);
    EXPECT_TRUE(outsidePoint.equals(Point(400, param.aligned ? 150 : 300)))
            << routeToString(route);
    EXPECT_TRUE(isOrthogonalRoute(route)) << routeToString(route);
}

INSTANTIATE_TEST_SUITE_P(Aligned, OrthogonalFallbackRoute,
        ::testing::Values(
            FallbackCase{"PointSourceAligned", false, true, true},
            FallbackCase{"PointDestinationAligned", false, false, true},
            FallbackCase{"PinSourceAligned", true, true, true},
            FallbackCase{"PinDestinationAligned", true, false, true}),
        fallbackCaseName);

// Disabled until the route of an orthogonal connector without a path is
// orthogonal.
INSTANTIATE_TEST_SUITE_P(DISABLED_NotAligned, OrthogonalFallbackRoute,
        ::testing::Values(
            FallbackCase{"PointSourceNotAligned", false, true, false},
            FallbackCase{"PointDestinationNotAligned", false, false, false},
            FallbackCase{"PinSourceNotAligned", true, true, false},
            FallbackCase{"PinDestinationNotAligned", true, false, false}),
        fallbackCaseName);
