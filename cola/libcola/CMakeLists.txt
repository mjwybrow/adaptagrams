set(LIB_NAME cola)

set(LIB_SOURCES
    box.cpp
    cc_clustercontainmentconstraints.cpp
    cc_nonoverlapconstraints.cpp
    cluster.cpp
    cola.cpp
    colafd.cpp
    compound_constraints.cpp
    conjugate_gradient.cpp
    connected_components.cpp
    convex_hull.cpp
    gradient_projection.cpp
    output_svg.cpp
    pseudorandom.cpp
    shapepair.cpp
    straightener.cpp
)

set(LIB_HEADERS
    box.h
    cc_clustercontainmentconstraints.h
    cc_nonoverlapconstraints.h
    cluster.h
    cola_log.h
    cola.h
    commondefs.h
    compound_constraints.h
    conjugate_gradient.h
    connected_components.h
    convex_hull.h
    exceptions.h
    gradient_projection.h
    output_svg.h
    pseudorandom.h
    shapepair.h
    shortest_paths.h
    sparse_matrix.h
    straightener.h
    unused.h
)

add_library(${LIB_NAME}
    ${LIB_SOURCES}
)

target_include_directories(${LIB_NAME}
    PUBLIC
    # The build tree first, so that the generated libcola/config.h is found
    # even if an autotools build left an older copy in the source tree.
    ${CMAKE_BINARY_DIR}/cola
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

# Mirrors libcola_la_LIBADD in Makefile.am.  This has to be a link dependency,
# not just a build order dependency, so that installed libraries and any
# target linking against cola also get vpsc.
target_link_libraries(${LIB_NAME}
    PUBLIC
    vpsc
)

# The optional CairoMM dependency, needed by output_svg.cpp.  Use plain if()
# blocks rather than $<${HAVE_CAIROMM}:...> generator expressions: the
# pkg-config variables are lists, and a list inside a generator expression is
# split into separate arguments before the expression is evaluated, so
# $<1:a;b;c> becomes "$<1:a" "b" "c>" and the real directories never reach the
# compile line.  That is why cairomm/context.h could not be found even though
# configure had detected the library.
if(HAVE_CAIROMM)
    target_include_directories(${LIB_NAME} PUBLIC ${CAIROMM_INCLUDE_DIRS})
    target_link_directories(${LIB_NAME} PUBLIC ${CAIROMM_LIBRARY_DIRS})
    target_link_libraries(${LIB_NAME} PUBLIC ${CAIROMM_LIBRARIES})
endif()

if(BUILD_TESTS)
    add_subdirectory(tests)
endif()

adaptagrams_add_library_target(${LIB_NAME} libcola ${LIB_HEADERS})
