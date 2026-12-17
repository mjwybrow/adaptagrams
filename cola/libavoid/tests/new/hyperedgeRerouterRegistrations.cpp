#include <algorithm>
#include <string>
#include <vector>

#include "libavoid/libavoid.h"
#include "gtest/gtest.h"
#include "helpers.h"
/*
 * Registrations with the HyperedgeRerouter that can't be rerouted
 * (https://github.com/Aksem/adaptagrams/issues/47).
 * Use after free is only caught when built with AddressSanitizer.
 * */

using namespace Avoid;

class HyperedgeRerouterRegistrations : public ::testing::Test {
protected:
    void SetUp() override {
        router = new Router(OrthogonalRouting);
        rerouter = router->hyperedgeRerouter();
        // The rerouter can put a junction on a terminal, and improving such a
        // hyperedge leaks tree nodes
        // (https://github.com/Aksem/adaptagrams/issues/50). These tests are
        // about registrations, so leave improvement out.
        router->setRoutingOption(improveHyperedgeRoutesMovingJunctions, false);
        const double pos[4][2] = {{0, 80}, {300, 0}, {300, 160}, {300, 300}};
        for (int i = 0; i < 4; ++i) {
            Rectangle rect(Point(pos[i][0], pos[i][1]),
                    Point(pos[i][0] + 40, pos[i][1] + 40));
            shapes[i] = new ShapeRef(router, rect);
            addCentrePin(shapes[i], 1, ConnDirAll);
        }
    }

    void TearDown() override {
        delete router;
    }

    // One hyperedge over all four shapes: two junctions, five connectors.
    void addHyperedge() {
        j1 = new JunctionRef(router, Point(150, 100));
        j2 = new JunctionRef(router, Point(160, 100));
        new ConnRef(router, ConnEnd(shapes[0], 1), ConnEnd(j1));
        new ConnRef(router, ConnEnd(j1), ConnEnd(j2));
        new ConnRef(router, ConnEnd(j2), ConnEnd(shapes[1], 1));
        new ConnRef(router, ConnEnd(j2), ConnEnd(shapes[2], 1));
        new ConnRef(router, ConnEnd(j1), ConnEnd(shapes[3], 1));
    }

    // The first `count` shapes as terminals; the last one with `lastPinClass`.
    ConnEndList terminals(int count, unsigned int lastPinClass = 1) {
        ConnEndList result;
        for (int i = 0; i < count; ++i) {
            result.push_back(ConnEnd(shapes[i],
                    i == count - 1 ? lastPinClass : 1));
        }
        return result;
    }

    // processTransaction(), returning what it printed to stderr.
    std::string process() {
        testing::internal::CaptureStderr();
        router->processTransaction();
        return testing::internal::GetCapturedStderr();
    }

    bool inScene(const ConnRef *conn) const {
        return std::find(router->connRefs.begin(), router->connRefs.end(),
                conn) != router->connRefs.end();
    }

    static bool isEmpty(const HyperedgeNewAndDeletedObjectLists& lists) {
        return lists.newJunctionList.empty() &&
                lists.deletedJunctionList.empty() &&
                lists.newConnectorList.empty() &&
                lists.deletedConnectorList.empty();
    }

    Router *router;
    HyperedgeRerouter *rerouter;
    ShapeRef *shapes[4];
    JunctionRef *j1 = nullptr;
    JunctionRef *j2 = nullptr;
};

// ---- Terminals: connectors of the new hyperedge are attached to them ------
// Bug: the connectors of a hyperedge registered as terminals were not
// attached to the terminals.

TEST_F(HyperedgeRerouterRegistrations, TerminalsAreAttachedToTheNewConnectors) {
    router->processTransaction();
    size_t index = rerouter->registerHyperedgeForRerouting(terminals(4));
    std::string err = process();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HyperedgeRerouterRegistrations_TerminalsAreAttachedToTheNewConnectors");

    EXPECT_EQ(err.find("uninitialised"), std::string::npos) << err;
    HyperedgeNewAndDeletedObjectLists lists =
            rerouter->newAndDeletedObjectLists(index);
    EXPECT_TRUE(lists.deletedConnectorList.empty());
    ASSERT_FALSE(lists.newConnectorList.empty());

    // Each shape is the end of exactly one new connector, and every other
    // end is a junction.
    std::vector<ShapeRef *> attached;
    for (ConnRef *conn : lists.newConnectorList) {
        std::pair<ConnEnd, ConnEnd> ends = conn->endpointConnEnds();
        for (const ConnEnd *end : {&ends.first, &ends.second}) {
            if (end->type() == ConnEndShapePin) {
                EXPECT_EQ(end->pinClassId(), 1u);
                attached.push_back(end->shape());
            } else {
                EXPECT_EQ(end->type(), ConnEndJunction);
            }
        }
    }
    std::sort(attached.begin(), attached.end());
    std::vector<ShapeRef *> expected(shapes, shapes + 4);
    std::sort(expected.begin(), expected.end());
    EXPECT_EQ(attached, expected);
}

// ---- Invalid hyperedge: its connectors are routed as normal ones ----------

TEST_F(HyperedgeRerouterRegistrations, InvalidHyperedgeConnectorsAreRouted) {
    // Two connectors on one junction: not a hyperedge.
    JunctionRef *junction = new JunctionRef(router, Point(150, 100));
    new ConnRef(router, ConnEnd(shapes[0], 1), ConnEnd(junction));
    ConnRef *conn = new ConnRef(router, ConnEnd(junction), ConnEnd(shapes[1], 1));
    router->processTransaction();
    router->moveShape(shapes[1], 0, 200);
    size_t index = rerouter->registerHyperedgeForRerouting(junction);
    std::string err = process();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HyperedgeRerouterRegistrations_InvalidHyperedgeConnectorsAreRouted");

    EXPECT_NE(err.find("is invalid and will be ignored"), std::string::npos) << err;
    EXPECT_TRUE(isEmpty(rerouter->newAndDeletedObjectLists(index)));
    // The connector follows the shape (its centre is at y = 220).
    EXPECT_TRUE(compare_float(conn->displayRoute().ps.back().y, 220))
            << routeToString(conn->displayRoute());
}

// ---- Deleted objects: a registration whose junction or shape is deleted ---
// before the transaction is ignored (and must not use freed memory).

TEST_F(HyperedgeRerouterRegistrations, DeletedRootJunctionIsIgnored) {
    addHyperedge();
    router->processTransaction();
    size_t index = rerouter->registerHyperedgeForRerouting(j1);
    router->deleteJunction(j1);
    std::string err = process();

    EXPECT_NE(err.find("deleted before the transaction"), std::string::npos) << err;
    EXPECT_TRUE(isEmpty(rerouter->newAndDeletedObjectLists(index)));
}

TEST_F(HyperedgeRerouterRegistrations, DeletedTerminalShapeIsIgnored) {
    router->processTransaction();
    size_t index = rerouter->registerHyperedgeForRerouting(terminals(4));
    router->deleteShape(shapes[3]);
    std::string err = process();

    EXPECT_NE(err.find("deleted before the transaction"), std::string::npos) << err;
    EXPECT_TRUE(isEmpty(rerouter->newAndDeletedObjectLists(index)));
}

TEST_F(HyperedgeRerouterRegistrations, OtherRegistrationsSurviveADeletedOne) {
    addHyperedge();
    router->processTransaction();
    // A shape that only the dropped registration uses.
    Rectangle rect(Point(500, 100), Point(540, 140));
    ShapeRef *extra = new ShapeRef(router, rect);
    addCentrePin(extra, 1, ConnDirAll);
    router->processTransaction();
    ConnEndList droppedTerminals = terminals(2);
    droppedTerminals.push_back(ConnEnd(extra, 1));
    size_t dropped = rerouter->registerHyperedgeForRerouting(droppedTerminals);
    size_t kept = rerouter->registerHyperedgeForRerouting(j1);
    router->deleteShape(extra);
    std::string err = process();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HyperedgeRerouterRegistrations_OtherRegistrationsSurviveADeletedOne");

    EXPECT_TRUE(isEmpty(rerouter->newAndDeletedObjectLists(dropped)));
    EXPECT_FALSE(isEmpty(rerouter->newAndDeletedObjectLists(kept)));
}

TEST_F(HyperedgeRerouterRegistrations, DeletedNonRootJunctionDoesNotCrash) {
    addHyperedge();
    router->processTransaction();
    rerouter->registerHyperedgeForRerouting(j1);
    router->deleteJunction(j2);
    process();
}

TEST_F(HyperedgeRerouterRegistrations, DeletedConnectorDoesNotCrash) {
    addHyperedge();
    ConnRef *extra = new ConnRef(router, ConnEnd(shapes[0], 1), ConnEnd(j1));
    router->processTransaction();
    rerouter->registerHyperedgeForRerouting(j1);
    router->deleteConnector(extra);
    process();
}

// ---- Registered twice: the hyperedge is rerouted once ---------------------

TEST_F(HyperedgeRerouterRegistrations, HyperedgeRegisteredTwiceIsReroutedOnce) {
    addHyperedge();
    router->processTransaction();
    size_t first = rerouter->registerHyperedgeForRerouting(j1);
    size_t second = rerouter->registerHyperedgeForRerouting(j2);
    std::string err = process();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HyperedgeRerouterRegistrations_HyperedgeRegisteredTwiceIsReroutedOnce");

    EXPECT_NE(err.find("already registered"), std::string::npos) << err;
    EXPECT_FALSE(isEmpty(rerouter->newAndDeletedObjectLists(first)));
    EXPECT_TRUE(isEmpty(rerouter->newAndDeletedObjectLists(second)));
}

TEST_F(HyperedgeRerouterRegistrations, SameJunctionRegisteredTwiceIsReroutedOnce) {
    addHyperedge();
    router->processTransaction();
    size_t first = rerouter->registerHyperedgeForRerouting(j1);
    size_t second = rerouter->registerHyperedgeForRerouting(j1);
    process();

    EXPECT_FALSE(isEmpty(rerouter->newAndDeletedObjectLists(first)));
    EXPECT_TRUE(isEmpty(rerouter->newAndDeletedObjectLists(second)));
}

// ---- Few terminals: fewer than 3 terminals are invalid and ignored --------

class HyperedgeRerouterTerminalCount
        : public HyperedgeRerouterRegistrations,
          public ::testing::WithParamInterface<int> {};

TEST_P(HyperedgeRerouterTerminalCount, FewTerminalsAreInvalid) {
    router->processTransaction();
    size_t index = rerouter->registerHyperedgeForRerouting(terminals(GetParam()));
    std::string err = process();
    router->outputDiagramSVG(IMAGE_OUTPUT_PATH "output/HyperedgeRerouterTerminalCount_FewTerminalsAreInvalid-" + std::to_string(GetParam()));

    EXPECT_NE(err.find("is invalid and will be ignored"), std::string::npos) << err;
    EXPECT_TRUE(isEmpty(rerouter->newAndDeletedObjectLists(index)));
}

INSTANTIATE_TEST_SUITE_P(Counts, HyperedgeRerouterTerminalCount,
        ::testing::Values(0, 1, 2));

// ---- Caller error: a terminal on a pin class its shape doesn't have -------

using HyperedgeRerouterRegistrationsDeathTest = HyperedgeRerouterRegistrations;

TEST_F(HyperedgeRerouterRegistrationsDeathTest, TerminalOnMissingPinClass) {
    router->processTransaction();
    size_t index = rerouter->registerHyperedgeForRerouting(terminals(4, 7));
#ifndef NDEBUG
    EXPECT_DEATH(router->processTransaction(), "maybeNewVertex.second != nullptr");
#else
    std::string err = process();
    EXPECT_NE(err.find("no usable connection pin of class 7"), std::string::npos) << err;
    EXPECT_TRUE(isEmpty(rerouter->newAndDeletedObjectLists(index)));
#endif
    (void) index;
}

// ---- Two connectors of a junction to the same pin -------------------------
// A hyperedge registered through its junction, where two of the junction's
// connectors end at the same pin of shape A and the third at shape B. Nothing
// in the API forbids this, and with a non-exclusive pin normal routing
// connects both (an exclusive pin takes only one of them, with a warning).
// Rerouting must complete and keep both shapes connected: every new
// connector has a route of at least two points, none runs from a junction to
// itself, and both A and B are the end of a new connector. With an exclusive
// pin and with a non-exclusive one. Improvement is off, as in the tests
// above.
//
// Reproduces https://github.com/Aksem/adaptagrams/issues/93: Debug builds fail
// `currVert != nullptr` in
// MinimumTerminalSpanningTree::buildHyperedgeTreeToRoot(); Release builds warn
// that a ConnEnd is uninitialised and write a connector with a route of no
// points. Disabled until it is fixed.

class HyperedgeRerouterSharedPin : public ::testing::TestWithParam<bool> {
};

TEST_P(HyperedgeRerouterSharedPin, DISABLED_BothShapesStayConnected) {
    const bool exclusive = GetParam();
    Router router(OrthogonalRouting);
    router.setRoutingOption(improveHyperedgeRoutesMovingJunctions, false);
    auto addShape = [&](double x, double y) {
        Rectangle rect(Point(x, y), Point(x + 40, y + 40));
        ShapeRef *shape = new ShapeRef(&router, rect);
        addCentrePin(shape, 1, ConnDirAll)->setExclusive(exclusive);
        return shape;
    };
    ShapeRef *a = addShape(0, 0);
    ShapeRef *b = addShape(300, 100);
    JunctionRef *junction = new JunctionRef(&router, Point(150, 50));
    new ConnRef(&router, ConnEnd(junction), ConnEnd(a, 1));
    new ConnRef(&router, ConnEnd(junction), ConnEnd(a, 1));
    new ConnRef(&router, ConnEnd(junction), ConnEnd(b, 1));
    router.processTransaction();

    size_t index =
            router.hyperedgeRerouter()->registerHyperedgeForRerouting(junction);
    router.processTransaction();
    router.outputDiagramSVG(IMAGE_OUTPUT_PATH
            "output/HyperedgeRerouterSharedPin_BothShapesStayConnected_" +
            std::string(exclusive ? "Exclusive" : "NotExclusive"));

    HyperedgeNewAndDeletedObjectLists lists =
            router.hyperedgeRerouter()->newAndDeletedObjectLists(index);
    std::vector<ShapeRef *> attached;
    for (ConnRef *conn : lists.newConnectorList) {
        EXPECT_GE(conn->displayRoute().size(), 2u) << "connector "
                << conn->id() << ": " << routeToString(conn->displayRoute());
        std::pair<ConnEnd, ConnEnd> ends = conn->endpointConnEnds();
        EXPECT_FALSE(ends.first.type() == ConnEndJunction &&
                ends.first.junction() == ends.second.junction())
                << "connector " << conn->id() << " joins a junction to itself";
        for (const ConnEnd *end : {&ends.first, &ends.second}) {
            if (end->type() == ConnEndShapePin) {
                attached.push_back(end->shape());
            }
        }
    }
    EXPECT_NE(std::find(attached.begin(), attached.end(), a), attached.end());
    EXPECT_NE(std::find(attached.begin(), attached.end(), b), attached.end());
}

INSTANTIATE_TEST_SUITE_P(Pin, HyperedgeRerouterSharedPin, ::testing::Bool(),
        [](const ::testing::TestParamInfo<bool>& info) {
            return info.param ? "Exclusive" : "NotExclusive";
        });
