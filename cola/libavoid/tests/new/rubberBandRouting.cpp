#include <algorithm>
#include <string>
#include <vector>

#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * Router::RubberBandRouting: when the destination of a polyline connector is
 * moved, the router extends the existing route instead of searching again
 * from the source.
 */

using namespace Avoid;

namespace {

// True if the segment from `a` to `b` runs through the inside of `box`, not
// only along its sides or through a corner. The segment is clipped to the
// closed box (Liang-Barsky); a box is convex, so the clipped piece runs
// through the inside exactly when its middle lies strictly inside.
bool segmentCrossesBox(const Point& a, const Point& b, const Box& box) {
    double t0 = 0, t1 = 1;
    const double d[2] = { b.x - a.x, b.y - a.y };
    const double lo[2] = { box.min.x - a.x, box.min.y - a.y };
    const double hi[2] = { box.max.x - a.x, box.max.y - a.y };
    for (int k = 0; k < 2; ++k) {
        if (d[k] == 0) {
            if (lo[k] > 0 || hi[k] < 0) return false;
            continue;
        }
        double ta = lo[k] / d[k], tb = hi[k] / d[k];
        if (ta > tb) std::swap(ta, tb);
        t0 = std::max(t0, ta);
        t1 = std::min(t1, tb);
    }
    if (t1 <= t0) return false;
    const double t = (t0 + t1) / 2;
    const Point m(a.x + t * d[0], a.y + t * d[1]);
    return m.x > box.min.x && m.x < box.max.x && m.y > box.min.y &&
            m.y < box.max.y;
}

// Fails the current test for each bend of `route` that no shape in `boxes`
// needs: the segment that would replace it, from the point before it to the
// point after it, runs through no shape.
void expectEveryBendNeeded(const Polygon& route, const std::vector<Box>& boxes) {
    for (size_t i = 1; i + 1 < route.size(); ++i) {
        bool needed = false;
        for (const Box& box : boxes) {
            needed = needed || segmentCrossesBox(route.ps[i - 1],
                    route.ps[i + 1], box);
        }
        EXPECT_TRUE(needed) << "the bend at " << pointToString(route.ps[i])
                << " goes around nothing: " << routeToString(route);
    }
}

}  // namespace

// The destination is dragged around a row of three shapes. The route stays
// pulled around the shapes it has passed, so it differs from the route a new
// router would find: at (650, 50) a new router goes over the shapes, and this
// one stays below them. The expected routes record the current behaviour.
TEST(RubberBandRouting, RouteFollowsDraggedDestination) {
    Router router(PolyLineRouting);
    router.RubberBandRouting = true;
    for (int i = 0; i < 3; ++i) {
        Rectangle rectangle(Point(100 + 200 * i, 0), Point(200 + 200 * i, 300));
        new ShapeRef(&router, rectangle);
    }
    ConnRef *conn = new ConnRef(&router, ConnEnd(Point(0, 200)),
            ConnEnd(Point(250, 200)));

    struct Step {
        Point destination;
        std::vector<Point> route;
    };
    const std::vector<Step> steps = {
        { Point(250, 200), { {0, 200}, {100, 300}, {200, 300}, {250, 200} } },
        { Point(450, 200), { {0, 200}, {100, 300}, {400, 300}, {450, 200} } },
        { Point(650, 50), { {0, 200}, {100, 300}, {600, 300}, {650, 50} } },
        { Point(650, -50), { {0, 200}, {100, 300}, {600, 300}, {650, -50} } },
        { Point(450, 40), { {0, 200}, {100, 300}, {600, 300}, {600, 0},
                            {500, 0}, {450, 40} } },
        { Point(250, 40), { {0, 200}, {100, 300}, {600, 300}, {600, 0},
                            {300, 0}, {250, 40} } },
    };

    for (size_t i = 0; i < steps.size(); ++i) {
        SCOPED_TRACE("step " + std::to_string(i + 1));
        if (i > 0) {
            conn->setDestEndpoint(ConnEnd(steps[i].destination));
        }
        router.processTransaction();
        router.outputDiagramSVG(IMAGE_OUTPUT_PATH
                "output/RubberBandRouting_RouteFollowsDraggedDestination-" +
                std::to_string(i + 1));
        EXPECT_THAT(conn, IsEqualToRoute(steps[i].route));
        ASSERT_EQ(verticesWithSearchState(&router), 0u);
    }
}

// The route bends around the corners of a shape, (0, 200) (100, 300)
// (200, 300) (300, 200). The shape is then deleted, with the destination
// dragged in the same transaction or without. The route then runs from the
// source to the destination. The parameter says whether the destination is
// dragged.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/68, with and without
// the drag: rubber-band routing restarts from the vertex of a corner of the
// deleted shape. Debug builds fail `m_start_vert` in
// ConnRef::generateStandardPath(), and Release builds crash. Disabled until it
// is fixed.
class RubberBandRoutingShapeDeleted : public ::testing::TestWithParam<bool> {
};

TEST_P(RubberBandRoutingShapeDeleted, DISABLED_RouteRunsBetweenTheEnds) {
    const bool dragged = GetParam();
    Router router(PolyLineRouting);
    router.RubberBandRouting = true;
    Rectangle wall(Point(100, 0), Point(200, 300));
    ShapeRef *shape = new ShapeRef(&router, wall);
    ConnRef *conn = new ConnRef(&router, ConnEnd(Point(0, 200)),
            ConnEnd(Point(300, 200)));
    router.processTransaction();
    const std::string svg = IMAGE_OUTPUT_PATH
            "output/RubberBandRoutingShapeDeleted_RouteRunsBetweenTheEnds_" +
            std::string(dragged ? "Dragged" : "NotDragged");
    router.outputDiagramSVG(svg + "-1");
    ASSERT_THAT(conn, IsEqualToRoute(std::vector<Point>{
            { 0, 200 }, { 100, 300 }, { 200, 300 }, { 300, 200 } }));

    const Point destination = dragged ? Point(320, 210) : Point(300, 200);
    if (dragged) {
        conn->setDestEndpoint(ConnEnd(destination));
    }
    router.deleteShape(shape);
    router.processTransaction();
    router.outputDiagramSVG(svg + "-2");

    const PolyLine& route = conn->displayRoute();
    ASSERT_GE(route.size(), 2u);
    EXPECT_TRUE(route.ps.front().equals(Point(0, 200)))
            << routeToString(route);
    EXPECT_TRUE(route.ps.back().equals(destination)) << routeToString(route);
    EXPECT_TRUE(conn->hasValidRoute());
    EXPECT_EQ(verticesWithSearchState(&router), 0u);
}

INSTANTIATE_TEST_SUITE_P(Destination, RubberBandRoutingShapeDeleted,
        ::testing::Bool(),
        [](const ::testing::TestParamInfo<bool>& info) {
            return info.param ? "Dragged" : "NotDragged";
        });

// The drags of RouteFollowsDraggedDestination, and one more, back down to
// (650, 250), beside the last shape. However the route is pulled, every bend
// must go around a shape: without it the route would run through one.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/83 at the last drag:
// the route keeps the bend at (600, 0), the top right corner of the last
// shape, and goes straight back down, (0, 200) (100, 300) (600, 300) (600, 0)
// (650, 250). Disabled until it is fixed.
TEST(RubberBandRouting, DISABLED_RouteKeepsOnlyBendsAShapeNeeds) {
    Router router(PolyLineRouting);
    router.RubberBandRouting = true;
    std::vector<Box> boxes;
    for (int i = 0; i < 3; ++i) {
        Rectangle rectangle(Point(100 + 200 * i, 0), Point(200 + 200 * i, 300));
        new ShapeRef(&router, rectangle);
        boxes.push_back(rectangle.offsetBoundingBox(0));
    }
    ConnRef *conn = new ConnRef(&router, ConnEnd(Point(0, 200)),
            ConnEnd(Point(250, 200)));
    router.processTransaction();

    const Point drags[] = { Point(450, 200), Point(650, 50), Point(650, -50),
            Point(450, 40), Point(250, 40), Point(650, 250) };
    int step = 1;
    for (const Point& destination : drags) {
        SCOPED_TRACE("drag to " + pointToString(destination));
        conn->setDestEndpoint(ConnEnd(destination));
        router.processTransaction();
        router.outputDiagramSVG(IMAGE_OUTPUT_PATH
                "output/RubberBandRouting_RouteKeepsOnlyBendsAShapeNeeds-" +
                std::to_string(step++));
        expectEveryBendNeeded(conn->displayRoute(), boxes);
    }
}

// The route bends around the corners of a shape, (0, 200) (100, 300)
// (200, 300) (300, 200). In one transaction the destination is dragged to
// (320, 210) and the shape moves 1000 down, out of the way: nothing then
// lies between the ends, and the route must be the straight line.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/83: the route still
// goes around the shape at its new position, (0, 200) (100, 1300) (200, 1300)
// (320, 210). Disabled until it is fixed.
TEST(RubberBandRouting, DISABLED_RouteIsStraightWhenNothingIsInTheWay) {
    Router router(PolyLineRouting);
    router.RubberBandRouting = true;
    Rectangle wall(Point(100, 0), Point(200, 300));
    ShapeRef *shape = new ShapeRef(&router, wall);
    ConnRef *conn = new ConnRef(&router, ConnEnd(Point(0, 200)),
            ConnEnd(Point(300, 200)));
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/RubberBandRouting_RouteIsStraightWhenNothingIsInTheWay-1");
    ASSERT_THAT(conn, IsEqualToRoute(std::vector<Point>{
            { 0, 200 }, { 100, 300 }, { 200, 300 }, { 300, 200 } }));

    conn->setDestEndpoint(ConnEnd(Point(320, 210)));
    router.moveShape(shape, 0, 1000);
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/RubberBandRouting_RouteIsStraightWhenNothingIsInTheWay-2");

    EXPECT_THAT(conn, IsEqualToRoute(std::vector<Point>{
            { 0, 200 }, { 320, 210 } }));
}
