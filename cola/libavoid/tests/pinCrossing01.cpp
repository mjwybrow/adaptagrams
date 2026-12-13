/*
 * vim: ts=4 sw=4 et tw=0 wm=0
 *
 * crossingPenalty has to be able to decide which connection pin a route uses,
 * not only which path it takes between fixed pins (issue #70).
 *
 * It does, because improveCrossings() frees the pin assignments of the
 * connectors it reroutes (Router::improveCrossings(), pass 0) and re-runs the
 * A* search with the crossing penalty enabled (pass 1), so the pin is chosen
 * again with the crossings of the current routing in view.
 *
 * The catch is scale.  In the cost model the length of a segment costs one per
 * unit, a bend costs segmentPenalty (10 by default) and a crossing costs
 * crossingPenalty.  In the scene below leaving through pinA is a straight
 * 250-unit route that crosses the other connector once, while leaving through
 * pinB is 300 units and one bend (310): the cheaper pin only changes once
 * crossingPenalty exceeds that 60-unit difference.  Measured here, the switch
 * happens between 50 and 100, and crossingPenalty defaults to 0, which is why
 * the penalty looks like it is being ignored unless it is set high enough.
 *
 * The test locks in that behaviour: no penalty must keep the cheap pin, and a
 * penalty above the detour cost must move the route to the other pin and
 * remove the crossing.
 */
#include "libavoid/libavoid.h"

#include <cmath>
#include <cstdio>

using namespace Avoid;

namespace
{

const double kPinAY = 25.0;
const double kPinBY = 75.0;
const double kEps = 0.5;

// Penalty that comfortably exceeds the 60-unit cost of the detour through
// pinB, and one that cannot.
const double kPenaltyBelowThreshold = 0.0;
const double kPenaltyAboveThreshold = 100.0;

Polygon rectOf(const double x, const double y, const double w, const double h)
{
    Polygon p(4);
    p.ps[0] = Point(x, y);
    p.ps[1] = Point(x + w, y);
    p.ps[2] = Point(x + w, y + h);
    p.ps[3] = Point(x, y + h);
    return p;
}

// Counts axis-aligned segment intersections between the two routes.
int countCrossings(const PolyLine &a, const PolyLine &b)
{
    int count = 0;
    for (size_t i = 1; i < a.size(); ++i)
    {
        const Point &a0 = a.ps[i - 1];
        const Point &a1 = a.ps[i];
        for (size_t j = 1; j < b.size(); ++j)
        {
            const Point &b0 = b.ps[j - 1];
            const Point &b1 = b.ps[j];

            if ((fabs(a0.y - a1.y) < 0.001) && (fabs(b0.x - b1.x) < 0.001))
            {
                const double x = b0.x;
                const double y = a0.y;
                if ((x > fmin(a0.x, a1.x)) && (x < fmax(a0.x, a1.x)) &&
                        (y > fmin(b0.y, b1.y)) && (y < fmax(b0.y, b1.y)))
                {
                    ++count;
                }
            }
            if ((fabs(a0.x - a1.x) < 0.001) && (fabs(b0.y - b1.y) < 0.001))
            {
                const double x = a0.x;
                const double y = b0.y;
                if ((x > fmin(b0.x, b1.x)) && (x < fmax(b0.x, b1.x)) &&
                        (y > fmin(a0.y, a1.y)) && (y < fmax(a0.y, a1.y)))
                {
                    ++count;
                }
            }
        }
    }
    return count;
}

struct Sample
{
    double startY;
    int crossings;
};

// One shape with two pins of class 1 on its left edge, a connector out of those
// pins, and a second connector that crosses the route out of pinA only.  The
// ledge gives the router a vertex at y = 75, without which pinB cannot be
// reached at all and no penalty could ever move the route there.
Sample route(const double crossingPenaltyValue)
{
    Router router(OrthogonalRouting);
    router.setRoutingParameter(idealNudgingDistance, 12);
    router.setRoutingParameter(crossingPenalty, crossingPenaltyValue);
    router.setRoutingPenalty((PenaltyType)0, 20);

    Polygon mainPoly = rectOf(0, 0, 100, 100);
    ShapeRef *mainShape = new ShapeRef(&router, mainPoly, 1);
    ShapeConnectionPin *pinA = new ShapeConnectionPin(mainShape, 1, 0.0, 0.25,
            true, 0.0, ConnDirLeft);
    ShapeConnectionPin *pinB = new ShapeConnectionPin(mainShape, 1, 0.0, 0.75,
            true, 0.0, ConnDirLeft);
    pinA->setExclusive(false);
    pinB->setExclusive(false);

    Polygon ledgePoly = rectOf(-140, kPinBY, 40, 10);
    new ShapeRef(&router, ledgePoly, 2);

    ConnRef *out = new ConnRef(&router, 1);
    out->setSourceEndpoint(ConnEnd(mainShape, 1));
    out->setDestEndpoint(ConnEnd(Point(-250, kPinAY)));

    ConnRef *blocker = new ConnRef(&router, 2);
    blocker->setSourceEndpoint(ConnEnd(Point(-60, 10)));
    blocker->setDestEndpoint(ConnEnd(Point(-60, 40)));

    router.processTransaction();

    Sample s;
    const PolyLine &route1 = out->displayRoute();
    s.startY = route1.ps[0].y;
    s.crossings = countCrossings(route1, blocker->displayRoute());
    return s;
}

} // namespace

int main(void)
{
    int problems = 0;

    const Sample low = route(kPenaltyBelowThreshold);
    printf("crossingPenalty=%g -> start y=%.1f, crossings=%d\n",
            kPenaltyBelowThreshold, low.startY, low.crossings);
    if (fabs(low.startY - kPinAY) > kEps)
    {
        fprintf(stderr, "expected the cheap pin (y=%.1f) with no crossing "
                "penalty, route started at y=%.1f\n", kPinAY, low.startY);
        ++problems;
    }
    if (low.crossings != 1)
    {
        fprintf(stderr, "expected one crossing with no crossing penalty, "
                "counted %d\n", low.crossings);
        ++problems;
    }

    const Sample high = route(kPenaltyAboveThreshold);
    printf("crossingPenalty=%g -> start y=%.1f, crossings=%d\n",
            kPenaltyAboveThreshold, high.startY, high.crossings);
    if (fabs(high.startY - kPinBY) > kEps)
    {
        fprintf(stderr, "expected crossingPenalty %g to move the route to the "
                "pin that avoids the crossing (y=%.1f), route started at "
                "y=%.1f\n", kPenaltyAboveThreshold, kPinBY, high.startY);
        ++problems;
    }
    if (high.crossings != 0)
    {
        fprintf(stderr, "expected no crossing after the reroute, counted %d\n",
                high.crossings);
        ++problems;
    }

    if (problems == 0)
    {
        printf("pinCrossing01: crossingPenalty decides which pin the route "
                "uses\n");
        return 0;
    }

    fprintf(stderr, "pinCrossing01: %d check(s) failed\n", problems);
    return 1;
}
