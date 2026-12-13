set(LIB_NAME topology)

set(LIB_SOURCES
    cola_topology_addon.cpp
    compute_forces.cpp
    orthogonal_topology.cpp
    resize.cpp
    topology_constraints_constructor.cpp
    topology_constraints.cpp
    topology_graph.cpp
)

set(LIB_HEADERS
    cola_topology_addon.h
    orthogonal_topology.h
    topology_constraints.h
    topology_graph.h
    topology_log.h
    util.h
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

target_link_options(${LIB_NAME}
    PUBLIC
    ${COMMON_LINK_OPTIONS}
)

# Mirrors libtopology_la_LIBADD in Makefile.am.
target_link_libraries(${LIB_NAME}
    PUBLIC
    avoid
    cola
    vpsc
)

if(BUILD_TESTS)
    add_subdirectory(tests)
endif()

adaptagrams_add_library_target(${LIB_NAME} libtopology ${LIB_HEADERS})
