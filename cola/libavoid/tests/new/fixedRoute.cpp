#include <string>

#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * Fixed routes (ConnRef::setFixedRoute(), setFixedExistingRoute()): libavoid
 * keeps the route it was given, and routes the other connectors around it.
 */

using namespace Avoid;

namespace {

struct FixedRouteCase {
    std::string name;
    ConnType connType;
    // The route is given with setFixedExistingRoute() after a first
    // transaction routed it; otherwise with setFixedRoute().
    bool existingRoute;
    double crossingPenalty;
};

std::string fixedRouteCaseName(
        const ::testing::TestParamInfo<FixedRouteCase>& info) {
    return info.param.name;
}

void PrintTo(const FixedRouteCase& param, std::ostream* os) {
    *os << param.name;
}

class FixedRouteCrossed : public ::testing::TestWithParam<FixedRouteCase> {};

}  // namespace

// A fixed vertical route from (-60, 5) to (-60, 300), and a connector from
// (0, 25), on the left side of shape (0, 0)-(100, 100), to (-250, 25), across
// the fixed route. Taking the fixed route around the connector's end, along
// the side of the shape, would cost less than a crossing penalty of 200.
// Whatever the penalty, the fixed route stays as it was given, and the other
// connector is routed.
//
// The orthogonal cases with a crossing penalty reproduce
// analysis/fixed-route-crossing-penalty, for both ways of fixing the route:
// the fixed route is replaced by (-60, 5) (0, 5) (0, 300) (-60, 300). They are
// disabled until it is fixed. The polyline router keeps the route in this
// scene.
TEST_P(FixedRouteCrossed, KeepsItsRoute) {
    const FixedRouteCase& param = GetParam();
    Router router(param.connType == ConnType_PolyLine ?
            PolyLineRouting : OrthogonalRouting);
    router.setRoutingParameter(crossingPenalty, param.crossingPenalty);
    Rectangle rect(Point(0, 0), Point(100, 100));
    new ShapeRef(&router, rect);
    PolyLine given(2);
    given.ps[0] = Point(-60, 5);
    given.ps[1] = Point(-60, 300);
    ConnRef *fixed = new ConnRef(&router, ConnEnd(given.ps[0]),
            ConnEnd(given.ps[1]));
    fixed->setRoutingType(param.connType);
    if (param.existingRoute) {
        router.processTransaction();
        ASSERT_TRUE(routesEqual(fixed->displayRoute(), given))
                << routeToString(fixed->displayRoute());
        fixed->setFixedExistingRoute();
    } else {
        fixed->setFixedRoute(given);
    }
    ConnRef *crossing = new ConnRef(&router, ConnEnd(Point(0, 25)),
            ConnEnd(Point(-250, 25)));
    crossing->setRoutingType(param.connType);
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/FixedRouteCrossed_KeepsItsRoute_" + param.name);

    EXPECT_TRUE(fixed->hasFixedRoute());
    EXPECT_TRUE(routesEqual(fixed->displayRoute(), given))
            << routeToString(fixed->displayRoute());
    EXPECT_TRUE(crossing->hasValidRoute())
            << routeToString(crossing->displayRoute());
}

INSTANTIATE_TEST_SUITE_P(NoPenalty, FixedRouteCrossed,
        ::testing::Values(
            FixedRouteCase{"Orthogonal", ConnType_Orthogonal, false, 0},
            FixedRouteCase{"OrthogonalExisting", ConnType_Orthogonal, true, 0},
            FixedRouteCase{"PolyLine", ConnType_PolyLine, false, 0},
            FixedRouteCase{"PolyLineExisting", ConnType_PolyLine, true, 0}),
        fixedRouteCaseName);

INSTANTIATE_TEST_SUITE_P(CrossingPenalty, FixedRouteCrossed,
        ::testing::Values(
            FixedRouteCase{"PolyLineCrossingPenalty", ConnType_PolyLine, false, 200},
            FixedRouteCase{"PolyLineExistingCrossingPenalty", ConnType_PolyLine, true, 200}),
        fixedRouteCaseName);

// Disabled until crossing penalties leave fixed routes alone.
INSTANTIATE_TEST_SUITE_P(DISABLED_CrossingPenalty, FixedRouteCrossed,
        ::testing::Values(
            FixedRouteCase{"OrthogonalCrossingPenalty", ConnType_Orthogonal, false, 200},
            FixedRouteCase{"OrthogonalExistingCrossingPenalty", ConnType_Orthogonal, true,
                200}),
        fixedRouteCaseName);
