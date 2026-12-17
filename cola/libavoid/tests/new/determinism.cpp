// The same scene must be drawn the same way:
//
// - wherever the allocator places libavoid's objects. Each scene is routed
//   twice, once with every object at ascending addresses and once at
//   descending addresses, and both drawings must be identical. A tie broken
//   by comparing pointers fails this whenever the tie decides the drawing.
// - for hyperedge rerouting, whatever order its shapes and connectors were
//   created in (the tests under "Creation order" at the end).
//
// Each test is a scene where the requirement was broken.

#include <algorithm>
#include <cstdlib>
#include <new>
#include <string>
#include <vector>

#include "gtest/gtest.h"
#include "libavoid/libavoid.h"
#include "helpers.h"

using namespace Avoid;

namespace {

// A TEST-ONLY ALLOCATOR THAT DECIDES ADDRESS ORDER. While a scene is routing,
// every allocation in this executable comes from one arena, handed out either
// in ASCENDING or in DESCENDING addresses. Creation order is the same both
// times; address order is reversed. Any comparison that breaks a tie by
// pointer value therefore flips between the two passes and the drawing
// changes -- deterministically, on any platform, whatever the real allocator
// would have done.
namespace arena {
    const std::size_t kSize = std::size_t(64) << 20;
    char *base = nullptr;
    std::size_t up = 0, down = kSize;
    bool active = false, descending = false;

    void begin(bool desc) {
        if (!base) base = static_cast<char *>(std::malloc(kSize));
        up = 0; down = kSize; descending = desc; active = true;
    }
    void end() { active = false; }
    bool owns(void *p) { return base && p >= base && p < base + kSize; }
    void *take(std::size_t n) {
        n = (n + 15) & ~std::size_t(15);
        if (up + n > down) throw std::bad_alloc();
        if (descending) { down -= n; return base + down; }
        void *p = base + up; up += n; return p;
    }
}

}  // namespace

void *operator new(std::size_t n) {
    if (arena::active) return arena::take(n);
    void *p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}
void operator delete(void *p) noexcept { if (!arena::owns(p)) std::free(p); }
void operator delete(void *p, std::size_t) noexcept { if (!arena::owns(p)) std::free(p); }

namespace {

ShapeRef *box(Router *router, unsigned id, double x1, double y1, double x2, double y2)
{
    Rectangle rect(Point(x1, y1), Point(x2, y2));
    return new ShapeRef(router, rect, id);
}

void exclusivePin(ShapeRef *shape, unsigned classId, double xProp, double yProp, ConnDirFlags dir)
{
    ShapeConnectionPin *pin = new ShapeConnectionPin(shape, classId, xProp, yProp, true, 0.0, dir);
    pin->setExclusive(true);
}

std::string drawing(Router *router)
{
    std::string out;
    for (ConnRef *conn : router->connRefs) {
        out += std::to_string(conn->id()) + ": " + routeToString(conn->displayRoute()) + '\n';
    }
    return out;
}

// Routes `scene` with objects at ascending and then descending addresses and
// returns both drawings.
template <typename Scene>
std::pair<std::string, std::string> routeBothWays(Scene scene)
{
    std::string drawn[2];
    for (int pass = 0; pass < 2; ++pass) {
        arena::begin(pass == 1);
        Router *router = new Router(OrthogonalRouting);
        scene(router);
        router->processTransaction();
        drawn[pass] = drawing(router);
        arena::end();
        // The router lives in the arena, which is simply reset for the next
        // pass; it is not destroyed.
    }
    return { drawn[0], drawn[1] };
}

}  // namespace

// Reduced from a 30-box diagram. Shape 6 has several exclusive pins of the
// same class, two of them at exactly the same point. The orthogonal visibility
// sweep (orthogonal.cpp, CmpVertInf) meets those pins' vertices at equal
// positions and used to order them by address, so the line left from a
// different pin depending on heap layout.
TEST(Determinism, CoincidentExclusivePinsOnOneSide) {
    auto drawn = routeBothWays([](Router *router) {
        ShapeRef *s6 = box(router, 6, 434, 180, 566, 261);
        exclusivePin(s6, 1, 0, 0.999, ConnDirLeft);
        exclusivePin(s6, 1, 0, 0.873016, ConnDirLeft);
        exclusivePin(s6, 1, 0, 0.999, ConnDirLeft);
        ShapeRef *s9 = box(router, 9, -200, 0, 0, 600);
        exclusivePin(s9, 110, 1, 0.775, ConnDirRight);
        new ConnRef(router, ConnEnd(s6, 1), ConnEnd(s9, 110), 55);
    });
    EXPECT_EQ(drawn.first, drawn.second);
}

// Reduced from a 50-line diagram. Two lines run in opposite directions between
// the same pair of boxes and, with a shared-path penalty, cross. Crossing
// removal (router.cpp, CrossingConnectorsMap) chooses which to reroute first
// and used to order the candidates by address, so either line could be the one
// that moved.
TEST(Determinism, OpposedLinesBetweenOnePairOfBoxes) {
    auto drawn = routeBothWays([](Router *router) {
        router->setRoutingParameter(fixedSharedPathPenalty, 106.02);
        router->setRoutingParameter(shapeBufferDistance, 22);
        ShapeRef *s1 = box(router, 1, 635, 330, 776, 411);
        exclusivePin(s1, 101, 0, 0.555556, ConnDirLeft);
        exclusivePin(s1, 1, 0, 0.396825, ConnDirLeft);
        ShapeRef *s4 = box(router, 4, 434, 330, 575, 411);
        exclusivePin(s4, 111, 1, 0.555556, ConnDirRight);
        exclusivePin(s4, 1, 1, 0.238095, ConnDirRight);
        exclusivePin(s4, 1, 1, 0.396825, ConnDirRight);
        new ConnRef(router, ConnEnd(s4, 1), ConnEnd(s1, 101), 38);
        new ConnRef(router, ConnEnd(s1, 1), ConnEnd(s4, 111), 61);
    });
    EXPECT_EQ(drawn.first, drawn.second);
}


// ---- Hyperedge rerouting ---------------------------------------------------
// When a hyperedge has several equally short trees, HyperedgeRerouter must
// pick the same one whatever the heap layout. The hyperedges below are
// symmetric, so a tree and its mirror image are equally short. Hyperedge
// improvement is off, so the drawing is the rerouter's own. These tests
// reproduce https://github.com/Aksem/adaptagrams/issues/48.

namespace {

const unsigned kPinClass = 1;

// A 3x3 grid of shapes 100 apart, each with a pin of class kPinClass in the
// middle of each side, created in reading order, or in reverse if `reverse`.
std::vector<ShapeRef *> sidePinGrid(Router *router, bool reverse = false)
{
    router->setRoutingOption(improveHyperedgeRoutesMovingJunctions, false);
    std::vector<ShapeRef *> shapes(9);
    for (int n = 0; n < 9; ++n) {
        int i = reverse ? 8 - n : n;
        double x = (i % 3) * 100, y = (i / 3) * 100;
        shapes[i] = box(router, i + 1, x, y, x + 40, y + 40);
        new ShapeConnectionPin(shapes[i], kPinClass, ATTACH_POS_CENTRE, ATTACH_POS_TOP, true, 0, ConnDirUp);
        new ShapeConnectionPin(shapes[i], kPinClass, ATTACH_POS_CENTRE, ATTACH_POS_BOTTOM, true, 0, ConnDirDown);
        new ShapeConnectionPin(shapes[i], kPinClass, ATTACH_POS_LEFT, ATTACH_POS_CENTRE, true, 0, ConnDirLeft);
        new ShapeConnectionPin(shapes[i], kPinClass, ATTACH_POS_RIGHT, ATTACH_POS_CENTRE, true, 0, ConnDirRight);
    }
    return shapes;
}

// Hyperedges of the grid, by shape index. Each is symmetric, so a tree and its
// mirror image are equally short.
const std::vector<std::vector<int>> kGridHyperedges = {
    {0, 2, 6, 8}, {1, 3, 5, 7}, {0, 4, 8, 2},
};

}  // namespace

// Hyperedges registered as lists of terminals: each terminal is the vertex of
// a pin of its shape (ConnEnd::getHyperedgeVertex()).
TEST(Determinism, HyperedgeRerouterTerminalLists) {
    auto drawn = routeBothWays([](Router *router) {
        std::vector<ShapeRef *> shapes = sidePinGrid(router);
        for (const auto& hyperedge : kGridHyperedges) {
            ConnEndList ends;
            for (int i : hyperedge) ends.push_back(ConnEnd(shapes[i], kPinClass));
            router->hyperedgeRerouter()->registerHyperedgeForRerouting(ends);
        }
    });
    EXPECT_EQ(drawn.first, drawn.second);
}

// The same grid, with one hyperedge registered through its junction: the
// terminals are the vertices of the connectors' ends at the pins.
TEST(Determinism, HyperedgeRerouterJunction) {
    auto drawn = routeBothWays([](Router *router) {
        std::vector<ShapeRef *> shapes = sidePinGrid(router);
        JunctionRef *junction = new JunctionRef(router, Point(70, 70));
        for (int i : {0, 2, 6, 8})
            new ConnRef(router, ConnEnd(shapes[i], kPinClass), ConnEnd(junction));
        router->processTransaction();
        router->hyperedgeRerouter()->registerHyperedgeForRerouting(junction);
    });
    EXPECT_EQ(drawn.first, drawn.second);
}

// ---- Creation order --------------------------------------------------------
// HyperedgeRerouter must pick the same tree whatever order the shapes and
// connectors were created in. Each scene is created in two orders, and both
// must give the same routes. Both passes allocate at ascending addresses, so
// that address order follows creation order, as it mostly does with a real
// allocator: a tie broken by address or by creation order fails these tests.
// Connector ids depend on creation order, and so may the direction of a
// route, so the routes are compared as a sorted list, each written in the
// direction whose text sorts first. These tests reproduce
// https://github.com/Aksem/adaptagrams/issues/48.

namespace {

std::string routesInAnyOrder(Router *router)
{
    std::vector<std::string> routes;
    for (ConnRef *conn : router->connRefs) {
        Polygon route = conn->displayRoute();
        std::string forward = routeToString(route);
        std::reverse(route.ps.begin(), route.ps.end());
        routes.push_back(std::min(forward, routeToString(route)));
    }
    std::sort(routes.begin(), routes.end());
    std::string out;
    for (const std::string& route : routes) out += route + '\n';
    return out;
}

// Routes `scene(router, reverse)` for reverse false and true, and returns
// both drawings.
template <typename Scene>
std::pair<std::string, std::string> routeInBothCreationOrders(Scene scene)
{
    std::string drawn[2];
    for (int reverse = 0; reverse < 2; ++reverse) {
        arena::begin(false);
        Router *router = new Router(OrthogonalRouting);
        scene(router, reverse == 1);
        router->processTransaction();
        std::string inArena = routesInAnyOrder(router);
        arena::end();
        // Copy it out of the arena, which the next pass overwrites.
        drawn[reverse].assign(inArena.data(), inArena.size());
    }
    return { drawn[0], drawn[1] };
}

}  // namespace

TEST(Determinism, HyperedgeRerouterTerminalListsCreationOrder) {
    auto drawn = routeInBothCreationOrders([](Router *router, bool reverse) {
        std::vector<ShapeRef *> shapes = sidePinGrid(router, reverse);
        for (const auto& hyperedge : kGridHyperedges) {
            ConnEndList ends;
            for (int i : hyperedge) ends.push_back(ConnEnd(shapes[i], kPinClass));
            router->hyperedgeRerouter()->registerHyperedgeForRerouting(ends);
        }
    });
    EXPECT_EQ(drawn.first, drawn.second);
}

TEST(Determinism, HyperedgeRerouterJunctionCreationOrder) {
    auto drawn = routeInBothCreationOrders([](Router *router, bool reverse) {
        std::vector<ShapeRef *> shapes = sidePinGrid(router, reverse);
        JunctionRef *junction = new JunctionRef(router, Point(70, 70));
        std::vector<int> terminals = {0, 2, 6, 8};
        if (reverse) std::reverse(terminals.begin(), terminals.end());
        for (int i : terminals)
            new ConnRef(router, ConnEnd(shapes[i], kPinClass), ConnEnd(junction));
        router->processTransaction();
        router->hyperedgeRerouter()->registerHyperedgeForRerouting(junction);
    });
    EXPECT_EQ(drawn.first, drawn.second);
}

// ---- Hyperedge improvement --------------------------------------------------
// Hyperedge improvement, which runs at the end of each transaction, must give
// the same drawing whatever the heap layout: the same routes, and the same
// ids for the connectors it creates. The scenes are the grid above with
// improvement on (sidePinGrid() turns it off).

// Three hyperedges, each through one junction, with major improvement
// (improveHyperedgeRoutesMovingAddingAndDeletingJunctions), which creates
// connectors. Reproduces https://github.com/Aksem/adaptagrams/issues/76: the
// routes are the same, but the connectors the improver creates get their ids
// in another order. Disabled until it is fixed.
TEST(Determinism, DISABLED_HyperedgeImprovementMovingAddingAndDeletingJunctions) {
    auto drawn = routeBothWays([](Router *router) {
        std::vector<ShapeRef *> shapes = sidePinGrid(router);
        router->setRoutingOption(improveHyperedgeRoutesMovingJunctions, true);
        router->setRoutingOption(
                improveHyperedgeRoutesMovingAddingAndDeletingJunctions, true);
        for (const auto& hyperedge : kGridHyperedges) {
            JunctionRef *junction = new JunctionRef(router, Point(170, 170));
            for (int i : hyperedge)
                new ConnRef(router, ConnEnd(shapes[i], kPinClass), ConnEnd(junction));
        }
    });
    EXPECT_EQ(drawn.first, drawn.second);
}

// One hyperedge registered with the HyperedgeRerouter as a list of terminals,
// then improved by improveHyperedgeRoutesMovingJunctions (on by default).
// Reproduces https://github.com/Aksem/adaptagrams/issues/76: the route of the
// connector between the two junctions is reversed in one of the two address
// orders, so it starts at its destination junction. Disabled until it is
// fixed.
TEST(Determinism, DISABLED_HyperedgeImprovementAfterRerouting) {
    auto drawn = routeBothWays([](Router *router) {
        std::vector<ShapeRef *> shapes = sidePinGrid(router);
        router->setRoutingOption(improveHyperedgeRoutesMovingJunctions, true);
        ConnEndList ends;
        for (int i : {0, 2, 6, 8}) ends.push_back(ConnEnd(shapes[i], kPinClass));
        router->hyperedgeRerouter()->registerHyperedgeForRerouting(ends);
    });
    EXPECT_EQ(drawn.first, drawn.second);
}
