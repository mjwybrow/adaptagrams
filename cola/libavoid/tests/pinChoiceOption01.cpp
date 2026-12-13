/*

 * vim: ts=4 sw=4 et tw=0 wm=0
 *
 * choosePinsByCrossingCount trades length for crossings when picking a
 * connection pin, which crossingPenalty alone cannot do: routing weighs a
 * crossing against the detour it would take, so a modest penalty keeps the
 * shorter but crossing route (see pinCrossing01.cpp for that threshold).
 *
 * In the scene below a connector leaves a shape through one of two equal cost
 * pins.  Leaving through the upper pin is a straight 250-unit route that
 * crosses a fixed route; leaving through the lower pin is 300 units and one
 * bend, and crosses nothing.  The fixed route is a fixed route on purpose: the
 * crossing falls in the middle of a segment, which is the case that the
 * crossing detection used by improveCrossings() does not always see, so the
 * option has to count crossings itself.
 *
 * The test locks in four things:
 *
 *   - with the option off the pin choice is unchanged, so the default routing
 *     stays as it was, and a small crossingPenalty still keeps the cheap pin;
 *   - with the option on the longer, crossing-free pin is used, whether or not
 *     a crossingPenalty is set at all;
 *   - a pin with a different connection cost is never swapped, since that cost
 *     is the user saying which pin they want.
 */
#include "libavoid/libavoid.h"

#include <cmath>
#include <cstdio>

using namespace Avoid;

namespace
{

const double kPinAY = 25.0;
const double kPinBY = 75.0;
const double kSmallPenalty = 24.0;
const double kEps = 0.5;

Polygon rectOf(const double x, const double y, const double w, const double h)
{
    Polygon p(4);
    p.ps[0] = Point(x, y);
    p.ps[1] = Point(x + w, y);
    p.ps[2] = Point(x + w, y + h);
    p.ps[3] = Point(x, y + h);
    return p;
}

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
            if ((a0.y == a1.y) && (b0.x == b1.x))
            {
                const double minAx = std::min(a0.x, a1.x);
                const double maxAx = std::max(a0.x, a1.x);
                const double minBy = std::min(b0.y, b1.y);
                const double maxBy = std::max(b0.y, b1.y);
                if ((b0.x > minAx) && (b0.x < maxAx) &&
                        (a0.y > minBy) && (a0.y < maxBy))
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

Sample route(const bool useOption, const double penalty, const double pinBCost,
        const double limit = -1.0)
{
    Router router(OrthogonalRouting);
    router.setRoutingParameter(idealNudgingDistance, 12);
    router.setRoutingParameter(crossingPenalty, penalty);
    router.setRoutingPenalty((PenaltyType)0, 20);
    if (useOption)
    {
        router.setRoutingOption(choosePinsByCrossingCount, true);
    }
    if (limit >= 0.0)
    {
        router.setRoutingParameter(pinChoiceConnectorLimit, limit);
    }

    Polygon mainPoly = rectOf(0, 0, 100, 100);
    ShapeRef *shape = new ShapeRef(&router, mainPoly, 1);
    ShapeConnectionPin *pinA = new ShapeConnectionPin(shape, 1, 0.0, 0.25,
            true, 0.0, ConnDirLeft);
    ShapeConnectionPin *pinB = new ShapeConnectionPin(shape, 1, 0.0, 0.75,
            true, 0.0, ConnDirLeft);
    pinA->setExclusive(false);
    pinB->setExclusive(false);
    pinB->setConnectionCost(pinBCost);

    // Keeps the lower pin reachable, as in pinCrossing01.
    Polygon ledgePoly = rectOf(-140, 75, 40, 10);
    new ShapeRef(&router, ledgePoly, 2);

    ConnRef *conn = new ConnRef(&router, 1);
    conn->setSourceEndpoint(ConnEnd(shape, 1));
    conn->setDestEndpoint(ConnEnd(Point(-250, 25)));

    // A fixed route across the way out of the upper pin: it spans y = 5..45, so
    // the way out of the lower pin (y = 75) does not reach it.
    ConnRef *blocker = new ConnRef(&router, 2);
    PolyLine fixedRoute(2);
    fixedRoute.ps[0] = Point(-83, 5);
    fixedRoute.ps[1] = Point(-83, 45);
    blocker->setFixedRoute(fixedRoute);

    router.processTransaction();

    Sample sample;
    const PolyLine &path = conn->displayRoute();
    sample.startY = path.ps[0].y;
    sample.crossings = countCrossings(path, blocker->displayRoute());
    return sample;
}

bool expect(const char *label, const Sample &got, const double wantY,
        const int wantCrossings, int *problems)
{
    const bool ok = (fabs(got.startY - wantY) < kEps) &&
            (got.crossings == wantCrossings);
    printf("%-40s startY=%-4.0f crossings=%d %s\n", label, got.startY,
            got.crossings, ok ? "ok" : "WRONG");
    if (!ok)
    {
        fprintf(stderr, "%s: expected startY %.0f with %d crossing(s), got "
                "startY %.0f with %d\n", label, wantY, wantCrossings,
                got.startY, got.crossings);
        ++(*problems);
    }
    return ok;
}

} // namespace

int main(void)
{
    int problems = 0;

    expect("option off, no penalty",
            route(false, 0.0, 0.0), kPinAY, 1, &problems);
    expect("option off, small penalty",
            route(false, kSmallPenalty, 0.0), kPinAY, 1, &problems);
    expect("option on, no penalty",
            route(true, 0.0, 0.0), kPinBY, 0, &problems);
    expect("option on, small penalty",
            route(true, kSmallPenalty, 0.0), kPinBY, 0, &problems);
    expect("option on, but the pin costs more",
            route(true, 0.0, 10.0), kPinAY, 1, &problems);
    expect("option on, limit 0 switches it off",
            route(true, 0.0, 0.0, 0.0), kPinAY, 1, &problems);

    if (problems == 0)
    {
        printf("pinChoiceOption01: choosePinsByCrossingCount picks the pin "
                "with fewer crossings\n");
        return 0;
    }

    fprintf(stderr, "pinChoiceOption01: %d check(s) failed\n", problems);
    return 1;
}
