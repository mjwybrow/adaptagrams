#include "helpers.h"

#include <algorithm>
#include <cstdio>

size_t verticesWithSearchState(Router *router)
{
    size_t count = 0;
    for (VertInf *vertex = router->vertices.connsBegin();
            vertex != router->vertices.end(); vertex = vertex->lstNext)
    {
        if (!vertex->aStarPendingNodes.empty() ||
                !vertex->aStarDoneNodes.empty())
        {
            ++count;
        }
    }
    return count;
}

std::string pointToString(const Point& p, int precision)
{
    char buf[64];
    std::snprintf(buf, sizeof buf, "(%.*g, %.*g)", precision, p.x, precision, p.y);
    return buf;
}

std::string routeToString(const Polygon& route, int precision)
{
    std::string s;
    for (size_t i = 0; i < route.size(); ++i)
    {
        if (i > 0)
        {
            s += ' ';
        }
        s += pointToString(route.ps[i], precision);
    }
    return s;
}

ShapeConnectionPin *addCentrePin(ShapeRef *shape, unsigned int pinClass,
        ConnDirFlags dirs)
{
    return new ShapeConnectionPin(shape, pinClass,
            ATTACH_POS_CENTRE, ATTACH_POS_CENTRE, true, 0.0, dirs);
}

bool routesEqual(const Polygon& a, const Polygon& b, double epsilon)
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i)
    {
        if (!compare_float(a.ps[i].x, b.ps[i].x, epsilon) ||
                !compare_float(a.ps[i].y, b.ps[i].y, epsilon))
        {
            return false;
        }
    }
    return true;
}

namespace {

const double kEps = 0.001;

bool samePoint(const Point& a, const Point& b)
{
    return compare_float(a.x, b.x, kEps) && compare_float(a.y, b.y, kEps);
}

// True if `p` lies on the segment from `a` to `b`, ends included.
bool onSegment(const Point& a, const Point& b, const Point& p)
{
    if (p.x < std::min(a.x, b.x) - kEps || p.x > std::max(a.x, b.x) + kEps ||
            p.y < std::min(a.y, b.y) - kEps || p.y > std::max(a.y, b.y) + kEps)
    {
        return false;
    }
    double length = std::hypot(b.x - a.x, b.y - a.y);
    if (length < kEps)
    {
        return samePoint(a, p);
    }
    // Distance of `p` from the line through `a` and `b`.
    double cross = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
    return std::fabs(cross) / length < kEps;
}

}  // namespace

bool isOrthogonalRoute(const Polygon& route)
{
    for (size_t i = 0; i + 1 < route.size(); ++i)
    {
        const Point& a = route.ps[i];
        const Point& b = route.ps[i + 1];
        if (!compare_float(a.x, b.x, kEps) && !compare_float(a.y, b.y, kEps))
        {
            return false;
        }
    }
    return true;
}

bool routePointBefore(const Polygon& route, const Point& p, Point& before)
{
    // The first segment that ends at, or passes through, `p`.
    for (size_t i = 0; i + 1 < route.size(); ++i)
    {
        const Point& a = route.ps[i];
        if (onSegment(a, route.ps[i + 1], p) && !samePoint(a, p))
        {
            before = a;
            return true;
        }
    }
    return false;
}

bool routePointAfter(const Polygon& route, const Point& p, Point& after)
{
    // The first segment that starts at, or passes through, `p`.
    for (size_t i = 0; i + 1 < route.size(); ++i)
    {
        const Point& b = route.ps[i + 1];
        if (onSegment(route.ps[i], b, p) && !samePoint(b, p))
        {
            after = b;
            return true;
        }
    }
    return false;
}

ConnDirFlags sideOf(const Point& p, const Point& origin)
{
    ConnDirFlags dirs = ConnDirNone;
    if (p.y < origin.y - kEps) dirs |= ConnDirUp;
    if (p.y > origin.y + kEps) dirs |= ConnDirDown;
    if (p.x < origin.x - kEps) dirs |= ConnDirLeft;
    if (p.x > origin.x + kEps) dirs |= ConnDirRight;
    return dirs;
}

ConnDirFlags oppositeDirs(ConnDirFlags dirs)
{
    ConnDirFlags result = ConnDirNone;
    if (dirs & ConnDirUp) result |= ConnDirDown;
    if (dirs & ConnDirDown) result |= ConnDirUp;
    if (dirs & ConnDirLeft) result |= ConnDirRight;
    if (dirs & ConnDirRight) result |= ConnDirLeft;
    return result;
}

std::string dirsToString(ConnDirFlags dirs, const std::string& sep)
{
    if (dirs == ConnDirNone)
    {
        return "None";
    }
    const std::pair<ConnDirFlags, const char *> names[] = {
        { ConnDirUp, "Up" }, { ConnDirDown, "Down" },
        { ConnDirLeft, "Left" }, { ConnDirRight, "Right" },
    };
    std::string s;
    for (const auto& n : names)
    {
        if (dirs & n.first)
        {
            s += (s.empty() ? "" : sep) + n.second;
        }
    }
    return s;
}

namespace Avoid {
    void PrintTo(const Point& p, std::ostream *os) {
        *os << pointToString(p);
    }

    void PrintTo(ConnRef *conn, std::ostream *os) {
        if (!conn) {
            *os << "NULL";
            return;
        }
        *os << "["<< routeToString(conn->displayRoute()) << "]";
    }
}
