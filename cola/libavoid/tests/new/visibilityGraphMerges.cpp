#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * While it builds the orthogonal visibility graph, the sweep collects the
 * candidate segments of each horizontal line and merges the ones that
 * overlap (SegmentListWrapper::insert() in orthogonal.cpp). When a new
 * segment overlaps several, they are merged into one of them, and the merged
 * segment keeps that one's shapeSide flag, which decides the IDs of vertices
 * created on the line later, and so the routes. These tests pin down which
 * segment that is, so that a faster way of finding the overlapping segments
 * (mjwybrow/adaptagrams#90) can't change it unnoticed.
 *
 * Both scenes come from shrinking random scenes: without any one of their
 * objects, the routes no longer depend on that choice.
 */

using namespace Avoid;

class VisibilityGraphMerges : public ::testing::Test {
protected:
    void SetUp() override {
        router = new Router(OrthogonalRouting);
    }

    void TearDown() override {
        delete router;
    }

    ShapeRef *addShape(Point topLeft, Point bottomRight) {
        Rectangle rectangle(topLeft, bottomRight);
        return new ShapeRef(router, rectangle);
    }

    ConnRef *addConnector(Point source, ConnDirFlags sourceDirs, Point target,
            ConnDirFlags targetDirs) {
        return new ConnRef(router, ConnEnd(source, sourceDirs),
                ConnEnd(target, targetDirs));
    }

    Router *router;
};

// On the line y = 390, a free endpoint visible only downwards gives a segment
// without shapeSide, (420, 390). Another free endpoint, (50, 390), then gives
// the segment left of it, with shapeSide, and the one right of it, which
// overlaps both. They merge into the segment inserted later, so the line keeps
// shapeSide and `conn` runs along it. Scanning the segments in the other
// order keeps the first one instead, and `conn` runs along y = 400.
TEST_F(VisibilityGraphMerges, BridgedFreeEndpointKeepsLaterSegment) {
    addShape({ 180, 320 }, { 260, 380 });
    addConnector({ 250, 330 }, ConnDirDown, { 420, 390 }, ConnDirDown);
    addConnector({ 50, 390 }, ConnDirAll, { 280, 230 },
            ConnDirUp | ConnDirLeft | ConnDirRight);
    ConnRef *conn = addConnector({ 360, 220 }, ConnDirRight, { 210, 380 },
            ConnDirUp | ConnDirDown | ConnDirLeft);
    addConnector({ 410, 400 }, ConnDirAll, { 230, 210 },
            ConnDirLeft | ConnDirRight);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/VisibilityGraphMerges_BridgedFreeEndpointKeepsLaterSegment");

    std::vector<Point> expected = { { 360, 220 }, { 406, 220 }, { 406, 390 },
            { 210, 390 }, { 210, 380 } };
    EXPECT_THAT(conn, IsEqualToRoute(expected));
}

// The same with a pin: on the line y = 170, the pin at the middle of the
// bottom side of `inner`, visible only downwards, gives a segment without
// shapeSide. Then `inner`'s bottom side gives the segment left of it and the
// side itself, which overlaps both; the line keeps shapeSide and `conn` runs
// along it. Scanning in the other order, `conn` runs along y = 180.
TEST_F(VisibilityGraphMerges, BridgedPinKeepsLaterSegment) {
    addShape({ 90, 100 }, { 170, 180 });
    ShapeRef *inner = addShape({ 100, 110 }, { 130, 170 });
    new ShapeConnectionPin(inner, 1, ATTACH_POS_CENTRE, ATTACH_POS_BOTTOM,
            true, 0.0, ConnDirDown);
    addConnector({ 370, 300 }, ConnDirUp | ConnDirLeft, { 380, 310 },
            ConnDirDown | ConnDirLeft | ConnDirRight);
    ConnRef *conn = addConnector({ 150, 100 },
            ConnDirDown | ConnDirLeft | ConnDirRight, { 230, 130 },
            ConnDirDown);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/VisibilityGraphMerges_BridgedPinKeepsLaterSegment");

    std::vector<Point> expected = { { 150, 100 }, { 200, 100 }, { 200, 170 },
            { 230, 170 }, { 230, 130 } };
    EXPECT_THAT(conn, IsEqualToRoute(expected));
}
