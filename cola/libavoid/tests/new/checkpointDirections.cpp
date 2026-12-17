#include <algorithm>
#include <memory>
#include <ostream>
#include <string>
#include <vector>
#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * Test that checkpoint arrival/departure directions follow the same
 * convention as the rest of libavoid (e.g. ShapeConnectionPin visibility
 * directions), where x grows to the right and y grows downward:
 *
 *   ConnDirUp    - smaller y (the top of the screen)    ConnDirLeft  - smaller x
 *   ConnDirDown  - larger y  (the bottom of the screen) ConnDirRight - larger x
 *
 * - arrivalDirections:   the side of the checkpoint the route comes in from.
 * - departureDirections: the side of the checkpoint the route leaves towards.
 *
 * All four directions are covered, singly and combined, in orthogonal and
 * polyline routing. Regression test for Up/Down being swapped:
 * https://github.com/Aksem/adaptagrams/issues/36
 */

using namespace Avoid;

namespace {

enum class DirKind { Arrival, Departure };

const Point kCheckpoint(200, 200);

// True if `p` lies on the side of `cp` opposite to every flag in `dir`.
bool onOppositeSide(const Point& p, const Point& cp, ConnDirFlags dir)
{
    ConnDirFlags wanted = oppositeDirs(dir);
    return (sideOf(p, cp) & wanted) == wanted;
}

std::string kindName(DirKind kind)
{
    return kind == DirKind::Arrival ? "Arrival" : "Departure";
}

std::string pointToTestName(const Point& p)
{
    return std::to_string((int) p.x) + "x" + std::to_string((int) p.y);
}

// Fails the current test if the route's neighbour of `cp` on the `kind` side
// is not on one of the sides in `dir`.
void expectNeighbourOnSide(const Polygon& route, const Point& cp, DirKind kind,
        ConnDirFlags dir)
{
    Point neighbour;
    bool found = (kind == DirKind::Arrival) ?
            routePointBefore(route, cp, neighbour) :
            routePointAfter(route, cp, neighbour);
    if (!found)
    {
        ADD_FAILURE() << "Checkpoint not found on route: " << routeToString(route);
        return;
    }
    ConnDirFlags side = sideOf(neighbour, cp);
    EXPECT_TRUE(side & dir)
        << kindName(kind) << " side is " << dirsToString(side) << ", expected "
        << dirsToString(dir) << ". Route: " << routeToString(route);
}

// Fails the current test unless the router found a route for `conn` and, in
// orthogonal mode, that route only has horizontal and vertical segments.
// Without a route, the router falls back to a straight line between the
// points it could not connect, which can still touch the checkpoint.
void expectValidRoute(ConnRef *conn)
{
    EXPECT_TRUE(conn->hasValidRoute())
        << "No valid route: " << routeToString(conn->displayRoute());
    if (conn->routingType() == ConnType_Orthogonal)
    {
        EXPECT_TRUE(isOrthogonalRoute(conn->displayRoute()))
            << "Route has a diagonal segment: " << routeToString(conn->displayRoute());
    }
}

// The unit vector from a point towards its side `dir`, one of ConnDirUp,
// ConnDirDown, ConnDirLeft and ConnDirRight.
Point unitTowards(ConnDirFlags dir)
{
    switch (dir)
    {
        case ConnDirUp: return Point(0, -1);
        case ConnDirDown: return Point(0, 1);
        case ConnDirLeft: return Point(-1, 0);
        case ConnDirRight: return Point(1, 0);
        default:
            ADD_FAILURE() << "Not a single side: " << dirsToString(dir);
            return Point(0, 0);
    }
}

// Adds to `markers` an arrow for each side in `dirs`, pointing the way the
// route has to go: for arrival, from that side into `cp`; for departure, from
// `cp` out towards that side. With several sides in `dirs`, the route has to
// use only one of them, so the other arrows can lie off the route.
// outputDiagramSVG() doesn't draw checkpoints, so without the arrows the SVG
// shows neither where the checkpoint is nor which sides were requested.
void addDirectionMarkers(LineReps& markers, const Point& cp, DirKind kind,
        ConnDirFlags dirs)
{
    const double length = 40;
    const double head = 8;
    for (ConnDirFlags side : { ConnDirUp, ConnDirDown, ConnDirLeft, ConnDirRight })
    {
        if (!(dirs & side))
        {
            continue;
        }
        Point u = unitTowards(side);
        Point outer(cp.x + length * u.x, cp.y + length * u.y);
        bool arrival = (kind == DirKind::Arrival);
        Point from = arrival ? outer : cp;
        Point to = arrival ? cp : outer;
        // The direction of travel, and the two strokes of the arrowhead at
        // `to`, each 45 degrees off the shaft.
        double dx = arrival ? -u.x : u.x;
        double dy = arrival ? -u.y : u.y;
        markers.push_back({ from, to });
        markers.push_back({ to, Point(to.x - head * (dx + dy), to.y - head * (dy - dx)) });
        markers.push_back({ to, Point(to.x - head * (dx - dy), to.y - head * (dy + dx)) });
    }
}

// Writes the diagram of `router`, with `markers`, to an SVG file named after
// the running test: its full gtest name with each '/' replaced by '_', e.g.
// CheckpointDirectionsTests_CheckpointDirections_RouteUsesRequestedSideOfCheckpoint_ArrivalUp_src0x0_dst400x400.
// The full name keeps the instantiation prefix and the parameter name, so
// every case gets its own file and the file name is what --gtest_filter
// matches. A '/' left in it would put the file in a directory that doesn't
// exist, and outputDiagramSVG() skips a file it can't open without an error.
// The rest of the test names in this file are letters, digits and '_'.
void writeSvg(Router *router, LineReps *markers = nullptr)
{
    const ::testing::TestInfo *info =
            ::testing::UnitTest::GetInstance()->current_test_info();
    std::string name = std::string(info->test_suite_name()) + "_" + info->name();
    std::replace(name.begin(), name.end(), '/', '_');
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/" + name, markers);
}

// One checkpoint with either the arrival or the departure direction
// restricted to `dir`; the other one is ConnDirAll.
struct CheckpointDirParam
{
    DirKind kind;
    ConnDirFlags dir;
    Point src;
    Point dst;
};

void PrintTo(const CheckpointDirParam& p, std::ostream *os)
{
    *os << kindName(p.kind) << " " << dirsToString(p.dir) << ", src "
        << pointToString(p.src) << ", dst " << pointToString(p.dst);
}

// One checkpoint with both the arrival and the departure direction restricted.
struct CheckpointBothDirsParam
{
    ConnDirFlags arrival;
    ConnDirFlags departure;
    Point src;
    Point dst;
};

void PrintTo(const CheckpointBothDirsParam& p, std::ostream *os)
{
    *os << "arrival " << dirsToString(p.arrival) << ", departure "
        << dirsToString(p.departure) << ", src " << pointToString(p.src)
        << ", dst " << pointToString(p.dst);
}

}  // namespace

class CheckpointDirections : public ::testing::TestWithParam<CheckpointDirParam> {
};

TEST_P(CheckpointDirections, RouteUsesRequestedSideOfCheckpoint) {
    const CheckpointDirParam& p = GetParam();

    auto router = std::unique_ptr<Router>(new Router(OrthogonalRouting));
    ConnRef *conn = new ConnRef(router.get(), ConnEnd(p.src), ConnEnd(p.dst));

    std::vector<Checkpoint> checkpoints;
    if (p.kind == DirKind::Arrival)
    {
        checkpoints.push_back(Checkpoint(kCheckpoint, p.dir, ConnDirAll));
    }
    else
    {
        checkpoints.push_back(Checkpoint(kCheckpoint, ConnDirAll, p.dir));
    }
    conn->setRoutingCheckpoints(checkpoints);
    router->processTransaction();
    LineReps markers;
    addDirectionMarkers(markers, kCheckpoint, p.kind, p.dir);
    writeSvg(router.get(), &markers);

    expectValidRoute(conn);
    expectNeighbourOnSide(conn->displayRoute(), kCheckpoint, p.kind, p.dir);
}

// Source and target on opposite corners around the checkpoint (200, 200).
// The first pair is the scenario from the issue #36.
static std::vector<CheckpointDirParam> checkpointDirCases()
{
    const std::vector<std::pair<Point, Point>> endpoints = {
        { Point(400, 400), Point(0, 0) },
        { Point(0, 0), Point(400, 400) },
        { Point(400, 0), Point(0, 400) },
        { Point(0, 400), Point(400, 0) },
    };
    const ConnDirFlags dirs[] = {
        ConnDirUp, ConnDirDown, ConnDirLeft, ConnDirRight,
        // Combined flags: the route may use either side.
        ConnDirUp | ConnDirLeft, ConnDirUp | ConnDirRight,
        ConnDirDown | ConnDirLeft, ConnDirDown | ConnDirRight,
    };

    // Only one direction of the checkpoint is restricted; the other leg of
    // the route may leave or arrive from any side, including the restricted
    // one. E.g. with arrival Up and the target above the checkpoint, the
    // route comes down into the checkpoint and goes straight back up. The
    // checkpoint is then a point in the middle of a straight segment, and
    // route simplification removes it, which is a separate limitation. So
    // the free end must lie on the side opposite to `dir`: the target for
    // arrival, the source for departure.
    std::vector<CheckpointDirParam> cases;
    for (ConnDirFlags dir : dirs)
    {
        for (const auto& e : endpoints)
        {
            if (onOppositeSide(e.second, kCheckpoint, dir))
            {
                cases.push_back({ DirKind::Arrival, dir, e.first, e.second });
            }
            if (onOppositeSide(e.first, kCheckpoint, dir))
            {
                cases.push_back({ DirKind::Departure, dir, e.first, e.second });
            }
        }
    }
    return cases;
}

INSTANTIATE_TEST_SUITE_P(
    CheckpointDirectionsTests,
    CheckpointDirections,
    ::testing::ValuesIn(checkpointDirCases()),
    [](const ::testing::TestParamInfo<CheckpointDirParam>& info) {
        const CheckpointDirParam& p = info.param;
        return kindName(p.kind) + dirsToString(p.dir, "") +
                "_src" + pointToTestName(p.src) + "_dst" + pointToTestName(p.dst);
    }
);

// Arrival and departure both restricted on the same checkpoint. Each pair of
// directions turns at the checkpoint or goes straight through it, never back.
class CheckpointBothDirections
    : public ::testing::TestWithParam<CheckpointBothDirsParam> {
};

TEST_P(CheckpointBothDirections, RouteUsesRequestedSidesOfCheckpoint) {
    const CheckpointBothDirsParam& p = GetParam();

    auto router = std::unique_ptr<Router>(new Router(OrthogonalRouting));
    ConnRef *conn = new ConnRef(router.get(), ConnEnd(p.src), ConnEnd(p.dst));
    std::vector<Checkpoint> checkpoints = {
        Checkpoint(kCheckpoint, p.arrival, p.departure)
    };
    conn->setRoutingCheckpoints(checkpoints);
    router->processTransaction();
    LineReps markers;
    addDirectionMarkers(markers, kCheckpoint, DirKind::Arrival, p.arrival);
    addDirectionMarkers(markers, kCheckpoint, DirKind::Departure, p.departure);
    writeSvg(router.get(), &markers);

    expectValidRoute(conn);
    Polygon route = conn->displayRoute();
    expectNeighbourOnSide(route, kCheckpoint, DirKind::Arrival, p.arrival);
    expectNeighbourOnSide(route, kCheckpoint, DirKind::Departure, p.departure);
}

INSTANTIATE_TEST_SUITE_P(
    CheckpointBothDirectionsTests,
    CheckpointBothDirections,
    ::testing::Values(
        CheckpointBothDirsParam{ ConnDirRight, ConnDirLeft, Point(400, 400), Point(0, 0) },
        CheckpointBothDirsParam{ ConnDirDown, ConnDirUp, Point(400, 400), Point(0, 0) },
        CheckpointBothDirsParam{ ConnDirLeft, ConnDirUp, Point(400, 400), Point(0, 0) },
        CheckpointBothDirsParam{ ConnDirUp, ConnDirLeft, Point(400, 400), Point(0, 0) },
        CheckpointBothDirsParam{ ConnDirLeft, ConnDirRight, Point(0, 400), Point(400, 0) },
        CheckpointBothDirsParam{ ConnDirDown, ConnDirUp, Point(0, 400), Point(400, 0) },
        CheckpointBothDirsParam{ ConnDirRight, ConnDirUp, Point(0, 400), Point(400, 0) },
        CheckpointBothDirsParam{ ConnDirUp, ConnDirRight, Point(0, 400), Point(400, 0) }),
    [](const ::testing::TestParamInfo<CheckpointBothDirsParam>& info) {
        const CheckpointBothDirsParam& p = info.param;
        return "Arrival" + dirsToString(p.arrival, "") + "Departure" + dirsToString(p.departure, "") +
                "_src" + pointToTestName(p.src) + "_dst" + pointToTestName(p.dst);
    }
);

// Polyline routing applies checkpoint directions the same way, by disabling
// visibility edges of the checkpoint vertex. Both endpoints are on the side
// opposite to the requested direction, so the route has to use a corner of
// the shape placed on the requested side of the checkpoint.
class CheckpointDirectionsPolyLine
    : public ::testing::TestWithParam<CheckpointDirParam> {
};

// The geometry is described for ConnDirUp and rotated around the checkpoint
// (200, 200) so that "up" points towards `dir`.
static Point rotateFromUp(const Point& p, ConnDirFlags dir)
{
    switch (dir)
    {
        case ConnDirUp: return p;
        case ConnDirDown: return Point(p.x, 400 - p.y);
        case ConnDirLeft: return Point(p.y, p.x);
        case ConnDirRight: return Point(400 - p.y, p.x);
        default:
            ADD_FAILURE() << "Unsupported direction " << dirsToString(dir);
            return p;
    }
}

TEST_P(CheckpointDirectionsPolyLine, RouteUsesRequestedSideOfCheckpoint) {
    const CheckpointDirParam& p = GetParam();

    Point c1 = rotateFromUp(Point(150, 50), p.dir);
    Point c2 = rotateFromUp(Point(250, 100), p.dir);

    auto router = std::unique_ptr<Router>(new Router(PolyLineRouting));
    Rectangle rect(Point(std::min(c1.x, c2.x), std::min(c1.y, c2.y)),
            Point(std::max(c1.x, c2.x), std::max(c1.y, c2.y)));
    new ShapeRef(router.get(), rect, 1);
    ConnRef *conn = new ConnRef(router.get(), ConnEnd(p.src), ConnEnd(p.dst));

    std::vector<Checkpoint> checkpoints;
    if (p.kind == DirKind::Arrival)
    {
        checkpoints.push_back(Checkpoint(kCheckpoint, p.dir, ConnDirAll));
    }
    else
    {
        checkpoints.push_back(Checkpoint(kCheckpoint, ConnDirAll, p.dir));
    }
    conn->setRoutingCheckpoints(checkpoints);
    router->processTransaction();
    LineReps markers;
    addDirectionMarkers(markers, kCheckpoint, p.kind, p.dir);
    writeSvg(router.get(), &markers);

    expectValidRoute(conn);
    expectNeighbourOnSide(conn->displayRoute(), kCheckpoint, p.kind, p.dir);
}

static std::vector<CheckpointDirParam> polyLineCases()
{
    std::vector<CheckpointDirParam> cases;
    for (DirKind kind : { DirKind::Arrival, DirKind::Departure })
    {
        for (ConnDirFlags dir : { ConnDirUp, ConnDirDown, ConnDirLeft, ConnDirRight })
        {
            cases.push_back({ kind, dir, rotateFromUp(Point(400, 400), dir),
                    rotateFromUp(Point(0, 400), dir) });
        }
    }
    return cases;
}

INSTANTIATE_TEST_SUITE_P(
    CheckpointDirectionsPolyLineTests,
    CheckpointDirectionsPolyLine,
    ::testing::ValuesIn(polyLineCases()),
    [](const ::testing::TestParamInfo<CheckpointDirParam>& info) {
        return kindName(info.param.kind) + dirsToString(info.param.dir, "");
    }
);

// Control: a ShapeConnectionPin with ConnDirUp makes the route leave the
// shape towards smaller y. Checkpoints should follow the same convention.
TEST(CheckpointDirectionsControl, PinConnDirUpLeavesTowardsSmallerY) {
    auto router = std::unique_ptr<Router>(new Router(OrthogonalRouting));
    Rectangle rect(Point(150, 150), Point(250, 250));
    ShapeRef *shape = new ShapeRef(router.get(), rect, 1);
    addCentrePin(shape, 1, ConnDirUp);
    ConnRef *conn = new ConnRef(router.get(), ConnEnd(shape, 1), ConnEnd(Point(400, 400)));
    router->processTransaction();
    writeSvg(router.get());

    Polygon route = conn->displayRoute();
    ASSERT_GE(route.size(), 2u);
    EXPECT_LT(route.ps[1].y, route.ps[0].y) << routeToString(route);
}

// ---- Nothing beyond the checkpoint -----------------------------------------
// A checkpoint direction that points to a side where no shape or connector
// point lies beyond the checkpoint: the source and the target both lie on
// the opposite side. The route must still leave (or arrive) on the requested
// side, turning beyond the checkpoint. Each direction is tested for arrival
// and departure, with nothing beyond the checkpoint and, as a control, with
// a small shape beyond it, 100 away, which gives the route a place to turn.

namespace {

struct BeyondParam
{
    DirKind kind;
    ConnDirFlags dir;
    bool shapeBeyond;
};

void PrintTo(const BeyondParam& p, std::ostream *os)
{
    *os << kindName(p.kind) << dirsToString(p.dir)
        << (p.shapeBeyond ? " with a shape beyond" : "");
}

std::vector<BeyondParam> beyondCases(bool shapeBeyond)
{
    std::vector<BeyondParam> cases;
    for (DirKind kind : { DirKind::Arrival, DirKind::Departure })
    {
        for (ConnDirFlags dir : { ConnDirUp, ConnDirDown, ConnDirLeft, ConnDirRight })
        {
            cases.push_back({ kind, dir, shapeBeyond });
        }
    }
    return cases;
}

std::string beyondName(const ::testing::TestParamInfo<BeyondParam>& info)
{
    return kindName(info.param.kind) + dirsToString(info.param.dir, "");
}

}  // namespace

class CheckpointDirectionBeyondOutermostPoint
    : public ::testing::TestWithParam<BeyondParam> {
};

TEST_P(CheckpointDirectionBeyondOutermostPoint, RouteUsesRequestedSideOfCheckpoint) {
    const BeyondParam& p = GetParam();
    // The source and the target lie 200 from the checkpoint on the side
    // opposite to `dir`, 200 to either side of the line through it.
    Point u = unitTowards(p.dir);
    Point back(kCheckpoint.x - 200 * u.x, kCheckpoint.y - 200 * u.y);
    Point across(u.y, u.x);
    Point src(back.x - 200 * across.x, back.y - 200 * across.y);
    Point dst(back.x + 200 * across.x, back.y + 200 * across.y);

    auto router = std::unique_ptr<Router>(new Router(OrthogonalRouting));
    if (p.shapeBeyond)
    {
        Point c(kCheckpoint.x + 100 * u.x, kCheckpoint.y + 100 * u.y);
        Rectangle rect(Point(c.x - 10, c.y - 10), Point(c.x + 10, c.y + 10));
        new ShapeRef(router.get(), rect);
    }
    ConnRef *conn = new ConnRef(router.get(), ConnEnd(src), ConnEnd(dst));
    if (p.kind == DirKind::Arrival)
    {
        conn->setRoutingCheckpoints({ Checkpoint(kCheckpoint, p.dir, ConnDirAll) });
    }
    else
    {
        conn->setRoutingCheckpoints({ Checkpoint(kCheckpoint, ConnDirAll, p.dir) });
    }
    router->processTransaction();
    LineReps markers;
    addDirectionMarkers(markers, kCheckpoint, p.kind, p.dir);
    writeSvg(router.get(), &markers);

    expectValidRoute(conn);
    expectNeighbourOnSide(conn->displayRoute(), kCheckpoint, p.kind, p.dir);
}

INSTANTIATE_TEST_SUITE_P(ShapeBeyond, CheckpointDirectionBeyondOutermostPoint,
        ::testing::ValuesIn(beyondCases(true)), beyondName);

// Reproduces https://github.com/Aksem/adaptagrams/issues/75: departing toward
// the empty side gives an invalid route that ends in a diagonal segment, and
// arriving from it skips the checkpoint while the route reports valid.
// Disabled until it is fixed.
INSTANTIATE_TEST_SUITE_P(DISABLED_NothingBeyond, CheckpointDirectionBeyondOutermostPoint,
        ::testing::ValuesIn(beyondCases(false)), beyondName);
