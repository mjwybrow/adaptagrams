#include <map>
#include <string>

#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * Routes of connectors with checkpoints: setRoutingCheckpoints() reroutes the
 * connector in the next processTransaction(), and the route passes through
 * its checkpoints.
 */

using namespace Avoid;

class CheckpointRerouteRouter : public ::testing::Test {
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

    Router *router;
};

TEST_F(CheckpointRerouteRouter, SetRoutingCheckpointsCausesReroute) {
    // Create two shapes with a connector between them.
    ShapeRef *leftShape = addShape({ 100, 100 }, { 200, 200 }, 1);
    ShapeRef *rightShape = addShape({ 400, 100 }, { 500, 200 }, 2);

    ConnEnd srcEnd(leftShape, 100);
    ConnEnd dstEnd(rightShape, 100);
    ConnRef *connRef = new ConnRef(router, srcEnd, dstEnd);

    // Initial route calculation.
    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/CheckpointReroute_SetRoutingCheckpointsCausesReroute-1");

    // Record the route before adding checkpoints.
    Polygon routeBefore = connRef->displayRoute();

    // Now set checkpoints on the connector — this should trigger rerouting.
    std::vector<Checkpoint> checkpoints;
    checkpoints.push_back(Checkpoint(Point(300, 300)));
    connRef->setRoutingCheckpoints(checkpoints);

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/CheckpointReroute_SetRoutingCheckpointsCausesReroute-2");

    // Record the route after adding checkpoints.
    Polygon routeAfter = connRef->displayRoute();

    // The route must have changed because the checkpoint pulls the path
    // through (300, 300) which is below the direct horizontal path.
    EXPECT_NE(routeBefore.size(), routeAfter.size())
        << "Route should change after setRoutingCheckpoints + processTransaction";
}

TEST_F(CheckpointRerouteRouter, UpdatedCheckpointsCauseReroute) {
    // Create two shapes with a connector between them.
    ShapeRef *leftShape = addShape({ 100, 100 }, { 200, 200 }, 1);
    ShapeRef *rightShape = addShape({ 400, 100 }, { 500, 200 }, 2);

    ConnEnd srcEnd(leftShape, 100);
    ConnEnd dstEnd(rightShape, 100);
    ConnRef *connRef = new ConnRef(router, srcEnd, dstEnd);

    // Set initial checkpoint and route.
    std::vector<Checkpoint> checkpoints1;
    checkpoints1.push_back(Checkpoint(Point(300, 300)));
    connRef->setRoutingCheckpoints(checkpoints1);
    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/CheckpointReroute_UpdatedCheckpointsCauseReroute-1");

    Polygon routeWithCheckpoint1 = connRef->displayRoute();

    // Change the checkpoint to a different location.
    std::vector<Checkpoint> checkpoints2;
    checkpoints2.push_back(Checkpoint(Point(300, 50)));
    connRef->setRoutingCheckpoints(checkpoints2);
    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/CheckpointReroute_UpdatedCheckpointsCauseReroute-2");

    Polygon routeWithCheckpoint2 = connRef->displayRoute();

    // The two routes should differ because the checkpoint moved.
    EXPECT_FALSE(routesEqual(routeWithCheckpoint1, routeWithCheckpoint2))
        << "Route should change when checkpoints are updated via setRoutingCheckpoints: "
        << routeToString(routeWithCheckpoint2);
}

// ---- A checkpoint with a crossing penalty --------------------------------

// The parameter is the crossing penalty.
class CheckpointWithCrossingPenalty : public ::testing::TestWithParam<double> {
};

// Connector 37 has a checkpoint at (400, 707) and crosses other connectors.
// Shapes have a pin of class 1 on the middle of each side. The scene, its
// ids and its routing parameters come from a random sequence of edits, reduced
// automatically.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/71 with a penalty of
// 50: the route leaves out the checkpoint, (1265, 100) (1265, 440) (800, 440)
// (800, 7). Without a penalty it passes through it.
TEST_P(CheckpointWithCrossingPenalty, RouteKeepsItsCheckpoint) {
    Router router(OrthogonalRouting);
    router.setRoutingParameter(idealNudgingDistance, 4);
    router.setRoutingParameter(segmentPenalty, 10);
    router.setRoutingParameter(crossingPenalty, GetParam());
    // id, left, top; each shape is 70 wide and 60 high.
    const double boxes[][3] = { { 6, 1230, 40 }, { 9, 480, 270 },
        { 13, 100, 440 }, { 14, 260, 500 }, { 15, 680, 470 },
        { 19, 690, 630 }, { 20, 890, 700 }, { 22, 1290, 640 },
        { 23, 30, 870 }, { 24, 480, 900 }, { 73, 830, 500 } };
    std::map<int, ShapeRef *> shapes;
    for (const auto& box : boxes) {
        Rectangle rectangle(Point(box[1], box[2]),
                Point(box[1] + 70, box[2] + 60));
        ShapeRef *shape = new ShapeRef(&router, rectangle,
                static_cast<unsigned int>(box[0]));
        const double pos[4][2] = {
            { 0.5, 0 }, { 0.5, 1 }, { 0, 0.5 }, { 1, 0.5 } };
        const ConnDirFlags dirs[4] = {
            ConnDirUp, ConnDirDown, ConnDirLeft, ConnDirRight };
        for (int i = 0; i < 4; ++i) {
            (new ShapeConnectionPin(shape, 1, pos[i][0], pos[i][1], true,
                    0.0, dirs[i]))->setExclusive(false);
        }
        shapes[static_cast<int>(box[0])] = shape;
    }
    auto pin = [&](int id) { return ConnEnd(shapes[id], 1); };
    auto at = [](double x, double y) { return ConnEnd(Point(x, y)); };
    new ConnRef(&router, pin(23), at(1000, 257), 32);
    new ConnRef(&router, pin(14), at(800, 307), 35);
    ConnRef *conn = new ConnRef(&router, pin(6), at(800, 7), 37);
    const Point checkpoint(400, 707);
    conn->setRoutingCheckpoints({ Checkpoint(checkpoint) });
    new ConnRef(&router, pin(14), pin(9), 44);
    new ConnRef(&router, pin(15), pin(6), 52);
    new ConnRef(&router, pin(22), at(200, 307), 59);

    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/CheckpointWithCrossingPenalty_RouteKeepsItsCheckpoint_" +
            std::to_string(static_cast<int>(GetParam())));

    Point before;
    EXPECT_TRUE(routePointBefore(conn->displayRoute(), checkpoint, before))
            << routeToString(conn->displayRoute());
}

std::string penaltyName(const ::testing::TestParamInfo<double>& info) {
    return std::to_string(static_cast<int>(info.param));
}

INSTANTIATE_TEST_SUITE_P(NoPenalty, CheckpointWithCrossingPenalty,
        ::testing::Values(0.0), penaltyName);

// Disabled until the route keeps its checkpoint with a crossing penalty.
INSTANTIATE_TEST_SUITE_P(DISABLED_Penalty, CheckpointWithCrossingPenalty,
        ::testing::Values(50.0), penaltyName);
