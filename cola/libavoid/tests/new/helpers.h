#ifndef ADAPTAGRAMS_HELPERS_H
#define ADAPTAGRAMS_HELPERS_H

#include <cmath>
#include <ostream>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include "libavoid/libavoid.h"


using namespace Avoid;

inline bool compare_float(double x, double y, double epsilon = 0.001f) {
    if (fabs(x - y) < epsilon)
        return true;
    return false;
}

// ---- Scenes --------------------------------------------------------------

// Adds a pin of class `pinClass` at the centre of `shape`, visible in `dirs`.
// libavoid decides whether the pin is exclusive: a pin visible in all
// directions is not, other pins are. Call setExclusive() to change it.
ShapeConnectionPin *addCentrePin(ShapeRef *shape, unsigned int pinClass,
        ConnDirFlags dirs = ConnDirNone);

// A router that aborts the transaction the first time it reports progress
// in phase `abortPhase` (a Router::TransactionPhases value), and sets
// `aborted`. Later transactions run to the end. `flags` are the RouterFlag
// values of the Router constructor.
class AbortingRouter : public Router {
public:
    AbortingRouter(unsigned int abortPhase,
            unsigned int flags = OrthogonalRouting)
        : Router(flags), m_abort_phase(abortPhase) {}

    bool aborted = false;

    bool shouldContinueTransactionWithProgress(unsigned int,
            unsigned int phaseNumber, unsigned int, double) override {
        if (phaseNumber == m_abort_phase && !aborted) {
            aborted = true;
            return false;
        }
        return true;
    }

private:
    unsigned int m_abort_phase;
};

// ---- Router state --------------------------------------------------------

// The number of vertices in `router` that hold state of an A* search
// (VertInf::aStarPendingNodes or aStarDoneNodes). A search removes what it
// added, so after processTransaction() returns there should be none. An
// entry left behind points to memory of a finished search.
size_t verticesWithSearchState(Router *router);

// ---- Printing ------------------------------------------------------------

// Significant digits that print any double exactly. Use it when routes are
// compared as strings and the comparison must not hide small differences.
const int kExactPrecision = 17;

// "(x, y)", with up to `precision` significant digits (printf %g).
std::string pointToString(const Point& p, int precision = 6);

// "(x1, y1) (x2, y2) ...", with up to `precision` significant digits.
std::string routeToString(const Polygon& route, int precision = 6);

// ---- Routes --------------------------------------------------------------

// True if both routes have the same points, within `epsilon`.
bool routesEqual(const Polygon& a, const Polygon& b, double epsilon = 0.001);

// True if every segment of `route` is horizontal or vertical.
bool isOrthogonalRoute(const Polygon& route);

// Finds `p` on `route`, either as a point of the route or inside one of its
// segments, and returns the route point just before or just after it.
// Returns false if `p` is not on the route or has no such neighbour.
bool routePointBefore(const Polygon& route, const Point& p, Point& before);
bool routePointAfter(const Polygon& route, const Point& p, Point& after);

// ---- Directions (libavoid convention: y grows downward) -----------------

// The sides of `origin` that `p` lies on, e.g. ConnDirUp | ConnDirLeft when
// `p` has smaller x and smaller y. ConnDirNone if they are the same point.
ConnDirFlags sideOf(const Point& p, const Point& origin);

// Each flag in `dirs` replaced by its opposite, e.g. Up|Left -> Down|Right.
ConnDirFlags oppositeDirs(ConnDirFlags dirs);

// The names of the flags in `dirs` joined by `sep`, e.g. "Up|Left", or
// "None". Pass an empty separator for gtest test names, which only allow
// alphanumerics and underscores.
std::string dirsToString(ConnDirFlags dirs, const std::string& sep = "|");

// ---- gtest printers ------------------------------------------------------

namespace Avoid {
    void PrintTo(const Point& p, std::ostream *os);
    void PrintTo(ConnRef *conn, std::ostream *os);
}

MATCHER_P(IsEqualToRoute, value, "equal routes") {
    std::vector<Point> actualRoute = arg->displayRoute().ps;
    if (actualRoute.size() != value.size()) {
        *result_listener << "Length of routes is not equal " << actualRoute.size() << " != " << value.size() << " (expected)";
        return false;
    }

    bool result = true;
    *result_listener << "\n";
    for (int i = 0; i < actualRoute.size(); i++) {
        if (!(compare_float(actualRoute.at(i).x, value.at(i).x) &&
              compare_float(actualRoute.at(i).y, value.at(i).y))) {
            *result_listener << "Point " << (i + 1) << ": actual (" << actualRoute.at(i).x << ", "
                             << actualRoute.at(i).y << "), expected (" << value.at(i).x << ", " << value.at(i).y
                             << ")\n";
            result = false;
        }
    }
    return result;
}

#endif //ADAPTAGRAMS_HELPERS_H
