#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * Router::RubberBandRouting: when the destination of a polyline connector is
 * moved, the router extends the existing route instead of searching again
 * from the source.
 */

using namespace Avoid;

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
