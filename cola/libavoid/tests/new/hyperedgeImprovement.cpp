#include <string>

#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * Routes of hyperedges after hyperedge improvement, which runs at the end of
 * each transaction and moves junctions (improveHyperedgeRoutesMovingJunctions,
 * on by default).
 */

using namespace Avoid;

namespace {

// Expects every connector of `junction` to meet it at its
// recommendedPosition(), where improvement moved it.
void expectConnectorsMeetJunction(Router& router, JunctionRef *junction) {
    const Point& at = junction->recommendedPosition();
    for (ConnRef *conn : router.connRefs) {
        auto ends = conn->endpointConnEnds();
        const PolyLine& route = conn->displayRoute();
        ASSERT_GE(route.size(), 1u) << "connector " << conn->id();
        if (ends.first.junction() == junction) {
            EXPECT_TRUE(route.ps.front().equals(at)) << "connector "
                    << conn->id() << ": " << routeToString(route)
                    << ", junction recommended at " << pointToString(at);
        }
        if (ends.second.junction() == junction) {
            EXPECT_TRUE(route.ps.back().equals(at)) << "connector "
                    << conn->id() << ": " << routeToString(route)
                    << ", junction recommended at " << pointToString(at);
        }
    }
}

ShapeRef *addShapeWithCentrePin(Router& router, double x, double y) {
    Rectangle rectangle(Point(x, y), Point(x + 40, y + 40));
    ShapeRef *shape = new ShapeRef(&router, rectangle);
    addCentrePin(shape, 1, ConnDirAll);
    return shape;
}

}  // namespace

// A junction placed by the user on the centre pin of s0, joined to s0 and to
// two shapes to its right. Improvement moves the junction toward the two
// shapes; the connector to s0 then runs from the junction to s0.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/77: the connector to
// s0 keeps its zero-length route at (20, 500), and s0 is left unconnected.
// Disabled until it is fixed.
TEST(HyperedgeImprovement, DISABLED_JunctionMovedOffAPinKeepsItsConnectors) {
    Router router(OrthogonalRouting);
    ShapeRef *s0 = addShapeWithCentrePin(router, 0, 480);
    ShapeRef *s1 = addShapeWithCentrePin(router, 300, 400);
    ShapeRef *s2 = addShapeWithCentrePin(router, 300, 560);
    JunctionRef *junction = new JunctionRef(&router, Point(20, 500));
    new ConnRef(&router, ConnEnd(s0, 1), ConnEnd(junction));
    new ConnRef(&router, ConnEnd(junction), ConnEnd(s1, 1));
    new ConnRef(&router, ConnEnd(junction), ConnEnd(s2, 1));

    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HyperedgeImprovement_"
            "JunctionMovedOffAPinKeepsItsConnectors");

    expectConnectorsMeetJunction(router, junction);
}

// Shapes A and B have pins on the sides that face each other, at (40, 20)
// and (100, 20); a junction placed by the user between them, at (70, 20),
// joins them and shape C to their right. Improvement moves the junction onto
// B's pin.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/77: the connector to
// B keeps its route from (70, 20), where the junction was. Disabled until it
// is fixed.
TEST(HyperedgeImprovement, DISABLED_JunctionMovedOntoAPinKeepsItsConnectors) {
    Router router(OrthogonalRouting);
    Rectangle ra(Point(0, 0), Point(40, 40));
    Rectangle rb(Point(100, 0), Point(140, 40));
    Rectangle rc(Point(240, 0), Point(280, 40));
    ShapeRef *a = new ShapeRef(&router, ra);
    ShapeRef *b = new ShapeRef(&router, rb);
    ShapeRef *c = new ShapeRef(&router, rc);
    new ShapeConnectionPin(a, 1, ATTACH_POS_RIGHT, ATTACH_POS_CENTRE, true,
            0, ConnDirRight);
    new ShapeConnectionPin(b, 1, ATTACH_POS_LEFT, ATTACH_POS_CENTRE, true,
            0, ConnDirLeft);
    addCentrePin(c, 1, ConnDirAll);
    JunctionRef *junction = new JunctionRef(&router, Point(70, 20));
    new ConnRef(&router, ConnEnd(junction), ConnEnd(a, 1));
    new ConnRef(&router, ConnEnd(junction), ConnEnd(b, 1));
    new ConnRef(&router, ConnEnd(junction), ConnEnd(c, 1));

    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HyperedgeImprovement_"
            "JunctionMovedOntoAPinKeepsItsConnectors");

    expectConnectorsMeetJunction(router, junction);
}
