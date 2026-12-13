/*
 * vim: ts=4 sw=4 et tw=0 wm=0
 *
 * Routing must not depend on the addresses the allocator hands to ConnRef
 * objects: the same input has to produce the same routes when a router is
 * built and routed twice in one process, with unrelated allocations in
 * between.  See issue #88 (improveCrossings() breaks ties between crossing
 * connectors by pointer order) and issue #77 (junction merging picks the
 * connector to delete from a std::set<ConnEnd*>).
 *
 * The scene and parameters are the ones given in issue #88: five rectangles,
 * five orthogonal connectors with their ends on shape connection pins.
 *
 * The test fails if any run produces routes that differ from the first run.
 */
#include "libavoid/libavoid.h"
#include "routefingerprint.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace Avoid;

namespace
{

// x, y, width, height for the shapes A..E of issue #88.
const double kShapeGeometry[5][4] = {
    { 425,  78, 110, 44 },
    { 665, 178, 110, 44 },
    { 665, 658, 110, 44 },
    { 425, 758, 110, 44 },
    {  85, 418, 110, 44 }
};

struct ConnSpec
{
    int fromShape;
    double fromRelX;
    double fromRelY;
    ConnDirFlags fromDir;
    int toShape;
    double toRelX;
    double toRelY;
    ConnDirFlags toDir;
};

// The five connectors of issue #88.
const ConnSpec kConnectors[5] = {
    { 0, 0.5727, 1, ConnDirDown, 2, 0.3545, 0, ConnDirUp },
    { 0, 0.5000, 1, ConnDirDown, 3, 0.5000, 0, ConnDirUp },
    { 1, 0.4273, 1, ConnDirDown, 3, 0.6455, 0, ConnDirUp },
    { 1, 0.0000, 0.74, ConnDirLeft, 4, 1.0, 0.3182, ConnDirRight },
    { 2, 0.0000, 0.3286, ConnDirLeft, 4, 1.0, 0.6818, ConnDirRight }
};

struct Scene
{
    Router *router;
    std::vector<ConnRef *> conns;

    Scene() : router(nullptr) {}
};

// Builds the scene and routes it.  Each connector end gets its own pin class
// id, so that it is unambiguous which pin an endpoint attaches to.
Scene buildScene()
{
    Scene scene;
    scene.router = new Router(OrthogonalRouting);
    Router *router = scene.router;

    router->setRoutingParameter((RoutingParameter)crossingPenalty, 24.0);
    router->setRoutingParameter((RoutingParameter)fixedSharedPathPenalty, 100.0);
    router->setRoutingParameter((RoutingParameter)idealNudgingDistance, 8.0);
    router->setRoutingParameter((RoutingParameter)shapeBufferDistance, 12.0);

    router->setRoutingOption(
            (RoutingOption)nudgeOrthogonalSegmentsConnectedToShapes, true);
    router->setRoutingOption(
            (RoutingOption)nudgeSharedPathsWithCommonEndPoint, true);
    router->setRoutingOption(
            (RoutingOption)performUnifyingNudgingPreprocessingStep, true);
    router->setRoutingOption(
            (RoutingOption)improveHyperedgeRoutesMovingJunctions, true);

    std::vector<ShapeRef *> shapes;
    for (int i = 0; i < 5; ++i)
    {
        Rectangle rect(Point(kShapeGeometry[i][0], kShapeGeometry[i][1]),
                Point(kShapeGeometry[i][0] + kShapeGeometry[i][2],
                      kShapeGeometry[i][1] + kShapeGeometry[i][3]));
        shapes.push_back(new ShapeRef(router, rect));
    }

    unsigned int nextClassId = 1;
    for (int c = 0; c < 5; ++c)
    {
        const ConnSpec &spec = kConnectors[c];
        const unsigned int fromClassId = nextClassId++;
        const unsigned int toClassId = nextClassId++;

        new ShapeConnectionPin(shapes[spec.fromShape], fromClassId,
                spec.fromRelX, spec.fromRelY, true, 0.0, spec.fromDir);
        new ShapeConnectionPin(shapes[spec.toShape], toClassId,
                spec.toRelX, spec.toRelY, true, 0.0, spec.toDir);

        ConnEnd srcEnd(shapes[spec.fromShape], fromClassId);
        ConnEnd dstEnd(shapes[spec.toShape], toClassId);
        ConnRef *conn = new ConnRef(router, srcEnd, dstEnd);
        conn->setRoutingType(ConnType_Orthogonal);
        scene.conns.push_back(conn);
    }

    router->processTransaction();
    return scene;
}

// A few hundred mixed-size allocations with a pseudo-random subset freed, so
// that the next scene has to reuse holes of assorted sizes.  The pattern is
// seeded, so a failing run can be reproduced, but it differs from run to run
// and therefore shuffles the addresses the scene's objects get.
std::vector<void *> churnHeap(const int count, const unsigned int seed)
{
    std::vector<void *> blocks;
    unsigned int state = seed;

    for (int i = 0; i < count; ++i)
    {
        state = state * 1103515245u + 12345u;
        blocks.push_back(malloc(16 + 8 * ((state >> 16) % 45)));
    }

    for (size_t i = 0; i < blocks.size(); ++i)
    {
        state = state * 1103515245u + 12345u;
        if ((state >> 16) & 1u)
        {
            free(blocks[i]);
            blocks[i] = NULL;
        }
    }
    return blocks;
}

void releaseHeap(std::vector<void *> &blocks)
{
    for (size_t i = 0; i < blocks.size(); ++i)
    {
        free(blocks[i]);
        blocks[i] = NULL;
    }
}

// Splits a fingerprint into its "id|route" lines, which are id ordered.
std::vector<std::string> keyLines(const std::string &key)
{
    std::vector<std::string> lines;
    std::string current;
    for (size_t i = 0; i < key.size(); ++i)
    {
        if (key[i] == '\n')
        {
            lines.push_back(current);
            current.clear();
        }
        else
        {
            current += key[i];
        }
    }
    if (!current.empty())
    {
        lines.push_back(current);
    }
    return lines;
}

// Prints the connectors whose routes differ, so that a failure identifies the
// connectors rather than just the whole scene.
void reportDifferences(const std::string &firstKey, const std::string &secondKey)
{
    const std::vector<std::string> first = keyLines(firstKey);
    const std::vector<std::string> second = keyLines(secondKey);

    const size_t n = std::max(first.size(), second.size());
    for (size_t i = 0; i < n; ++i)
    {
        const std::string firstLine = (i < first.size()) ? first[i] : "<missing>";
        const std::string secondLine = (i < second.size()) ? second[i] : "<missing>";
        if (firstLine != secondLine)
        {
            printf("  first  run: %s\n", firstLine.c_str());
            printf("  second run: %s\n", secondLine.c_str());
        }
    }
}

} // namespace

int main(int argc, char **argv)
{
    // Comparing a single pair of runs is a lottery: whether the allocator
    // happens to give the two routers different relative addresses depends on
    // the layout.  So build the scene repeatedly, with a growing amount of
    // unrelated allocations in between, and require every run to agree.
    const int runCount = (argc > 1) ? atoi(argv[1]) : 40;

    std::string firstKey;
    size_t connectorCount = 0;
    int differingRuns = 0;

    for (int run = 0; run < runCount; ++run)
    {
        // Keep the churn blocks alive while the scene is built, then drop
        // them, so that the heap layout shifts from one run to the next.
        std::vector<void *> churn = churnHeap(200 + 20 * run, 7919u + run);

        const Scene scene = buildScene();
        const std::string key = RouteFingerprint::routesKey(scene.conns);
        connectorCount = scene.conns.size();

        if (run == 0)
        {
            firstKey = key;
        }
        else if (key != firstKey)
        {
            ++differingRuns;
            if (differingRuns == 1)
            {
                // Report the first mismatch in detail; the rest only count.
                printf("run %d differs from run 0:\n", run);
                reportDifferences(firstKey, key);
            }
        }

        releaseHeap(churn);
        delete scene.router;
    }

    printf("deterministicRouting01: %d runs, %d connectors\n",
            runCount, (int)connectorCount);

    if (differingRuns == 0)
    {
        printf("result: DETERMINISTIC, all runs produced identical routes\n");
        return 0;
    }

    fprintf(stderr, "result: NON-DETERMINISTIC, %d of %d runs differ from "
            "run 0\n", differingRuns, runCount);
    return 1;
}
