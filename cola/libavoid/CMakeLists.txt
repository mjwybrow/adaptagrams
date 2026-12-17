cmake_minimum_required(VERSION 3.16)

project(avoid)

option(LIBAVOID_DEBUG "Libavoid debug logs" OFF)
option(PATH_DEBUG "Routing path debug logs" OFF)
option(NUDGE_DEBUG "Debug nudging" OFF)
option(DEBUG_JUST_UNIFY "Debug just unify nudging" OFF)
option(ESTIMATED_COST_DEBUG "Debug estimated cost" OFF)
option(ASTAR_DEBUG "Debug ASTAR" OFF)

add_library(${PROJECT_NAME}
    actioninfo.cpp
    connectionpin.cpp
    connector.cpp
    connend.cpp
    geometry.cpp
    geomtypes.cpp
    graph.cpp
    hyperedge.cpp
    hyperedgeimprover.cpp
    hyperedgetree.cpp
    junction.cpp
    makepath.cpp
    mtst.cpp
    obstacle.cpp
    orthogonal.cpp
    router.cpp
    scanline.cpp
    shape.cpp
    timer.cpp
    vertices.cpp
    viscluster.cpp
    visibility.cpp
    vpsc.cpp
    uniqueid.cpp
)
set_target_properties(${PROJECT_NAME} PROPERTIES VERSION ${VERSION} SOVERSION ${SOVERSION})

# MSVC: libavoid marks its API with __declspec(dllexport/dllimport), see
# dllexport.h. Export when building a DLL; otherwise turn the markers off for
# libavoid and everything linking it, or static consumers would look for
# __imp_ symbols that a static library does not provide.
if (BUILD_SHARED_LIBS)
    target_compile_definitions(${PROJECT_NAME} PRIVATE LIBAVOID_EXPORTS)
else()
    target_compile_definitions(${PROJECT_NAME} PUBLIC LIBAVOID_NO_DLL)
endif()

if (LIBAVOID_DEBUG)
    add_definitions(-DLIBAVOID_DEBUG)
endif()

if (PATH_DEBUG)
    add_definitions(-DPATHDEBUG)
endif()

if (NUDGE_DEBUG)
    add_definitions(-DNUDGE_DEBUG)
endif()

if (ESTIMATED_COST_DEBUG)
    add_definitions(-DESTIMATED_COST_DEBUG)
endif()

if (ASTAR_DEBUG)
    add_definitions(-DASTAR_DEBUG)
endif()

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../)

if (BUILD_TESTING OR ADAPTAGRAMS_BENCHMARKS)
    add_subdirectory(tests/scenes)
endif()

if (ADAPTAGRAMS_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

if (BUILD_TESTING)
    set(TEST_CASES
        2junctions
        buildOrthogonalChannelInfo1
        checkpointNudging1
        checkpointNudging2
        checkpointNudging3
        checkpoints01
        checkpoints02
        checkpoints03
        complex
        connectionpin01
        connectionpin02
        connectionpin03
        connendmove
        corneroverlap01
        endlessLoop01
        example
        finalSegmentNudging1
        finalSegmentNudging2
        finalSegmentNudging3
        forwardFlowingConnectors01
        freeFloatingDirection01
        hola01
        hyperedge01
        hyperedge02
        hyperedgeLoop1
        hyperedgeRerouting01
        improveHyperedge01
        improveHyperedge02
        improveHyperedge03
        improveHyperedge04
        improveHyperedge05
        improveHyperedge06
        infinity
        inline
        inlineOverlap01
        inlineOverlap02
        inlineOverlap03
        inlineOverlap04
        inlineOverlap05
        inlineOverlap06
        inlineOverlap07
        inlineOverlap08
        inlineOverlap09
        inlineOverlap10
        inlineOverlap11
        inlineShapes
        junction01
        junction02
        junction03
        junction04
        latesetup
        lineSegWrapperCrash1
        lineSegWrapperCrash2
        lineSegWrapperCrash3
        lineSegWrapperCrash4
        lineSegWrapperCrash5
        lineSegWrapperCrash6
        lineSegWrapperCrash7
        lineSegWrapperCrash8
        multiconnact
        node1
        nudgeCrossing01
        nudgeintobug
        nudgeold
        nudgingSkipsCheckpoint01
        nudgingSkipsCheckpoint02
        orderassertion
        orthordering01
        orthordering02
        overlappingRects
        penaltyRerouting01
        performance01
        reallyslowrouting
        removeJunctions01
        restrictedNudging
        slowrouting
        tjunct
        treeRootCrash01
        treeRootCrash02
        # temporary disabled because it's very resource consuming
        # TODO: run only before release?
        # unsatisfiableRangeAssertion
        validPaths01
        validPaths02
        vertlineassertion
    )

    # old tests without test framework
    foreach(TEST_CASE IN LISTS TEST_CASES)
        # currently tests are just simple apps/executables, no test executor is used
        add_executable(test_avoid_${TEST_CASE} tests/${TEST_CASE}.cpp)
        # avoid_test_scenes: the scenes of tests/scenes/, shared with the
        # benchmarks. Tests that don't use them link none of their code.
        target_link_libraries(test_avoid_${TEST_CASE} ${PROJECT_NAME} avoid_test_scenes)
        target_include_directories(test_avoid_${TEST_CASE} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../)
        # 'output' is added to IMAGE_OUTPUT_PATH inside of tests to keep compatibility with Makefile build
        target_compile_definitions(test_avoid_${TEST_CASE} PRIVATE -DIMAGE_OUTPUT_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/\" -DTEST_DATA_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/\")

        add_test(NAME test_avoid_${TEST_CASE}
                COMMAND test_avoid_${TEST_CASE})
    endforeach()

    if (ADAPTAGRAMS_SANITIZE)
        # Known leaks: hyperedge improvement leaks tree nodes for cyclic
        # hyperedges, and improveHyperedge05 never deletes its router. Keep
        # AddressSanitizer on for these tests but skip the leak check until
        # the leaks are fixed.
        set_tests_properties(test_avoid_endlessLoop01 test_avoid_improveHyperedge05
                PROPERTIES ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0")
    endif()

    add_library(testHelpers tests/new/helpers.cpp)
    target_include_directories(testHelpers PUBLIC tests/new/)
    target_link_libraries(testHelpers gmock_main ${PROJECT_NAME})

    # new tests with test framework
    set(NEW_TEST_CASES
        connectorChanges
        moveShapeConnectionPins
        mixedConnTypes
        orthogonal/hierarchical
        orthogonal/nudging
        checkpointReroute
        hasValidRoute
        determinism
        threads
        checkpointDirections
        vpsc
        hyperedgeObjectLists
        hyperedgeRerouterRegistrations
        phaseTimers
        searchState
        rubberBandRouting
        visibilityGraphMerges
        hyperedgeImprovement
        orthogonal/shapesWithPins
        junctionMerge
        transactionsOff
        connectionPinCost
        fixedRoute
        transformConnectionPins
        moveShapeOntoItself
    )
    foreach(TEST_CASE IN LISTS NEW_TEST_CASES)
        set(TARGET_NAME "")
        string(REPLACE "/" "_" TARGET_NAME ${TEST_CASE})
        set(FULL_TARGET_NAME ${PROJECT_NAME}_${TARGET_NAME}_test)

        package_add_test(${FULL_TARGET_NAME}
                        SOURCE tests/new/${TEST_CASE}.cpp
                        # avoid_test_scenes: see the old tests above.
                        LIBRARIES testHelpers avoid_test_scenes ${PROJECT_NAME}
                        # 'output' is added to IMAGE_OUTPUT_PATH inside of tests to keep compatibility with Makefile build
                        DEFINITIONS -DIMAGE_OUTPUT_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/\" -DTEST_DATA_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/\"
        )
    endforeach()
endif()
