set(LIB_NAME avoid)

set(LIB_SOURCES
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
)

set(LIB_HEADERS
    actioninfo.h
    assertions.h
    connectionpin.h
    connector.h
    connend.h
    debug.h
    debughandler.h
    dllexport.h
    geometry.h
    geomtypes.h
    graph.h
    hyperedge.h
    hyperedgeimprover.h
    hyperedgetree.h
    junction.h
    libavoid.h
    makepath.h
    mtst.h
    obstacle.h
    orthogonal.h
    router.h
    scanline.h
    shape.h
    timer.h
    vertices.h
    viscluster.h
    visibility.h
    vpsc.h
)


add_library(${LIB_NAME}
    ${LIB_SOURCES}
)

target_include_directories(${LIB_NAME}
    PUBLIC
    ${CMAKE_SOURCE_DIR}/cola
    ${CMAKE_CURRENT_SOURCE_DIR}
)

set_target_properties(
    ${LIB_NAME}
    PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
)

target_compile_definitions(${LIB_NAME}
    PUBLIC
    ${COMMON_COMPILE_DEFINITIONS}
)

if(BUILD_SHARED_LIBS)
    # AVOID_EXPORT must expand to dllexport for the library itself, but to
    # dllimport for everything that links against it, so this has to be private.
    # Otherwise MSVC rejects the definition of the exported static data members
    # (C2491) in the consumer, or marks them dllexport there.
    target_compile_definitions(${LIB_NAME} PRIVATE LIBAVOID_EXPORTS)
else()
    # A static library exports nothing, and the definition of the static data
    # members of an exported class is only allowed where AVOID_EXPORT expands to
    # nothing, so this has to be visible to consumers too.
    target_compile_definitions(${LIB_NAME} PUBLIC LIBAVOID_NO_DLL)
endif()

target_link_options(${LIB_NAME}
    PUBLIC
    ${COMMON_LINK_OPTIONS}
)

if(BUILD_TESTS)
    add_subdirectory(tests)
endif()

adaptagrams_add_library_target(${LIB_NAME} libavoid ${LIB_HEADERS})
