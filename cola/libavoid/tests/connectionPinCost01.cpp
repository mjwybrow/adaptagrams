/*
 * vim: ts=4 sw=4 et tw=0 wm=0
 *
 * ShapeConnectionPin::setConnectionCost() has to influence which pin the
 * router chooses for a connector end, not just be stored.  It did not: the
 * A* search discarded the cost of the step from the cost target to the pin
 * and the cost of the step from the pin to its dummy helper vertex, so the
 * geometrically closest pin always won (issue #86).
 *
 * The scene is the one from that issue: a source pin at the centre bottom of
 * one shape, and two pins with the same class id on the top edge of the
 * destination, at relative x 0.5 and 0.3.  Routing twice with the costs
 * swapped shows whether the cost is being used at all.
 */
#include "libavoid/libavoid.h"

#include <cmath>
#include <cstdio>

using namespace Avoid;

namespace
{

// Relative x of the two destination pins, and the absolute position of the
// destination shape, so the expected arrival x can be computed.
const double kCentrePinRelX = 0.5;
const double kLeftPinRelX = 0.3;
const double kDstX = 1698.0;
const double kDstWidth = 124.0;

// Routes the scene with the given costs and returns the x coordinate where the
// route arrives at the destination shape.
double routeEndX(const double centrePinCost, const double leftPinCost)
{
    Router router(OrthogonalRouting);
    router.setRoutingParameter((RoutingParameter)shapeBufferDistance, 20.0);

    Rectangle srcBounds(Point(1160, 250), Point(1480, 310));
    ShapeRef *srcShape = new ShapeRef(&router, srcBounds);

    Rectangle dstBounds(Point(kDstX, 390), Point(kDstX + kDstWidth, 450));
    ShapeRef *dstShape = new ShapeRef(&router, dstBounds);

    // Source output pin at centre-bottom.
    const unsigned int outPinClass = 1;
    ShapeConnectionPin *outPin = new ShapeConnectionPin(
            srcShape, outPinClass, 0.5, 1.0, true, 0.0, ConnDirDown);
    outPin->setConnectionCost(0.0);

    // Destination input pins, same class id, so either may be chosen.
    const unsigned int inPinClass = 2;
    ShapeConnectionPin *centrePin = new ShapeConnectionPin(
            dstShape, inPinClass, kCentrePinRelX, 0.0, true, 0.0, ConnDirUp);
    centrePin->setConnectionCost(centrePinCost);

    ShapeConnectionPin *leftPin = new ShapeConnectionPin(
            dstShape, inPinClass, kLeftPinRelX, 0.0, true, 0.0, ConnDirUp);
    leftPin->setConnectionCost(leftPinCost);

    ConnEnd srcEnd(srcShape, outPinClass);
    ConnEnd dstEnd(dstShape, inPinClass);
    ConnRef *conn = new ConnRef(&router, srcEnd, dstEnd);
    conn->setRoutingType(ConnType_Orthogonal);

    router.processTransaction();

    const PolyLine &route = conn->displayRoute();
    const double endX = route.ps[route.size() - 1].x;

    printf("  costs (centre %.0f, left %.0f) -> arrives at x = %g\n",
            centrePinCost, leftPinCost, endX);
    return endX;
}

bool nearBy(const double value, const double expected)
{
    return fabs(value - expected) < 0.5;
}

} // namespace

int main(void)
{
    const double centrePinX = kDstX + kCentrePinRelX * kDstWidth;
    const double leftPinX = kDstX + kLeftPinRelX * kDstWidth;

    printf("connectionPinCost01: destination pins at x = %g (cost 0) and "
            "x = %g\n", centrePinX, leftPinX);

    int problems = 0;

    // Expensive left pin: the route must take the free centre pin.
    const double toCentre = routeEndX(0.0, 10000.0);
    if (!nearBy(toCentre, centrePinX))
    {
        fprintf(stderr, "expected the route to reach the free centre pin at "
                "x = %g, but it arrived at x = %g\n", centrePinX, toCentre);
        ++problems;
    }

    // Costs swapped: the route must now take the free left pin.
    const double toLeft = routeEndX(10000.0, 0.0);
    if (!nearBy(toLeft, leftPinX))
    {
        fprintf(stderr, "expected the route to reach the free left pin at "
                "x = %g, but it arrived at x = %g\n", leftPinX, toLeft);
        ++problems;
    }

    if (problems == 0)
    {
        printf("connectionPinCost01: the connection cost decides which pin "
                "the route uses\n");
        return 0;
    }

    fprintf(stderr, "connectionPinCost01: connection cost was ignored in %d "
            "of 2 cases\n", problems);
    return 1;
}
