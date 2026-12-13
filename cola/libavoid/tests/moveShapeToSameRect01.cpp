/*
 * vim: ts=4 sw=4 et tw=0 wm=0
 *
 * Moving a shape to the rectangle it already occupies does not change the
 * input, so the routes must not change either: routing the scene once in a
 * new router and routing it, moving a shape onto itself and routing again
 * have to give the same result.
 *
 * They did not: ShapeRef::moveAttachedConns() queues a copy of the ConnEnd
 * taken while the previous transaction's pin assignment was still active, so
 * the endpoint vertex ended up on the pin instead of at the shape centre,
 * where a newly created connector's goes.  The A* search then started from a
 * different place and could return a different route of equal length and
 * bends (issue #89).
 *
 * The scene, parameters and shapes are the ones from issue #89.
 */
#include "libavoid/libavoid.h"
#include "routefingerprint.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace Avoid;

namespace
{

// x, y, width, height of the five shapes of issue #89.
const double kShapeGeometry[5][4] = {
    { 425,  78, 110, 44 },
    { 765, 418, 110, 44 },  // the shape that is moved onto itself
    { 185, 658, 110, 44 },
    {  85, 418, 110, 44 },
    { 185, 178, 110, 44 }
};

struct PinSpec
{
    int shape;
    double relX;
    double relY;
    ConnDirFlags directions;
};

// Source pin and destination pin for each of the three connectors.
const PinSpec kConnectorEnds[3][2] = {
    { { 0, 0.3386363636363636, 1, ConnDirDown },
      { 2, 0.7400000000000000, 0, ConnDirUp } },
    { { 1, 0.0000000000000000, 0.3666666666666667, ConnDirLeft },
      { 3, 1.0000000000000000, 0.2982954545454546, ConnDirRight } },
    { { 2, 0.4200000000000000, 0, ConnDirUp },
      { 4, 0.4193181818181818, 1, ConnDirDown } }
};

Polygon rectOf(const double geometry[4])
{
    return Rectangle(Point(geometry[0], geometry[1]),
            Point(geometry[0] + geometry[2], geometry[1] + geometry[3]));
}

struct Scene
{
    Router *router;
    std::vector<ShapeRef *> shapes;
    std::vector<ConnRef *> conns;

    Scene() : router(nullptr) {}
};

// Builds the scene and routes it.  Every pin gets its own class id, so each
// connector end attaches to exactly one pin.
Scene buildScene()
{
    Scene scene;
    scene.router = new Router(OrthogonalRouting);
    scene.router->setRoutingParameter((RoutingParameter)fixedSharedPathPenalty,
            100.0);

    for (int i = 0; i < 5; ++i)
    {
        // ShapeRef wants a non-const polygon reference, so name it.
        Polygon polygon = rectOf(kShapeGeometry[i]);
        scene.shapes.push_back(new ShapeRef(scene.router, polygon));
    }

    unsigned int nextPinClass = 1;
    for (int c = 0; c < 3; ++c)
    {
        unsigned int pinClasses[2];
        for (int end = 0; end < 2; ++end)
        {
            const PinSpec &spec = kConnectorEnds[c][end];
            ShapeConnectionPin *pin = new ShapeConnectionPin(
                    scene.shapes[spec.shape], nextPinClass,
                    spec.relX, spec.relY, true, 0.0, spec.directions);
            pin->setExclusive(false);
            pinClasses[end] = nextPinClass++;
        }

        ConnEnd srcEnd(scene.shapes[kConnectorEnds[c][0].shape],
                pinClasses[0]);
        ConnEnd dstEnd(scene.shapes[kConnectorEnds[c][1].shape],
                pinClasses[1]);
        ConnRef *conn = new ConnRef(scene.router, srcEnd, dstEnd);
        conn->setRoutingType(ConnType_Orthogonal);
        scene.conns.push_back(conn);
    }

    scene.router->processTransaction();
    return scene;
}

// Builds and routes the scene, and optionally moves shape s2 onto the
// rectangle it already occupies before routing again.
std::vector<std::string> routeScene(const bool moveShapeOntoItself)
{
    const Scene scene = buildScene();

    if (moveShapeOntoItself)
    {
        // The very same rectangle, so the input is unchanged.
        Polygon sameRect = rectOf(kShapeGeometry[1]);
        scene.router->moveShape(scene.shapes[1], sameRect);
        scene.router->processTransaction();
    }

    std::vector<std::string> routes;
    for (size_t i = 0; i < scene.conns.size(); ++i)
    {
        routes.push_back(RouteFingerprint::connectorKey(scene.conns[i]));
    }

    delete scene.router;
    return routes;
}

// True if point lies on the boundary of the given rectangle, within eps.  A
// connector attached to a shape through a pin has to meet the shape there.
bool onBoundary(const Point &point, const Polygon &rect, const double eps)
{
    const double x0 = rect.ps[0].x;
    const double y0 = rect.ps[0].y;
    const double x1 = rect.ps[2].x;
    const double y1 = rect.ps[2].y;

    const bool onVerticalEdge =
            ((fabs(point.x - x0) < eps) || (fabs(point.x - x1) < eps)) &&
            (point.y > y0 - eps) && (point.y < y1 + eps);
    const bool onHorizontalEdge =
            ((fabs(point.y - y0) < eps) || (fabs(point.y - y1) < eps)) &&
            (point.x > x0 - eps) && (point.x < x1 + eps);
    return onVerticalEdge || onHorizontalEdge;
}

// Moves s2 to a different rectangle and checks that the connector attached to
// it still meets the moved shape, rather than staying where the shape used to
// be.  Clearing the stale pin assignment must not detach the connector.
int checkMovedElsewhere()
{
    const double moved[4] = {
        kShapeGeometry[1][0] + 300.0, kShapeGeometry[1][1],
        kShapeGeometry[1][2], kShapeGeometry[1][3]
    };

    Scene scene = buildScene();
    Polygon newRect = rectOf(moved);
    scene.router->moveShape(scene.shapes[1], newRect);
    scene.router->processTransaction();

    // Connector 2 has its source end on s2 (shape index 1).
    ConnRef *conn = scene.conns[1];
    const PolyLine &route = conn->displayRoute();
    const Point &end = route.ps[0];

    int problems = 0;
    if (!onBoundary(end, newRect, 0.01))
    {
        fprintf(stderr, "connector 2 no longer meets s2 after it moved: "
                "end at (%.3f, %.3f), shape at x %.3f..%.3f y %.3f..%.3f\n",
                end.x, end.y, newRect.ps[0].x, newRect.ps[2].x,
                newRect.ps[0].y, newRect.ps[2].y);
        ++problems;
    }

    delete scene.router;
    return problems;
}

} // namespace

int main(void)
{
    const std::vector<std::string> fresh = routeScene(false);
    const std::vector<std::string> moved = routeScene(true);

    int differing = 0;
    for (size_t i = 0; i < fresh.size(); ++i)
    {
        if (fresh[i] != moved[i])
        {
            ++differing;
            printf("connector %u differs after moving s2 onto its own "
                    "rectangle:\n", (unsigned int)(i + 1));
            printf("  routed once:      %s\n", fresh[i].c_str());
            printf("  routed and moved: %s\n", moved[i].c_str());
        }
    }

    if (differing == 0)
    {
        printf("moveShapeToSameRect01: moving a shape onto itself left all "
                "%u routes unchanged\n", (unsigned int)fresh.size());
    }
    else
    {
        fprintf(stderr, "moveShapeToSameRect01: %d of %u routes changed when "
                "a shape was moved onto the rectangle it already had\n",
                differing, (unsigned int)fresh.size());
    }

    // The stale pin must be dropped without detaching the connector from the
    // shape it follows.
    const int detached = checkMovedElsewhere();
    if (detached == 0)
    {
        printf("moveShapeToSameRect01: the connector follows s2 when it moves "
                "elsewhere\n");
    }

    return (differing == 0 && detached == 0) ? 0 : 1;
}
