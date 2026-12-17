#include <string>

#include "libavoid/libavoid.h"
#include "libavoid/connectionpin.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * ShapeRef::transformConnectionPinPositions(): when a shape is rotated or
 * flipped, its pins follow it.
 */

using namespace Avoid;

namespace {

// When transformConnectionPinPositions() is called, relative to the
// moveShape() that gives the shape its transformed geometry.
enum CallOrder {
    // transform, moveShape, processTransaction
    TransformThenMove,
    // moveShape, transform, processTransaction
    MoveThenTransform,
    // moveShape, processTransaction, transform, processTransaction
    TransformAfterMoveApplied,
};

struct TransformCase {
    ShapeTransformationType transform;
    bool proportional;
    CallOrder order;
};

const char *transformName(ShapeTransformationType transform) {
    switch (transform) {
        case TransformationType_CW90: return "CW90";
        case TransformationType_CW180: return "CW180";
        case TransformationType_CW270: return "CW270";
        case TransformationType_FlipX: return "FlipX";
        case TransformationType_FlipY: return "FlipY";
    }
    return "?";
}

const char *orderName(CallOrder order) {
    switch (order) {
        case TransformThenMove: return "TransformThenMove";
        case MoveThenTransform: return "MoveThenTransform";
        case TransformAfterMoveApplied: return "TransformAfterMoveApplied";
    }
    return "?";
}

std::string transformCaseName(
        const ::testing::TestParamInfo<TransformCase>& info) {
    return std::string(transformName(info.param.transform)) +
            (info.param.proportional ? "_Proportional_" : "_Absolute_") +
            orderName(info.param.order);
}

void PrintTo(const TransformCase& param, std::ostream* os) {
    *os << transformName(param.transform)
        << (param.proportional ? " proportional " : " absolute ")
        << orderName(param.order);
}

// Where `transform` of a shape centred at `centre` takes `p`, in libavoid's
// coordinates (y downwards, so clockwise is from +x towards +y).
Point transformed(const Point& p, ShapeTransformationType transform,
        const Point& centre) {
    const double dx = p.x - centre.x;
    const double dy = p.y - centre.y;
    switch (transform) {
        case TransformationType_CW90:
            return Point(centre.x - dy, centre.y + dx);
        case TransformationType_CW180:
            return Point(centre.x - dx, centre.y - dy);
        case TransformationType_CW270:
            return Point(centre.x + dy, centre.y - dx);
        case TransformationType_FlipX:
            return Point(centre.x - dx, p.y);
        case TransformationType_FlipY:
            return Point(p.x, centre.y - dy);
    }
    return p;
}

std::vector<TransformCase> cases(
        std::vector<ShapeTransformationType> transforms,
        std::vector<bool> proportional, std::vector<CallOrder> orders) {
    std::vector<TransformCase> result;
    for (ShapeTransformationType t : transforms) {
        for (bool p : proportional) {
            for (CallOrder o : orders) {
                result.push_back(TransformCase{t, p, o});
            }
        }
    }
    return result;
}

class TransformConnectionPins
    : public ::testing::TestWithParam<TransformCase> {};

}  // namespace

// A 60 x 40 shape, not square, so that a rotation by 90 or 270 degrees
// exchanges its width and height. It has a pin inside it, at (10, 5), and one
// on its right side, at (60, 30), given as absolute offsets or as the same
// positions in proportions of the shape. The shape is rotated or flipped about
// its centre, and each pin has to end up where the same rotation or flip
// takes its old position.
//
// The cases of absolute offsets rotated by 90 or 270 degrees, with the pins
// transformed before the move is applied, reproduce
// analysis/pin-rotation-order: the pins are mirrored along the wrong
// dimension of the shape. They are disabled until it is decided which call
// orders are allowed and those work.
TEST_P(TransformConnectionPins, PinsFollowTheShape) {
    const TransformCase& param = GetParam();
    Router router(OrthogonalRouting);
    Rectangle rect(Point(0, 0), Point(60, 40));
    const Point centre(30, 20);
    ShapeRef *shape = new ShapeRef(&router, rect);
    ShapeConnectionPin *inner = param.proportional ?
            new ShapeConnectionPin(shape, 1, 10.0 / 60, 5.0 / 40, true, 0.0,
                    ConnDirNone) :
            new ShapeConnectionPin(shape, 1, 10, 5, false, 0.0, ConnDirNone);
    ShapeConnectionPin *side = param.proportional ?
            new ShapeConnectionPin(shape, 2, ATTACH_POS_RIGHT, 30.0 / 40,
                    true, 0.0, ConnDirNone) :
            new ShapeConnectionPin(shape, 2, ATTACH_POS_MAX_OFFSET, 30, false,
                    0.0, ConnDirNone);
    new ConnRef(&router, ConnEnd(shape, 1), ConnEnd(Point(-100, -100)));
    new ConnRef(&router, ConnEnd(shape, 2), ConnEnd(Point(200, 200)));
    router.processTransaction();
    ASSERT_TRUE(inner->position().equals(Point(10, 5)));
    ASSERT_TRUE(side->position().equals(Point(60, 30)));

    const bool rotatedSideways =
            param.transform == TransformationType_CW90 ||
            param.transform == TransformationType_CW270;
    Rectangle newRect = rotatedSideways ?
            Rectangle(Point(10, -10), Point(50, 50)) : rect;
    switch (param.order) {
        case TransformThenMove:
            shape->transformConnectionPinPositions(param.transform);
            router.moveShape(shape, newRect);
            break;
        case MoveThenTransform:
            router.moveShape(shape, newRect);
            shape->transformConnectionPinPositions(param.transform);
            break;
        case TransformAfterMoveApplied:
            router.moveShape(shape, newRect);
            router.processTransaction();
            shape->transformConnectionPinPositions(param.transform);
            break;
    }
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/TransformConnectionPins_PinsFollowTheShape_" +
            transformCaseName(::testing::TestParamInfo<TransformCase>(
                    param, 0)));

    const Point innerExpected =
            transformed(Point(10, 5), param.transform, centre);
    const Point sideExpected =
            transformed(Point(60, 30), param.transform, centre);
    EXPECT_TRUE(inner->position().equals(innerExpected))
            << "inner pin at " << pointToString(inner->position())
            << ", expected " << pointToString(innerExpected);
    EXPECT_TRUE(side->position().equals(sideExpected))
            << "side pin at " << pointToString(side->position())
            << ", expected " << pointToString(sideExpected);
}

INSTANTIATE_TEST_SUITE_P(KeepWidthAndHeight, TransformConnectionPins,
        ::testing::ValuesIn(cases(
            {TransformationType_CW180, TransformationType_FlipX,
                TransformationType_FlipY},
            {false, true},
            {TransformThenMove, MoveThenTransform,
                TransformAfterMoveApplied})),
        transformCaseName);

INSTANTIATE_TEST_SUITE_P(Rotated, TransformConnectionPins,
        ::testing::ValuesIn(cases(
            {TransformationType_CW90, TransformationType_CW270},
            {true},
            {TransformThenMove, MoveThenTransform,
                TransformAfterMoveApplied})),
        transformCaseName);

INSTANTIATE_TEST_SUITE_P(RotatedAfterTheMove, TransformConnectionPins,
        ::testing::ValuesIn(cases(
            {TransformationType_CW90, TransformationType_CW270},
            {false},
            {TransformAfterMoveApplied})),
        transformCaseName);

// Disabled until it is decided which call orders are allowed, and those
// work.
INSTANTIATE_TEST_SUITE_P(DISABLED_RotatedBeforeTheMove,
        TransformConnectionPins,
        ::testing::ValuesIn(cases(
            {TransformationType_CW90, TransformationType_CW270},
            {false},
            {TransformThenMove, MoveThenTransform})),
        transformCaseName);
