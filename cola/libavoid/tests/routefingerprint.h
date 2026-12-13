/*
 * vim: ts=4 sw=4 et tw=0 wm=0
 *
 * Helpers for tests that need to compare connector routes between two runs.
 *
 * Routing must not depend on where the allocator happens to place ConnRef
 * objects (see issues #88 and #77), so a fingerprint lists every route keyed
 * by connector id and in ascending id order, never in pointer order.
 */
#ifndef ADAPTAGRAMS_LIBAVOID_TESTS_ROUTEFINGERPRINT_H
#define ADAPTAGRAMS_LIBAVOID_TESTS_ROUTEFINGERPRINT_H

#include "libavoid/libavoid.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace RouteFingerprint
{

// Coordinates are rounded to 0.001; the last bits of a double are not
// meaningful for routing decisions.
inline std::string pointKey(const Avoid::Point &point)
{
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "%.3f,%.3f", point.x, point.y);
    return std::string(buffer);
}

// "id|(x,y) (x,y) ..." for one connector's display route.
inline std::string connectorKey(Avoid::ConnRef *conn)
{
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%u|", conn->id());

    std::string key(buffer);
    const Avoid::PolyLine &route = conn->displayRoute();
    for (size_t i = 0; i < route.size(); ++i)
    {
        if (i)
        {
            key += ' ';
        }
        key += pointKey(route.ps[i]);
    }
    return key;
}

struct ConnRefById
{
    bool operator()(const Avoid::ConnRef *lhs, const Avoid::ConnRef *rhs) const
    {
        return lhs->id() < rhs->id();
    }
};

inline std::vector<Avoid::ConnRef *> sortedById(
        const std::vector<Avoid::ConnRef *> &conns)
{
    std::vector<Avoid::ConnRef *> sorted(conns);
    std::sort(sorted.begin(), sorted.end(), ConnRefById());
    return sorted;
}

// One line per connector, in ascending connector id order.
inline std::string routesKey(const std::vector<Avoid::ConnRef *> &conns)
{
    const std::vector<Avoid::ConnRef *> sorted = sortedById(conns);

    std::string key;
    for (size_t i = 0; i < sorted.size(); ++i)
    {
        if (i)
        {
            key += '\n';
        }
        key += connectorKey(sorted[i]);
    }
    return key;
}

// Ids of the connectors whose routes differ between the two sets.  Either
// vector may be missing a connector, so the ids are merged rather than
// compared by position.
inline std::vector<unsigned int> differingConnectors(
        const std::vector<Avoid::ConnRef *> &left,
        const std::vector<Avoid::ConnRef *> &right)
{
    const std::vector<Avoid::ConnRef *> sortedLeft = sortedById(left);
    const std::vector<Avoid::ConnRef *> sortedRight = sortedById(right);

    std::vector<unsigned int> differing;
    size_t i = 0, j = 0;
    while ((i < sortedLeft.size()) || (j < sortedRight.size()))
    {
        if ((j >= sortedRight.size()) ||
                ((i < sortedLeft.size()) &&
                 (sortedLeft[i]->id() < sortedRight[j]->id())))
        {
            differing.push_back(sortedLeft[i]->id());
            ++i;
        }
        else if ((i >= sortedLeft.size()) ||
                (sortedRight[j]->id() < sortedLeft[i]->id()))
        {
            differing.push_back(sortedRight[j]->id());
            ++j;
        }
        else
        {
            if (connectorKey(sortedLeft[i]) != connectorKey(sortedRight[j]))
            {
                differing.push_back(sortedLeft[i]->id());
            }
            ++i;
            ++j;
        }
    }
    return differing;
}

// Prints one line per route, ordered by connector id, so that two runs can be
// compared by eye or with a diff.
inline void printRoutes(const std::vector<Avoid::ConnRef *> &conns)
{
    const std::vector<Avoid::ConnRef *> sorted = sortedById(conns);
    for (size_t i = 0; i < sorted.size(); ++i)
    {
        printf("  %s\n", connectorKey(sorted[i]).c_str());
    }
}

} // namespace RouteFingerprint

#endif
