#include <string>

#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * Router::setTransactionUse(false): every change to the scene is processed
 * at once. Changes made while an object is being constructed, or by the
 * router itself in the middle of a transaction, must not break it.
 */

using namespace Avoid;

// A connector created with both ends, after transactions were turned off.
// The constructor's setEndpoints() processes the change at once; the
// connector must then be routed between its ends.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/87: the constructor
// sets up its reroute flag only after setEndpoints() has routed the connector,
// so Debug builds fail `m_reroute_flag_ptr != nullptr` in
// ConnRef::generatePath(). Release builds pass. Disabled until it is fixed.
TEST(TransactionsOff, DISABLED_ConnectorCreatedWithEndpointsIsRouted) {
    Router router(OrthogonalRouting);
    router.setTransactionUse(false);
    ConnRef *conn = new ConnRef(&router, ConnEnd(Point(0, 0)),
            ConnEnd(Point(300, 100)));
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/TransactionsOff_ConnectorCreatedWithEndpointsIsRouted");

    const PolyLine& route = conn->displayRoute();
    ASSERT_GE(route.size(), 2u);
    EXPECT_TRUE(route.ps.front().equals(Point(0, 0))) << routeToString(route);
    EXPECT_TRUE(route.ps.back().equals(Point(300, 100))) << routeToString(route);
}

// A hyperedge with two junctions 10 apart, joined by one connector, built
// with transactions on and then processed with them off, with
// improveHyperedgeRoutesMovingAddingAndDeletingJunctions. The improver
// creates a junction during the transaction; the transaction must complete,
// and every connector must have a route.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/87: the new
// junction's pin starts a nested transaction, which runs the improver again,
// which creates another junction, until the stack overflows. Disabled until it
// is fixed.
TEST(TransactionsOff, DISABLED_HyperedgeImprovementCompletes) {
    Router router(OrthogonalRouting);
    router.setRoutingOption(
            improveHyperedgeRoutesMovingAddingAndDeletingJunctions, true);
    auto addShape = [&](double x, double y) {
        Rectangle rect(Point(x, y), Point(x + 40, y + 40));
        ShapeRef *shape = new ShapeRef(&router, rect);
        addCentrePin(shape, 1, ConnDirAll);
        return shape;
    };
    ShapeRef *s0 = addShape(0, 80);
    ShapeRef *s1 = addShape(300, 0);
    ShapeRef *s2 = addShape(300, 160);
    ShapeRef *s3 = addShape(300, 300);
    JunctionRef *j1 = new JunctionRef(&router, Point(150, 100));
    JunctionRef *j2 = new JunctionRef(&router, Point(160, 100));
    new ConnRef(&router, ConnEnd(s0, 1), ConnEnd(j1));
    new ConnRef(&router, ConnEnd(j1), ConnEnd(j2));
    new ConnRef(&router, ConnEnd(j2), ConnEnd(s1, 1));
    new ConnRef(&router, ConnEnd(j2), ConnEnd(s2, 1));
    new ConnRef(&router, ConnEnd(j1), ConnEnd(s3, 1));

    router.setTransactionUse(false);
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/TransactionsOff_HyperedgeImprovementCompletes");

    for (ConnRef *conn : router.connRefs) {
        EXPECT_GE(conn->displayRoute().size(), 2u) << "connector "
                << conn->id() << ": " << routeToString(conn->displayRoute());
    }
}
