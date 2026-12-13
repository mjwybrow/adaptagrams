# A CMake definition for libproject, kept for reference but not part of any build.
#
# Nothing adds this directory: cola/CMakeLists.txt used to, and no longer does.
# This file is therefore never configured, and its library is never built, tested
# or installed.  libproject solves the same problem as libvpsc, but no other
# component links against it, the SWIG interface does not wrap it, and the three
# test files that include its header (libcola/tests/boundary.cpp,
# libcola/tests/resize.cpp, libtopology/tests/kamada.cpp) are commented out of
# the test lists in both build systems.  The automake build files next to this
# one have always been in the same state; upstream refers to them as "the unused
# libproject Makefile" (00996715).
#
# To build it again, add "add_subdirectory(libproject)" to cola/CMakeLists.txt.

set(LIB_NAME project)

set(LIB_SOURCES
    project.cpp
    util.cpp
)

set(LIB_HEADERS
    project_log.h
    project.h
    util.h
    variable.h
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

if(BUILD_TESTS)
    add_subdirectory(tests)
endif()

adaptagrams_add_library_target(${LIB_NAME} libproject ${LIB_HEADERS})
