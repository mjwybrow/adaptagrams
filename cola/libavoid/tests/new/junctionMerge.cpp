#include <string>

#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * JunctionRef::removeJunctionAndMergeConnectors(): a junction with exactly
 * two connectors is removed and the two connectors become one. Reading freed
 * memory is only caught when built with AddressSanitizer
 * (-DADAPTAGRAMS_SANITIZE=ON, as in CI).
 */

using namespace Avoid;

// Two shapes joined through a junction by two connectors. The merge keeps one
// connector, now from shape to shape, and deletes the other.
TEST(JunctionMerge, TwoConnectorsBecomeOne) {
    Router router(OrthogonalRouting);
    Rectangle ra(Point(0, 0), Point(40, 40));
    Rectangle rb(Point(300, 0), Point(340, 40));
    ShapeRef *a = new ShapeRef(&router, ra);
    ShapeRef *b = new ShapeRef(&router, rb);
    addCentrePin(a, 1, ConnDirAll);
    addCentrePin(b, 1, ConnDirAll);
    JunctionRef *junction = new JunctionRef(&router, Point(150, 20));
    new ConnRef(&router, ConnEnd(a, 1), ConnEnd(junction));
    new ConnRef(&router, ConnEnd(junction), ConnEnd(b, 1));
    router.processTransaction();

    ConnRef *merged = junction->removeJunctionAndMergeConnectors();
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/JunctionMerge_TwoConnectorsBecomeOne");

    ASSERT_NE(merged, nullptr);
    ASSERT_EQ(router.connRefs.size(), 1u);
    EXPECT_EQ(router.connRefs.front(), merged);
    std::pair<ConnEnd, ConnEnd> ends = merged->endpointConnEnds();
    EXPECT_EQ(ends.first.type(), ConnEndShapePin);
    EXPECT_EQ(ends.second.type(), ConnEndShapePin);
}

// A junction whose only connector has both ends on it: the junction has two
// connector ends, but they belong to one connector. The merge must not read
// memory it freed.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/78 in Debug builds
// with AddressSanitizer: the merge deletes the connector and then reads one of
// its ConnEnds (heap-use-after-free). Other builds report nothing. Disabled
// until it is fixed.
TEST(JunctionMerge, DISABLED_ConnectorWithBothEndsOnTheJunction) {
    Router router(OrthogonalRouting);
    JunctionRef *junction = new JunctionRef(&router, Point(100, 50));
    new ConnRef(&router, ConnEnd(junction), ConnEnd(junction));
    router.processTransaction();

    junction->removeJunctionAndMergeConnectors();
    router.processTransaction();
}
