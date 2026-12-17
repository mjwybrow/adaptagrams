#include <string>

#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * ShapeConnectionPin::setConnectionCost(): among the pins of one class, a
 * connector prefers the ones with a lower connection cost.
 */

using namespace Avoid;

namespace {

struct PinCostCase {
    std::string name;
    ConnType connType;
    // The connector starts at the shape with the two pins; otherwise it ends
    // there.
    bool pinsAtSource;
    // The pin nearer to the other shape costs 1000; otherwise the farther one
    // does. The other pin costs nothing.
    bool nearPinExpensive;
};

std::string caseName(const ::testing::TestParamInfo<PinCostCase>& info) {
    return info.param.name;
}

void PrintTo(const PinCostCase& param, std::ostream* os) {
    *os << param.name;
}

class PinConnectionCost : public ::testing::TestWithParam<PinCostCase> {};

}  // namespace

// Shape `a` has two pins of one class on its bottom side, at x = 20 and
// x = 80; shape `b` lies below the pin at x = 80, with one pin on its top.
// Without a cost, the route takes the pin at x = 80, straight down to `b`.
// One of the two pins costs 1000, much more than the detour through the
// other pin, and the route must use the pin that costs nothing.
//
// The buffer of 20 around shapes gives the detour a channel between the
// shapes. Without it the only detour runs along the bottom of `a` through
// the position of the pin at x = 80, and the route keeps that pin whatever
// its cost.
//
// The cases where the cost has to move the route away from the nearer pin
// at the connector's destination reproduce analysis/pin-connection-cost, for
// orthogonal and polyline routing: the route keeps the nearer pin. They are
// disabled until it is fixed. At the source the cost already decides.
TEST_P(PinConnectionCost, RouteUsesTheCheaperPin) {
    const PinCostCase& param = GetParam();
    Router router(param.connType == ConnType_PolyLine ?
            PolyLineRouting : OrthogonalRouting);
    router.setRoutingParameter(shapeBufferDistance, 20);
    Rectangle ra(Point(0, 0), Point(100, 40));
    Rectangle rb(Point(60, 200), Point(100, 240));
    ShapeRef *a = new ShapeRef(&router, ra);
    ShapeRef *b = new ShapeRef(&router, rb);
    ShapeConnectionPin *farPin = new ShapeConnectionPin(a, 1,
            0.2, ATTACH_POS_BOTTOM, true, 0.0, ConnDirDown);
    ShapeConnectionPin *nearPin = new ShapeConnectionPin(a, 1,
            0.8, ATTACH_POS_BOTTOM, true, 0.0, ConnDirDown);
    new ShapeConnectionPin(b, 2, ATTACH_POS_CENTRE, ATTACH_POS_TOP, true,
            0.0, ConnDirUp);
    (param.nearPinExpensive ? nearPin : farPin)->setConnectionCost(1000);
    ConnEnd pinsEnd(a, 1);
    ConnEnd otherEnd(b, 2);
    ConnRef *conn = param.pinsAtSource ?
            new ConnRef(&router, pinsEnd, otherEnd) :
            new ConnRef(&router, otherEnd, pinsEnd);
    conn->setRoutingType(param.connType);
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/PinConnectionCost_RouteUsesTheCheaperPin_" + param.name);

    const Polygon& route = conn->displayRoute();
    ASSERT_GE(route.size(), 2u);
    const Point& atPins = param.pinsAtSource ?
            route.at(0) : route.at(route.size() - 1);
    const Point cheaper = (param.nearPinExpensive ? farPin : nearPin)
            ->position();
    EXPECT_TRUE(atPins.equals(cheaper))
            << "route " << routeToString(route) << " should use the pin at "
            << pointToString(cheaper);
}

INSTANTIATE_TEST_SUITE_P(FarPinExpensive, PinConnectionCost,
        ::testing::Values(
            PinCostCase{"FarPinExpensiveOrthogonalFromPins", ConnType_Orthogonal, true, false},
            PinCostCase{"FarPinExpensiveOrthogonalToPins", ConnType_Orthogonal, false, false},
            PinCostCase{"FarPinExpensivePolyLineFromPins", ConnType_PolyLine, true, false},
            PinCostCase{"FarPinExpensivePolyLineToPins", ConnType_PolyLine, false, false}),
        caseName);

INSTANTIATE_TEST_SUITE_P(NearPinExpensive, PinConnectionCost,
        ::testing::Values(
            PinCostCase{"NearPinExpensiveOrthogonalFromPins", ConnType_Orthogonal, true, true},
            PinCostCase{"NearPinExpensivePolyLineFromPins", ConnType_PolyLine, true, true}),
        caseName);

// Disabled until the connection cost decides the pin at the destination.
INSTANTIATE_TEST_SUITE_P(DISABLED_NearPinExpensive, PinConnectionCost,
        ::testing::Values(
            PinCostCase{"NearPinExpensiveOrthogonalToPins", ConnType_Orthogonal, false, true},
            PinCostCase{"NearPinExpensivePolyLineToPins", ConnType_PolyLine, false, true}),
        caseName);
