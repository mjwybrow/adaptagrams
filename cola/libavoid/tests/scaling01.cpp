/*
 * vim: ts=4 sw=4 et tw=0 wm=0
 *
 * Timing scenes for the routing performance work described in
 * libavoid/PERFORMANCE.md.
 *
 * Two shapes of diagram:
 *
 *   grid  - small shapes in a grid, connectors between horizontal neighbours,
 *           one connection pin class per connector.  Routes stay local, so
 *           this behaves like an ordinary diagram.
 *   strip - tall shapes side by side, one connection pin class on every edge,
 *           with many connectors competing for the same pins.  Routes run in
 *           parallel and almost every pair of routes interacts, which is the
 *           worst case for the crossing detection in nudging.
 *
 * The default sizes are small, so this doubles as a smoke test in the suite.
 * Bigger sizes are passed on the command line, e.g.
 *
 *   ./scaling01 grid 30 40 5
 *   ./scaling01 strip 14 6400
 *
 * Build with -DAVOID_PROFILE to have the router print its own per-phase timers.
 */
#include "libavoid/libavoid.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

using namespace Avoid;

namespace
{

double now(void)
{
    return (double)clock() / (double)CLOCKS_PER_SEC;
}

Polygon rectOf(const double x, const double y, const double w, const double h)
{
    Polygon p(4);
    p.ps[0] = Point(x, y);
    p.ps[1] = Point(x + w, y);
    p.ps[2] = Point(x + w, y + h);
    p.ps[3] = Point(x, y + h);
    return p;
}

void runGrid(const int cols, const int rows, const int perPair)
{
    Router router(OrthogonalRouting);
    router.setRoutingParameter(idealNudgingDistance, 8);
    router.setRoutingPenalty((PenaltyType)0, 10);

    const double box = 100;
    const double gap = 300;

    ShapeRef **shapes = new ShapeRef *[cols * rows];
    for (int r = 0; r < rows; ++r)
    {
        for (int c = 0; c < cols; ++c)
        {
            Polygon poly = rectOf(c * gap, r * gap, box, box);
            ShapeRef *shape = new ShapeRef(&router, poly, r * cols + c);
            shapes[r * cols + c] = shape;

            for (int k = 0; k < perPair; ++k)
            {
                const double relY = (k + 0.5) / perPair;
                ShapeConnectionPin *left = new ShapeConnectionPin(shape, k + 1,
                        0.0, relY, true, 0.0, ConnDirLeft);
                ShapeConnectionPin *right = new ShapeConnectionPin(shape, k + 1,
                        1.0, relY, true, 0.0, ConnDirRight);
                left->setExclusive(false);
                right->setExclusive(false);
            }
        }
    }

    int id = 0;
    for (int r = 0; r < rows; ++r)
    {
        for (int c = 0; c + 1 < cols; ++c)
        {
            for (int k = 0; k < perPair; ++k)
            {
                ConnRef *conn = new ConnRef(&router, id++);
                conn->setSourceEndpoint(ConnEnd(shapes[r * cols + c], k + 1));
                conn->setDestEndpoint(ConnEnd(shapes[r * cols + c + 1], k + 1));
            }
        }
    }

    const double start = now();
    router.processTransaction();
    const double elapsed = now() - start;

    printf("scaling01 grid %dx%d: %d edges, %d shapes, %.2f s\n",
            cols, rows, (cols - 1) * rows * perPair, cols * rows, elapsed);

#ifdef AVOID_PROFILE
    router.timers.printAll(stdout);
#endif
}

void runStrip(const int strips, const int edges)
{
    Router router(OrthogonalRouting);
    router.setRoutingParameter(idealNudgingDistance, 10);
    router.setRoutingPenalty((PenaltyType)0, 20);

    const double stripWidth = 400;
    const double stripHeight = 10000;
    const double gutter = 50000.0 / (strips - 1);

    ShapeRef **shapes = new ShapeRef *[strips];
    for (int i = 0; i < strips; ++i)
    {
        Polygon poly = rectOf(i * gutter, 0, stripWidth, stripHeight);
        ShapeRef *shape = new ShapeRef(&router, poly, i);
        shapes[i] = shape;

        ShapeConnectionPin *up = new ShapeConnectionPin(shape, 1,
                0.5, 0.0, true, 0.0, ConnDirUp);
        ShapeConnectionPin *down = new ShapeConnectionPin(shape, 1,
                0.5, 1.0, true, 0.0, ConnDirDown);
        ShapeConnectionPin *left = new ShapeConnectionPin(shape, 1,
                0.0, 0.5, true, 0.0, ConnDirLeft);
        ShapeConnectionPin *right = new ShapeConnectionPin(shape, 1,
                1.0, 0.5, true, 0.0, ConnDirRight);
        up->setExclusive(false);
        down->setExclusive(false);
        left->setExclusive(false);
        right->setExclusive(false);
    }

    for (int e = 0; e < edges; ++e)
    {
        const int i = e % (strips - 1);
        ConnRef *conn = new ConnRef(&router, e);
        if (e % 2)
        {
            conn->setSourceEndpoint(ConnEnd(shapes[i + 1], 1));
            conn->setDestEndpoint(ConnEnd(shapes[i], 1));
        }
        else
        {
            conn->setSourceEndpoint(ConnEnd(shapes[i], 1));
            conn->setDestEndpoint(ConnEnd(shapes[i + 1], 1));
        }
    }

    const double start = now();
    router.processTransaction();
    const double elapsed = now() - start;

    printf("scaling01 strip %d x: %d edges, %d shapes, %.2f s\n",
            strips, edges, strips, elapsed);

#ifdef AVOID_PROFILE
    router.timers.printAll(stdout);
#endif
}

} // namespace

int main(int argc, char **argv)
{
    const char *scene = (argc > 1) ? argv[1] : "grid";

    if (strcmp(scene, "strip") == 0)
    {
        // strip <strips> <edges>
        runStrip((argc > 2) ? atoi(argv[2]) : 8,
                (argc > 3) ? atoi(argv[3]) : 120);
        return 0;
    }

    if (strcmp(scene, "grid") != 0)
    {
        fprintf(stderr, "usage: %s [grid <cols> <rows> <pinsPerShape>]\n"
                "       %s [strip <strips> <edges>]\n", argv[0], argv[0]);
        return 1;
    }

    runGrid((argc > 2) ? atoi(argv[2]) : 8,
            (argc > 3) ? atoi(argv[3]) : 8,
            (argc > 4) ? atoi(argv[4]) : 4);
    return 0;
}
