#include "libavoid/libavoid.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace Avoid;

// The router must keep connectors clear of shapes they are not attached to.
// The bug this test was written for (see PR #68) pushed a segment onto the
// outline of a shape, so record the created objects and check for that.
static std::vector<unsigned int> g_shapeIds;
static std::vector<Box> g_shapeBoxes;
static std::vector<ConnRef *> g_connRefs;

static ShapeRef *addShape(Router *router, Polygon &polygon, unsigned int id)
{
    g_shapeIds.push_back(id);
    g_shapeBoxes.push_back(polygon.offsetBoundingBox(0.0));
    return new ShapeRef(router, polygon, id);
}

static ConnRef *addConn(Router *router, unsigned int id)
{
    ConnRef *connRef = new ConnRef(router, id);
    g_connRefs.push_back(connRef);
    return connRef;
}

// True if p lies on one of the four edges of box, within eps.
static bool onBoundary(const Point &p, const Box &box, const double eps)
{
    bool onVerticalEdge =
        (fabs(p.x - box.min.x) < eps || fabs(p.x - box.max.x) < eps) &&
        (p.y > box.min.y - eps && p.y < box.max.y + eps);
    bool onHorizontalEdge =
        (fabs(p.y - box.min.y) < eps || fabs(p.y - box.max.y) < eps) &&
        (p.x > box.min.x - eps && p.x < box.max.x + eps);
    return onVerticalEdge || onHorizontalEdge;
}

static double overlap(const double lo1, const double hi1,
        const double lo2, const double hi2)
{
    return std::min(hi1, hi2) - std::max(lo1, lo2);
}

// Returns the number of routed segments that run along the top edge of the
// given shape's boundary, for connectors that are not attached to that shape.
//
// This is the regression the test was written for: without the fix in
// nudgeOrthogonalRoutes() a segment of conn 24 sat on the top edge of shape 2
// at y = -300.876.  Only that edge is checked, because conn 24 follows the
// left edge of the same shape (x = 22.0455) both with and without the fix, so
// asserting on every edge would report behaviour the fix does not address.
static int segmentsRunningAlongTopEdgeOfShape(const unsigned int shapeId)
{
    const double eps = 0.001;

    const Box *shapeBox = nullptr;
    for (size_t k = 0; k < g_shapeIds.size(); ++k)
    {
        if (g_shapeIds[k] == shapeId)
        {
            shapeBox = &g_shapeBoxes[k];
            break;
        }
    }
    if (!shapeBox)
    {
        fprintf(stderr, "test error: no shape with id %u\n", shapeId);
        return -1;
    }

    int problems = 0;

    for (size_t c = 0; c < g_connRefs.size(); ++c)
    {
        ConnRef *connRef = g_connRefs[c];
        const PolyLine &route = connRef->displayRoute();
        const size_t n = route.size();

        for (size_t i = 0; i + 1 < n; ++i)
        {
            const Point &a = route.ps[i];
            const Point &b = route.ps[i + 1];

            // The first and last segments leave the connector's own ports,
            // which sit on those shapes, so they may touch a boundary.
            if ((i == 0) && onBoundary(a, *shapeBox, eps))
            {
                continue;
            }
            if ((i + 2 == n) && onBoundary(b, *shapeBox, eps))
            {
                continue;
            }

            if ((fabs(a.y - b.y) < eps) &&
                    (fabs(a.y - shapeBox->min.y) < eps) &&
                    (overlap(std::min(a.x, b.x), std::max(a.x, b.x),
                             shapeBox->min.x, shapeBox->max.x) > eps))
            {
                fprintf(stderr, "conn %u runs along the top edge of shape %u "
                        "at y = %.4f\n", connRef->id(), shapeId, a.y);
                ++problems;
            }
        }
    }

    return problems;
}

int main(void) {
    Router *router = new Router(OrthogonalRouting);
    router->setRoutingParameter((RoutingParameter)0, 58.6522);
    router->setRoutingParameter((RoutingParameter)1, 0);
    router->setRoutingParameter((RoutingParameter)2, 234.609);
    router->setRoutingParameter((RoutingParameter)3, 4000);
    router->setRoutingParameter((RoutingParameter)4, 0);
    router->setRoutingParameter((RoutingParameter)5, 0);
    router->setRoutingParameter((RoutingParameter)6, 0);
    router->setRoutingParameter((RoutingParameter)7, 4);
    
    router->setRoutingParameter((RoutingParameter)8, 0);
    router->setRoutingOption((RoutingOption)0, false);
    router->setRoutingOption((RoutingOption)1, true);
    router->setRoutingOption((RoutingOption)2, false);
    router->setRoutingOption((RoutingOption)3, false);
    router->setRoutingOption((RoutingOption)4, true);
    router->setRoutingOption((RoutingOption)5, false);
    
    // This is the `nudgeSharedPathsWithCommonEndPoint` option:
    router->setRoutingOption((RoutingOption)6, false);
    
    Polygon polygon;
    ConnRef *connRef = nullptr;
    ConnEnd srcPt;
    ConnEnd dstPt;
    ConnEnd heConnPt;
    PolyLine newRoute;
    ShapeConnectionPin *connPin = nullptr;

    // shapeRef1
    polygon = Polygon(4);
    polygon.ps[0] = Point(578.491, -431.639);
    polygon.ps[1] = Point(642.817, -431.639);
    polygon.ps[2] = Point(642.817, -368.313);
    polygon.ps[3] = Point(578.491, -368.313);
    addShape(router, polygon, 1);

    // shapeRef2
    polygon = Polygon(4);
    polygon.ps[0] = Point(22.0455, -300.876);
    polygon.ps[1] = Point(86.3716, -300.876);
    polygon.ps[2] = Point(86.3716, -237.55);
    polygon.ps[3] = Point(22.0455, -237.55);
    addShape(router, polygon, 2);

    // shapeRef3
    polygon = Polygon(4);
    polygon.ps[0] = Point(543.991, -76.2815);
    polygon.ps[1] = Point(677.317, -76.2815);
    polygon.ps[2] = Point(677.317, -12.9554);
    polygon.ps[3] = Point(543.991, -12.9554);
    addShape(router, polygon, 3);

    // shapeRef4
    polygon = Polygon(4);
    polygon.ps[0] = Point(-177.617, -394.976);
    polygon.ps[1] = Point(-102.291, -394.976);
    polygon.ps[2] = Point(-102.291, -331.65);
    polygon.ps[3] = Point(-177.617, -331.65);
    addShape(router, polygon, 4);

    // shapeRef5
    polygon = Polygon(4);
    polygon.ps[0] = Point(101.035, -241.749);
    polygon.ps[1] = Point(163.361, -241.749);
    polygon.ps[2] = Point(163.361, -178.423);
    polygon.ps[3] = Point(101.035, -178.423);
    addShape(router, polygon, 5);

    // shapeRef6
    polygon = Polygon(4);
    polygon.ps[0] = Point(178.024, -227.091);
    polygon.ps[1] = Point(275.35, -227.091);
    polygon.ps[2] = Point(275.35, -163.765);
    polygon.ps[3] = Point(178.024, -163.765);
    addShape(router, polygon, 6);

    // shapeRef7
    polygon = Polygon(4);
    polygon.ps[0] = Point(492.047, -431.639);
    polygon.ps[1] = Point(558.374, -431.639);
    polygon.ps[2] = Point(558.374, -368.313);
    polygon.ps[3] = Point(492.047, -368.313);
    addShape(router, polygon, 7);

    // shapeRef8
    polygon = Polygon(4);
    polygon.ps[0] = Point(184.524, -516.954);
    polygon.ps[1] = Point(268.85, -516.954);
    polygon.ps[2] = Point(268.85, -453.628);
    polygon.ps[3] = Point(184.524, -453.628);
    addShape(router, polygon, 8);

    // shapeRef9
    polygon = Polygon(4);
    polygon.ps[0] = Point(381.002, -264.213);
    polygon.ps[1] = Point(478.328, -264.213);
    polygon.ps[2] = Point(478.328, -200.887);
    polygon.ps[3] = Point(381.002, -200.887);
    addShape(router, polygon, 9);

    // shapeRef10
    polygon = Polygon(4);
    polygon.ps[0] = Point(372.348, -76.2815);
    polygon.ps[1] = Point(464.674, -76.2815);
    polygon.ps[2] = Point(464.674, -12.9554);
    polygon.ps[3] = Point(372.348, -12.9554);
    addShape(router, polygon, 10);

    // shapeRef11
    polygon = Polygon(4);
    polygon.ps[0] = Point(380.058, -458.302);
    polygon.ps[1] = Point(477.384, -458.302);
    polygon.ps[2] = Point(477.384, -394.976);
    polygon.ps[3] = Point(380.058, -394.976);
    addShape(router, polygon, 11);

    // shapeRef12
    polygon = Polygon(4);
    polygon.ps[0] = Point(290.013, -264.213);
    polygon.ps[1] = Point(366.339, -264.213);
    polygon.ps[2] = Point(366.339, -200.887);
    polygon.ps[3] = Point(290.013, -200.887);
    addShape(router, polygon, 12);

    // shapeRef13
    polygon = Polygon(4);
    polygon.ps[0] = Point(492.991, -300.876);
    polygon.ps[1] = Point(728.317, -300.876);
    polygon.ps[2] = Point(728.317, -237.55);
    polygon.ps[3] = Point(492.991, -237.55);
    addShape(router, polygon, 13);

    // shapeRef14
    polygon = Polygon(4);
    polygon.ps[0] = Point(-28.9762, -394.976);
    polygon.ps[1] = Point(482.35, -394.976);
    polygon.ps[2] = Point(482.35, -331.65);
    polygon.ps[3] = Point(-28.9762, -331.65);
    addShape(router, polygon, 14);

    // shapeRef15
    polygon = Polygon(4);
    polygon.ps[0] = Point(801.633, -300.876);
    polygon.ps[1] = Point(988.959, -300.876);
    polygon.ps[2] = Point(988.959, -237.55);
    polygon.ps[3] = Point(801.633, -237.55);
    addShape(router, polygon, 15);

    // shapeRef16
    polygon = Polygon(4);
    polygon.ps[0] = Point(657.48, -394.976);
    polygon.ps[1] = Point(781.806, -394.976);
    polygon.ps[2] = Point(781.806, -331.65);
    polygon.ps[3] = Point(657.48, -331.65);
    addShape(router, polygon, 16);

    // shapeRef17
    polygon = Polygon(4);
    polygon.ps[0] = Point(837.633, -76.2815);
    polygon.ps[1] = Point(952.959, -76.2815);
    polygon.ps[2] = Point(952.959, -12.9554);
    polygon.ps[3] = Point(837.633, -12.9554);
    addShape(router, polygon, 17);

    // shapeRef18
    polygon = Polygon(4);
    polygon.ps[0] = Point(292.069, -458.302);
    polygon.ps[1] = Point(365.395, -458.302);
    polygon.ps[2] = Point(365.395, -394.976);
    polygon.ps[3] = Point(292.069, -394.976);
    addShape(router, polygon, 18);

    // connRef19
    connRef = addConn(router, 19);
    srcPt = ConnEnd(Point(610.654, -399.976), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef20
    connRef = addConn(router, 20);
    srcPt = ConnEnd(Point(610.654, -399.976), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef21
    connRef = addConn(router, 21);
    srcPt = ConnEnd(Point(54.2086, -269.213), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef22
    connRef = addConn(router, 22);
    srcPt = ConnEnd(Point(54.2086, -269.213), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef23
    connRef = addConn(router, 23);
    srcPt = ConnEnd(Point(610.654, -44.6185), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef24
    connRef = addConn(router, 24);
    srcPt = ConnEnd(Point(610.654, -44.6185), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef25
    connRef = addConn(router, 25);
    srcPt = ConnEnd(Point(610.654, -44.6185), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(895.296, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef26
    connRef = addConn(router, 26);
    srcPt = ConnEnd(Point(610.654, -44.6185), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(895.296, -44.6185), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef27
    connRef = addConn(router, 27);
    srcPt = ConnEnd(Point(-139.954, -363.313), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef28
    connRef = addConn(router, 28);
    srcPt = ConnEnd(Point(-139.954, -363.313), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef29
    connRef = addConn(router, 29);
    srcPt = ConnEnd(Point(132.198, -210.086), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef30
    connRef = addConn(router, 30);
    srcPt = ConnEnd(Point(132.198, -210.086), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef31
    connRef = addConn(router, 31);
    srcPt = ConnEnd(Point(226.687, -195.428), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef32
    connRef = addConn(router, 32);
    srcPt = ConnEnd(Point(226.687, -195.428), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef33
    connRef = addConn(router, 33);
    srcPt = ConnEnd(Point(525.211, -399.976), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef34
    connRef = addConn(router, 34);
    srcPt = ConnEnd(Point(525.211, -399.976), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef35
    connRef = addConn(router, 35);
    srcPt = ConnEnd(Point(226.687, -485.291), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef36
    connRef = addConn(router, 36);
    srcPt = ConnEnd(Point(226.687, -485.291), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef37
    connRef = addConn(router, 37);
    srcPt = ConnEnd(Point(429.665, -232.55), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef38
    connRef = addConn(router, 38);
    srcPt = ConnEnd(Point(429.665, -232.55), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef39
    connRef = addConn(router, 39);
    srcPt = ConnEnd(Point(418.511, -44.6185), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef40
    connRef = addConn(router, 40);
    srcPt = ConnEnd(Point(418.511, -44.6185), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef41
    connRef = addConn(router, 41);
    srcPt = ConnEnd(Point(428.721, -426.639), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef42
    connRef = addConn(router, 42);
    srcPt = ConnEnd(Point(428.721, -426.639), 7);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef43
    connRef = addConn(router, 43);
    srcPt = ConnEnd(Point(328.176, -232.55), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef44
    connRef = addConn(router, 44);
    srcPt = ConnEnd(Point(328.176, -232.55), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef45
    connRef = addConn(router, 45);
    srcPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef46
    connRef = addConn(router, 46);
    srcPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(895.296, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef47
    connRef = addConn(router, 47);
    srcPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(719.643, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef48
    connRef = addConn(router, 48);
    srcPt = ConnEnd(Point(610.654, -269.213), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(328.732, -426.639), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef49
    connRef = addConn(router, 49);
    srcPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(895.296, -269.213), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef50
    connRef = addConn(router, 50);
    srcPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(719.643, -363.313), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef51
    connRef = addConn(router, 51);
    srcPt = ConnEnd(Point(226.687, -363.313), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(328.732, -426.639), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);

    // connRef52
    connRef = addConn(router, 52);
    srcPt = ConnEnd(Point(895.296, -269.213), 15);
    connRef->setSourceEndpoint(srcPt);
    dstPt = ConnEnd(Point(895.296, -44.6185), 15);
    connRef->setDestEndpoint(dstPt);
    connRef->setRoutingType((ConnType)2);
    
    router->processTransaction();
    router->outputInstanceToSVG("output/nudgingNoLeftBdry");

    // Without the fix in nudgeOrthogonalRoutes() conn 24 was nudged onto the
    // top edge of shape 2 at y = -300.876.  That only tripped an assertion,
    // so this test passed in release builds either way.
    const int problems = segmentsRunningAlongTopEdgeOfShape(2);
    if (problems != 0)
    {
        fprintf(stderr, "%d segment(s) run along the top edge of shape 2\n",
                problems);
        delete router;
        return 1;
    }

    delete router;
    return 0;
};
