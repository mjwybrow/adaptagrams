set(LIB_NAME dialect)

set(LIB_SOURCES
    aca.cpp
    bendseqlookup.cpp
    chains.cpp
    constraints.cpp
    edges.cpp
    expansion.cpp
    faces.cpp
    graphs.cpp
    hola.cpp
    io.cpp
    logging.cpp
    nearalign.cpp
    nexes.cpp
    nodeconfig.cpp
    nodes.cpp
    ortho.cpp
    peeling.cpp
    planarise.cpp
    qalookup.cpp
    quadaction.cpp
    routing.cpp
    sides.cpp
    treeplacement.cpp
    trees.cpp
)

set(LIB_HEADERS
    aca.h
    chains.h
    commontypes.h
    constraints.h
    expansion.h
    faces.h
    graphs.h
    hola.h
    io.h
    libdialect.h
    logging.h
    nearalign.h
    nodeconfig.h
    opts.h
    ortho.h
    peeling.h
    planarise.h
    quadaction.h
    routing.h
    treeplacement.h
    trees.h
    util.h
)

add_library(${LIB_NAME}
    ${LIB_SOURCES}
)

# Note: this directory is deliberately not added to the include path.  Its
# io.h shadows the system <io.h> that the MinGW headers include, which makes
# every translation unit of this library fail to compile on Windows.  All
# sources here use the "libdialect/..." form, so ${CMAKE_SOURCE_DIR}/cola is
# enough.  (The automake build likewise only uses -I$(top_srcdir).)
target_include_directories(${LIB_NAME}
    PUBLIC
    ${CMAKE_SOURCE_DIR}/cola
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

# Mirrors libdialect_la_LIBADD in Makefile.am.
target_link_libraries(${LIB_NAME}
    PUBLIC
    avoid
    cola
    vpsc
)

if(BUILD_TESTS)
    add_subdirectory(tests)
endif()

adaptagrams_add_library_target(${LIB_NAME} libdialect ${LIB_HEADERS})

