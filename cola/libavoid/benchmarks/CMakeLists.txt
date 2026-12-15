# Benchmarks of libavoid, with Google Benchmark.
#
# Two ways to build them:
#  - as part of the adaptagrams build, with -DADAPTAGRAMS_BENCHMARKS=ON in
#    cola/: they link the avoid target of that build;
#  - on their own, configured from this directory: they build libavoid from
#    the sources in LIBAVOID_SOURCE_DIR (default: ..). tools/bench-compare.sh
#    uses this to route the same workloads with two versions of libavoid.
#
# Either way the target is libavoid_benchmarks. Run it with --help for Google
# Benchmark's options, e.g. --benchmark_filter=<regex>.

cmake_minimum_required(VERSION 3.16)

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(libavoid_benchmarks CXX)

    if (NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
        message(STATUS "No build type is given: building the benchmarks in Release")
        set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
    endif()

    set(LIBAVOID_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." CACHE PATH
        "The libavoid sources to benchmark: a cola/libavoid directory")
    # As in cola/CMakeLists.txt.
    option(AVOID_PROFILE "Time libavoid's routing phases" OFF)

    # All .cpp files of cola/libavoid are the library (the tests are in
    # subdirectories), which holds for every version so far.
    file(GLOB LIBAVOID_SOURCES CONFIGURE_DEPENDS "${LIBAVOID_SOURCE_DIR}/*.cpp")
    if (NOT LIBAVOID_SOURCES)
        message(FATAL_ERROR "No libavoid sources in LIBAVOID_SOURCE_DIR (${LIBAVOID_SOURCE_DIR})")
    endif()
    add_library(avoid STATIC ${LIBAVOID_SOURCES})
    # As cola/CMakeLists.txt builds libavoid.
    set_target_properties(avoid PROPERTIES CXX_STANDARD 11)
    target_include_directories(avoid PRIVATE "${LIBAVOID_SOURCE_DIR}"
        PUBLIC "${LIBAVOID_SOURCE_DIR}/..")
    target_compile_definitions(avoid PUBLIC LIBAVOID_NO_DLL)
    if (AVOID_PROFILE)
        target_compile_definitions(avoid PUBLIC AVOID_PROFILE)
    endif()

    # The scenes come from this source tree, not from LIBAVOID_SOURCE_DIR, so
    # that every version routes the same input.
    add_subdirectory(../tests/scenes "${CMAKE_BINARY_DIR}/scenes")
endif()

# Numbers from an unoptimised or instrumented build say nothing about
# libavoid's speed.
if (ADAPTAGRAMS_SANITIZE)
    message(WARNING "Benchmarks are built with ADAPTAGRAMS_SANITIZE: their numbers are meaningless.")
endif()
if (NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo)$")
    message(WARNING "Benchmarks are built with CMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}: "
        "their numbers are meaningless. Build them in Release.")
endif()

include(FetchContent)
if (POLICY CMP0135)
    # Timestamps of extracted files are the extraction time.
    cmake_policy(SET CMP0135 NEW)
endif()
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(BENCHMARK_INSTALL_DOCS OFF CACHE BOOL "" FORCE)
# -Werror would make the build depend on the warnings of each new compiler.
set(BENCHMARK_ENABLE_WERROR OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    googlebenchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.10.0.tar.gz
    URL_HASH SHA256=acc5c7c0fbed855c4aaa2d7c3c36fb82b0c15c28f4e151e3f679c2fc0aa404af
)
FetchContent_MakeAvailable(googlebenchmark)

add_executable(libavoid_benchmarks
    bench.cpp
    fanIn.cpp
    grid.cpp
    hyperedges.cpp
    largeScenes.cpp
)
set_target_properties(libavoid_benchmarks PROPERTIES CXX_STANDARD 17)
target_link_libraries(libavoid_benchmarks avoid_test_scenes avoid
    benchmark::benchmark benchmark::benchmark_main)
