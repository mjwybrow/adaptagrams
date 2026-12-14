// Scenes shared by the tests in cola/libavoid/tests/ and the benchmarks in
// cola/libavoid/benchmarks/, so that both route the same input.
//
// Each function creates a router, sets its routing parameters and options,
// and adds the scene's shapes, junctions and connectors. It does not call
// processTransaction(): the caller routes the scene and deletes the router.

#ifndef AVOID_TEST_SCENES_H
#define AVOID_TEST_SCENES_H

#include "libavoid/libavoid.h"

namespace AvoidScenes {

// 397 shapes and 558 orthogonal connectors between points. The same
// diagram as reallySlowRouting(), with more routing options set.
Avoid::Router *performance01(void);

// 52 shapes, 43 junctions and 140 orthogonal connectors, some of them
// between junctions, in a router made for polyline and orthogonal routing.
Avoid::Router *slowRouting(void);

// 397 shapes and 558 orthogonal connectors between points.
Avoid::Router *reallySlowRouting(void);

}

#endif
