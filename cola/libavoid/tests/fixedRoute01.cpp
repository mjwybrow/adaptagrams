/*
 * vim: ts=4 sw=4 et tw=0 wm=0
 *
 * A route set with ConnRef::setFixedRoute() has to survive a transaction, even
 * when crossing penalties are enabled.
 *
 * Router::improveCrossings() frees the routes and pin assignments of the
 * connectors it selects into a crossing group and then regenerates them.  It
 * only checked hasFixedRoute() in the main routing loop, not here, so a
 * connector with a fixed route that crossed another connector got its route
 * replaced by a computed detour: the user's routing was silently discarded
 * (found while investigating issue #70).
 *
 * The scene: a fixed vertical route from (-60,5) to (-60,300), and a connector
 * from a shape pin out to (-250,25), whose route crosses the fixed one.  The
 * connector's route includes a vertex at (-60,25), which is where the crossing
 * detection notices the crossing between the two.
 */
#include "libavoid/libavoid.h"

#include <cmath>
#include <cstdio>

using namespace Avoid;

namespace
{

const double kFixedMinY = 5.0;
const double kFixedMaxY = 300.0;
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

// Routes the scene with the given crossing penalty and reports whether the
// fixed route survived unchanged.
bool fixedRouteSurvives(const double crossingPenaltyValue, int *routeSize,
        int *connectorSize)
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

    // Keeps the alternative pin reachable, as in pinCrossing01.
    Polygon ledgePoly = rectOf(-140, 75, 40, 10);
    new ShapeRef(&router, ledgePoly, 2);

    // The connector crossing the fixed route.
    ConnRef *conn = new ConnRef(&router, 1);
    conn->setSourceEndpoint(ConnEnd(mainShape, 1));
    conn->setDestEndpoint(ConnEnd(Point(-250, 25)));

    // The fixed route.
    ConnRef *fixed = new ConnRef(&router, 2);
    PolyLine fixedRoute(2);
    fixedRoute.ps[0] = Point(-60, kFixedMinY);
    fixedRoute.ps[1] = Point(-60, kFixedMaxY);
    fixed->setFixedRoute(fixedRoute);

    router.processTransaction();

    const PolyLine &route = fixed->displayRoute();
    *routeSize = (int)route.size();
    *connectorSize = (int)conn->displayRoute().size();

    if (!fixed->hasFixedRoute() || (route.size() != 2))
    {
        return false;
    }
    return (fabs(route.ps[0].x + 60.0) < kEps) &&
            (fabs(route.ps[0].y - kFixedMinY) < kEps) &&
            (fabs(route.ps[1].x + 60.0) < kEps) &&
            (fabs(route.ps[1].y - kFixedMaxY) < kEps);
}

} // namespace

int main(void)
{
    int problems = 0;

    for (int pass = 0; pass < 2; ++pass)
    {
        const double penalty = (pass == 0) ? 0.0 : 200.0;
        int routeSize = 0;
        int connectorSize = 0;
        const bool kept = fixedRouteSurvives(penalty, &routeSize,
                &connectorSize);

        printf("crossingPenalty=%-5g fixedRouteKept=%s fixedPts=%d "
                "connectorPts=%d\n", penalty, kept ? "yes" : "NO", routeSize,
                connectorSize);

        if (!kept)
        {
            fprintf(stderr, "expected the fixed route (-60,%.0f)-(-60,%.0f) to "
                    "be preserved with crossingPenalty %g, got %d point(s)\n",
                    kFixedMinY, kFixedMaxY, penalty, routeSize);
            ++problems;
        }
        if (connectorSize < 2)
        {
            fprintf(stderr, "the crossing connector was not routed with "
                    "crossingPenalty %g\n", penalty);
            ++problems;
        }
    }

    if (problems == 0)
    {
        printf("fixedRoute01: a fixed route survives with crossing penalties\n");
        return 0;
    }

    fprintf(stderr, "fixedRoute01: %d check(s) failed\n", problems);
    return 1;
}
