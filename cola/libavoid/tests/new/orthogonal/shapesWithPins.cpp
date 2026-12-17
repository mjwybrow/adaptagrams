#include <string>
#include <vector>

#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * Connection pins on a shape that a connector passes, but doesn't use: the
 * connector must route around the shape as it does when the shape has no
 * pins.
 */

using namespace Avoid;

namespace {

struct PinSides
{
    std::string name;
    std::vector<ConnDirFlags> sides;
    // Pins visible in every direction instead of only away from their side.
    bool visibleEverywhere;
};

void PrintTo(const PinSides& p, std::ostream *os)
{
    *os << p.name;
}

// The proportional position of a pin in the middle of `side`.
Point pinPosition(ConnDirFlags side)
{
    switch (side)
    {
        case ConnDirUp: return Point(0.5, 0.0);
        case ConnDirDown: return Point(0.5, 1.0);
        case ConnDirLeft: return Point(0.0, 0.5);
        default: return Point(1.0, 0.5);
    }
}

}  // namespace

// One shape, (200, 60) to (260, 140), between the two free ends of an
// orthogonal connector, (0, 100) and (500, 100), with pins of class 1 in the
// middle of some of its sides. No connector uses the pins. The route must be
// valid, orthogonal, and not cross the shape.
class ShapeWithPins : public ::testing::TestWithParam<PinSides> {
};

TEST_P(ShapeWithPins, ConnectorRoutesAroundIt) {
    const PinSides& p = GetParam();
    Router router(OrthogonalRouting);
    Rectangle rect(Point(200, 60), Point(260, 140));
    ShapeRef *shape = new ShapeRef(&router, rect);
    for (ConnDirFlags side : p.sides)
    {
        Point at = pinPosition(side);
        new ShapeConnectionPin(shape, 1, at.x, at.y, true, 0.0,
                p.visibleEverywhere ? ConnDirAll : side);
    }
    ConnRef *conn = new ConnRef(&router, ConnEnd(Point(0, 100)),
            ConnEnd(Point(500, 100)));
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/ShapeWithPins_ConnectorRoutesAroundIt_" + p.name);

    const PolyLine& route = conn->displayRoute();
    EXPECT_TRUE(conn->hasValidRoute()) << routeToString(route);
    EXPECT_TRUE(isOrthogonalRoute(route)) << routeToString(route);
    EXPECT_FALSE(conn->hasCrossingObstacles()) << routeToString(route);
}

static std::string pinSidesName(const ::testing::TestParamInfo<PinSides>& info)
{
    return info.param.name;
}

INSTANTIATE_TEST_SUITE_P(Pins, ShapeWithPins,
        ::testing::Values(
            PinSides{ "None", {}, false },
            PinSides{ "Top", { ConnDirUp }, false },
            PinSides{ "Bottom", { ConnDirDown }, false },
            PinSides{ "LeftAndRight", { ConnDirLeft, ConnDirRight }, false },
            PinSides{ "TopAndLeft", { ConnDirUp, ConnDirLeft }, false }),
        pinSidesName);

// Pins on two opposite sides across the connector's way, top and bottom.
// Reproduces https://github.com/Aksem/adaptagrams/issues/80: A* finds no path,
// and the route is the straight line (0, 100) (500, 100) through the shape.
// Disabled until it is fixed.
INSTANTIATE_TEST_SUITE_P(DISABLED_PinsAboveAndBelow, ShapeWithPins,
        ::testing::Values(
            PinSides{ "TopAndBottom", { ConnDirUp, ConnDirDown }, false },
            PinSides{ "TopAndBottomVisibleEverywhere",
                    { ConnDirUp, ConnDirDown }, true },
            PinSides{ "AllSides",
                    { ConnDirUp, ConnDirDown, ConnDirLeft, ConnDirRight },
                    false }),
        pinSidesName);
