#include <ostream>
#include <string>

#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"

using namespace Avoid;

// ---- Moving a shape onto the rectangle it already has ---------------------
//
// Moving a shape onto the rectangle it already has, or away and back over two
// transactions, leaves the scene as it was, so the routes must be the ones a
// new router gives for the same scene.
//
// The scene: shape A above and left of shape B, and one connector between a
// pin on A's bottom edge and a pin on B's top edge (visible upwards). A is the
// shape that moves. The cases vary the routing type, where A's pin is and
// which directions it is visible in, whether the pins are exclusive, which
// end of the connector A is at, and how A moves. The shape buffer distance
// matters: without it, both routers find the same route in every case.

namespace {

struct MoveCase {
    const char *name;
    RouterFlag routingType;
    // A's pin: its relative y (1 on the bottom edge, 0.5 at the centre) and
    // its visibility directions.
    double pinRelY;
    ConnDirFlags pinDirs;
    bool exclusivePins;
    // Whether A is the connector's source or its destination.
    bool movedShapeIsSource;
    // Onto its own rectangle in one transaction, or away and back in two.
    bool awayAndBack;
};

// gtest prints a parameter that fails; print its name, not its bytes.
void PrintTo(const MoveCase& c, std::ostream *os) {
    *os << c.name;
}

class MoveShapeOntoItself : public ::testing::TestWithParam<MoveCase> {
protected:
    struct Scene {
        ShapeRef *a;
        ConnRef *conn;
    };

    const Rectangle rectA = Rectangle(Point(300, 2), Point(371, 33));
    const Rectangle rectB = Rectangle(Point(463, 474), Point(546, 551));

    Scene buildScene(Router& router) {
        const MoveCase& c = GetParam();
        router.setRoutingParameter(segmentPenalty, 50);
        router.setRoutingParameter(shapeBufferDistance, 4);
        Rectangle ra = rectA;
        Rectangle rb = rectB;
        ShapeRef *a = new ShapeRef(&router, ra);
        ShapeRef *b = new ShapeRef(&router, rb);
        ShapeConnectionPin *pinA = new ShapeConnectionPin(a, 1, 0.5,
                c.pinRelY, true, 0.0, c.pinDirs);
        pinA->setExclusive(c.exclusivePins);
        ShapeConnectionPin *pinB = new ShapeConnectionPin(b, 2, 0.3, 0.0,
                true, 0.0, ConnDirUp);
        pinB->setExclusive(c.exclusivePins);
        ConnRef *conn = c.movedShapeIsSource ?
                new ConnRef(&router, ConnEnd(a, 1), ConnEnd(b, 2)) :
                new ConnRef(&router, ConnEnd(b, 2), ConnEnd(a, 1));
        conn->setRoutingType(c.routingType == OrthogonalRouting ?
                ConnType_Orthogonal : ConnType_PolyLine);
        return Scene{a, conn};
    }

    std::string svgName(int step) {
        return std::string(IMAGE_OUTPUT_PATH "output/MoveShapeOntoItself_"
                "SameRoutesAsANewRouter_") + GetParam().name + "-" +
                std::to_string(step);
    }
};

TEST_P(MoveShapeOntoItself, SameRoutesAsANewRouter) {
    const MoveCase& c = GetParam();

    Router fresh(c.routingType);
    Scene freshScene = buildScene(fresh);
    fresh.processTransaction();
    fresh.outputDiagramSVG(svgName(1));

    Router moved(c.routingType);
    Scene movedScene = buildScene(moved);
    moved.processTransaction();
    Rectangle ownRect = rectA;
    if (c.awayAndBack) {
        moved.moveShape(movedScene.a, 0, 700);
        moved.processTransaction();
    }
    moved.moveShape(movedScene.a, ownRect);
    moved.processTransaction();
    moved.outputDiagramSVG(svgName(2));

    const Polygon& expected = freshScene.conn->displayRoute();
    const Polygon& actual = movedScene.conn->displayRoute();
    EXPECT_TRUE(routesEqual(actual, expected))
            << "new router: " << routeToString(expected)
            << "\nafter the move: " << routeToString(actual);
}

std::string moveCaseName(const ::testing::TestParamInfo<MoveCase>& info) {
    return info.param.name;
}

INSTANTIATE_TEST_SUITE_P(Passing, MoveShapeOntoItself,
        ::testing::Values(
            MoveCase{"OrthogonalPinVisibleDownOnly", OrthogonalRouting,
                    1.0, ConnDirDown, false, true, false},
            MoveCase{"OrthogonalPinVisibleDownOnlyAwayAndBack",
                    OrthogonalRouting, 1.0, ConnDirDown, false, true, true},
            MoveCase{"OrthogonalCentrePin", OrthogonalRouting,
                    0.5, ConnDirAll, false, true, false},
            MoveCase{"PolyLinePinVisibleInAllDirections", PolyLineRouting,
                    1.0, ConnDirAll, false, true, false},
            MoveCase{"PolyLinePinVisibleInAllDirectionsAwayAndBack",
                    PolyLineRouting, 1.0, ConnDirAll, false, true, true},
            // The same pin as in the disabled cases below, at the
            // connector's destination.
            MoveCase{"OrthogonalPinVisibleInAllDirectionsAtDestination",
                    OrthogonalRouting, 1.0, ConnDirAll, false, false, false}),
        moveCaseName);

// An orthogonal connector whose source is a pin on the moved shape's side,
// visible in all directions.
//
// Reproduces analysis/stale-pin-after-move: after the move, the route has
// one bend fewer and runs along A's bottom edge, inside its buffer. Disabled
// until it is fixed.
INSTANTIATE_TEST_SUITE_P(DISABLED_StalePin, MoveShapeOntoItself,
        ::testing::Values(
            MoveCase{"OrthogonalPinVisibleInAllDirections", OrthogonalRouting,
                    1.0, ConnDirAll, false, true, false},
            MoveCase{"OrthogonalPinVisibleInAllDirectionsAwayAndBack",
                    OrthogonalRouting, 1.0, ConnDirAll, false, true, true},
            MoveCase{"OrthogonalExclusivePinVisibleInAllDirections",
                    OrthogonalRouting, 1.0, ConnDirAll, true, true, false}),
        moveCaseName);

// The same requirement for a polyline connector from a free point to a pin
// class with two pins: one at the shape's centre, visible in all directions,
// and one on its bottom edge, visible downwards. The shape has a pin of
// another class at its centre too, which no connector uses. A new router
// takes the bottom pin, the nearer one; after the move the connector must
// take it too.
// The centre pin sits where a new router places the connector's end, so a
// fix of analysis/stale-pin-after-move that places the end there after a move
// must still pick the bottom pin.
TEST(MoveShapeOntoItselfPinClass, PolyLineKeepsTheNearerPin) {
    Rectangle rect(Point(480, 326), Point(534, 382));
    Polygon routes[2];
    for (int moved = 0; moved < 2; ++moved) {
        Router router(PolyLineRouting);
        router.setRoutingParameter(segmentPenalty, 50);
        router.setRoutingParameter(shapeBufferDistance, 4);
        Rectangle shapeRect = rect;
        ShapeRef *shape = new ShapeRef(&router, shapeRect);
        new ShapeConnectionPin(shape, 1, 0.5, 0.5, true, 0.0, ConnDirAll);
        new ShapeConnectionPin(shape, 1, 0.1, 1.0, true, 0.0, ConnDirDown);
        new ShapeConnectionPin(shape, 2, 0.5, 0.5, true, 0.0, ConnDirAll);
        ConnRef *conn = new ConnRef(&router, ConnEnd(Point(234, 455)),
                ConnEnd(shape, 1));
        conn->setRoutingType(ConnType_PolyLine);
        router.processTransaction();
        if (moved) {
            Rectangle ownRect = rect;
            router.moveShape(shape, ownRect);
            router.processTransaction();
        }
        router.outputDiagramSVG(IMAGE_OUTPUT_PATH "output/"
                "MoveShapeOntoItselfPinClass_PolyLineKeepsTheNearerPin-" +
                std::to_string(moved + 1));
        routes[moved] = conn->displayRoute();
    }
    EXPECT_TRUE(routesEqual(routes[1], routes[0]))
            << "new router: " << routeToString(routes[0])
            << "\nafter the move: " << routeToString(routes[1]);
}

}  // namespace
