#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "gmock/gmock.h"
#include "helpers.h"

/*
 * Test nudging of many routes at once. It checks following issue https://github.com/Aksem/adaptagrams/issues/24 .
 * Reproducible example from https://github.com/Aksem/libavoid-js/issues/23
 * */


class NudgingOrthogonalRouter : public ::testing::Test {
protected:
    void SetUp() override {
        router = new Avoid::Router(Avoid::OrthogonalRouting);
        router->setRoutingParameter(Avoid::RoutingParameter::shapeBufferDistance, 30);
        router->setRoutingParameter(Avoid::RoutingParameter::idealNudgingDistance, 10);
        router->setRoutingOption(Avoid::RoutingOption::nudgeOrthogonalSegmentsConnectedToShapes, true);
        router->setRoutingOption(Avoid::RoutingOption::nudgeOrthogonalTouchingColinearSegments, false);
        router->setRoutingOption(Avoid::RoutingOption::performUnifyingNudgingPreprocessingStep, true);
        router->setRoutingOption(Avoid::RoutingOption::nudgeSharedPathsWithCommonEndPoint, true);
    }

    void TearDown() override {
        delete router;
    }

    // , unsigned int shapeId, unsigned int connectionId, unsigned int connectionId2 = 0
    Avoid::ShapeRef* addChild(Avoid::Point topLeft, Avoid::Point bottomRight) {
        Avoid::Rectangle childRectangle(topLeft, bottomRight);
        Avoid::ShapeRef *childShape = new Avoid::ShapeRef(router, childRectangle);
        return childShape;
    }

    Avoid::ConnRef*  connectShapes(Avoid::ShapeRef *shape1, Avoid::ShapeRef *shape2) {
        Avoid::ShapeConnectionPin *shapeConnectionPinSrc1 = new Avoid::ShapeConnectionPin(shape1, 1,
                               0.5, 0.5, true, 0.0, Avoid::ConnDirAll);
        shapeConnectionPinSrc1->setExclusive(false);
        Avoid::ConnEnd connRefSrcConnEnd(shape1, 1);

        Avoid::ShapeConnectionPin *shapeConnectionPinDest1 = new Avoid::ShapeConnectionPin(shape2, 1,
                               0.5, 0.5, true, 0.0, Avoid::ConnDirAll);
        shapeConnectionPinDest1->setExclusive(false);
        Avoid::ConnEnd connRefDestConnEnd(shape2, 1);

        Avoid::ConnRef *connection = new Avoid::ConnRef(router, connRefSrcConnEnd, connRefDestConnEnd);
        return connection;
    }

    Avoid::Router *router;
};

TEST_F(NudgingOrthogonalRouter, Multiple) {
    // currently this test also checks whether routing with nudging doesn't crash in this particular case.
    // (reproduces https://github.com/Aksem/adaptagrams/issues/24 )
    int w = 120;
    int h = 120;

    Avoid::ShapeRef *shapeRef1 = addChild({ 0, 680 }, { 0.0 + w, 700.0 + h });
    Avoid::ShapeRef *shapeRef2 = addChild({ 320, 1055 }, { 320.0 + w, 1055.0 + h });
    Avoid::ShapeRef *shapeRef3 = addChild({ 320, 1255 }, { 320.0 + w, 1255.0 + h });
    Avoid::ShapeRef *shapeRef4 = addChild({ 320, 1255 }, { 320.0 + w, 1255.0 + h });
    Avoid::ShapeRef *shapeRef5 = addChild({ 320, 1565 }, { 320.0 + w, 1565.0 + h });
    Avoid::ShapeRef *shapeRef6 = addChild({ 320, 1735 }, { 320.0 + w, 1735.0 + h });
    Avoid::ShapeRef *shapeRef7 = addChild({ 320, 1905 }, { 320.0 + w, 1905.0 + h });
    Avoid::ShapeRef *shapeRef8 = addChild({ 320, 2075 }, { 320.0 + w, 2075.0 + h });
    Avoid::ShapeRef *shapeRef9 = addChild({ 640, 1605 }, { 640.0 + w, 1605.0 + h });
    Avoid::ShapeRef *shapeRef10 = addChild({ 320, 2245 }, { 320.0 + w, 2245.0 + h });
    Avoid::ShapeRef *shapeRef11 = addChild({ 640, 25 }, { 640.0 + w, 25.0 + h });
    Avoid::ShapeRef *shapeRef12 = addChild({ 320, 25 }, { 320.0 + w, 25.0 + h });

    std::vector<Avoid::ShapeRef *> shapes = { shapeRef1, shapeRef2, shapeRef3, shapeRef4, shapeRef5, shapeRef6, shapeRef7, shapeRef8, shapeRef9, shapeRef10, shapeRef11, shapeRef12 };

    int numConnections = 2;
    std::vector<Avoid::ConnRef *> connections;
    for (int i = 0; i < shapes.size(); i++)
    {
        // create two way connections between shapes
        for (int j = 0; j < shapes.size(); j++)
        {
            // Create multiple connections between shape[i] and shape[j]
            for (int k = 0; k < numConnections; k++)
            {
                connections.push_back(connectShapes(shapes[i], shapes[j]));
            }
        }
    }

    router->processTransaction();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/NudgingOrthogonalRouter_Multiple");

    for (Avoid::ConnRef *conn : connections)
    {
        router->deleteConnector(conn);
    }

    for (Avoid::ShapeRef *shapeRef : shapes)
    {
        router->deleteShape(shapeRef);
    }
}

// ---- Pairs of connectors that share a path ---------------------------------
// With nudgeSharedPathsWithCommonEndPoint off, nudging keeps the segments of
// two connectors that share a path with a common end point together. Which
// connectors form such a pair must not depend on their ids beyond telling
// them apart: a connector that shares no path with another must route the
// same whatever its id.

namespace {

// The routes of three connectors: 1 and 3 join the same two pins in opposite
// directions, so they share a path with a common end point; the third,
// `unrelatedId`, shares nothing with them.
std::string routesWithUnrelatedConnector(unsigned int unrelatedId) {
    Avoid::Router router(Avoid::OrthogonalRouting);
    router.setRoutingOption(Avoid::nudgeSharedPathsWithCommonEndPoint, false);
    router.setRoutingParameter(Avoid::shapeBufferDistance, 10);
    router.setRoutingParameter(Avoid::idealNudgingDistance, 5);
    auto addShape = [&](double x, double y, double w, double h) {
        Avoid::Rectangle rect(Avoid::Point(x, y), Avoid::Point(x + w, y + h));
        return new Avoid::ShapeRef(&router, rect);
    };
    // A non-exclusive pin at (x, y) from the shape's top left corner.
    auto addPin = [](Avoid::ShapeRef *shape, unsigned int pinClass, double x,
            double y, Avoid::ConnDirFlags dir) {
        auto *pin = new Avoid::ShapeConnectionPin(shape, pinClass, x, y,
                false, 0, dir);
        pin->setExclusive(false);
    };
    Avoid::ShapeRef *s0 = addShape(176, 552, 136, 144);
    addPin(s0, 1, 0, 57.6, Avoid::ConnDirLeft);
    Avoid::ShapeRef *s1 = addShape(228, 44, 84, 112);
    addPin(s1, 1, 0, 33.6, Avoid::ConnDirLeft);
    addPin(s1, 2, 0, 100.8, Avoid::ConnDirLeft);
    Avoid::ShapeRef *s2 = addShape(1160, 820, 48, 92);
    addPin(s2, 1, 9.6, 92, Avoid::ConnDirDown);
    addShape(1152, 456, 160, 192);
    addShape(1580, 640, 76, 212);

    Avoid::ConnRef *c1 = new Avoid::ConnRef(&router, Avoid::ConnEnd(s1, 2),
            Avoid::ConnEnd(s2, 1), 1);
    Avoid::ConnRef *c3 = new Avoid::ConnRef(&router, Avoid::ConnEnd(s2, 1),
            Avoid::ConnEnd(s1, 2), 3);
    Avoid::ConnRef *unrelated = new Avoid::ConnRef(&router,
            Avoid::ConnEnd(s1, 1), Avoid::ConnEnd(s0, 1), unrelatedId);
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/SharedPathPairs_UnrelatedConnectorIgnoresIdModulo65536-" +
            std::to_string(unrelatedId));
    return "connector 1: " + routeToString(c1->displayRoute()) +
            "\nconnector 3: " + routeToString(c3->displayRoute()) +
            "\nunrelated: " + routeToString(unrelated->displayRoute());
}

}  // namespace

// The unrelated connector gets the id 65539, which equals 3 modulo 65536, and
// then 85539, which doesn't; both are larger than the other two ids, so their
// order is the same. The routes must be the same.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/91: with 65539
// nudging treats the unrelated connector as if it were connector 3, and pulls
// connector 1's vertical segment from x = 218 onto the unrelated connector's
// at x = 166. Disabled until it is fixed.
TEST(SharedPathPairs, DISABLED_UnrelatedConnectorIgnoresIdModulo65536) {
    EXPECT_EQ(routesWithUnrelatedConnector(65539),
            routesWithUnrelatedConnector(85539));
}
