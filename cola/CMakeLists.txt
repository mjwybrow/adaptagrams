cmake_minimum_required(VERSION 3.16)
project(adaptagrams VERSION 2.0.0)

# adaptagrams libs and GoogleTest require at least C++11
set(CMAKE_CXX_STANDARD 11)
# single source of truth for the version is project() above
set(VERSION ${PROJECT_VERSION})
set(SOVERSION ${PROJECT_VERSION_MAJOR})

# Build everything, tests and GoogleTest included, with AddressSanitizer
# (LeakSanitizer included) and UndefinedBehaviorSanitizer. Some tests rely on
# it: they check for use after free or leaks and pass without it. GCC and
# Clang only.
option(ADAPTAGRAMS_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if (ADAPTAGRAMS_SANITIZE)
    if (MSVC)
        message(FATAL_ERROR "ADAPTAGRAMS_SANITIZE is supported with GCC and Clang only")
    endif()
    # -fno-sanitize-recover: undefined behaviour fails the test instead of
    # only printing a report.
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
endif()

# Build the libavoid benchmarks in libavoid/benchmarks/, with Google Benchmark
# (fetched at configure time). Their numbers mean something only in an
# optimised build without sanitizers: with this option on and no build type
# given, the build type defaults to Release.
option(ADAPTAGRAMS_BENCHMARKS "Build the libavoid benchmarks" OFF)
if (ADAPTAGRAMS_BENCHMARKS AND NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    message(STATUS "ADAPTAGRAMS_BENCHMARKS is on and no build type is given: building in Release")
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(AVOID_PROFILE "Time libavoid's routing phases" OFF)
if (AVOID_PROFILE)
    add_compile_definitions(AVOID_PROFILE)
endif()

if (BUILD_TESTING AND PROJECT_NAME STREQUAL CMAKE_PROJECT_NAME)
    # testing setup was inspired by:
    # https://cliutils.gitlab.io/modern-cmake/chapters/testing.html
    # https://cliutils.gitlab.io/modern-cmake/chapters/testing/googletest.html

    # ctest requires explicit enabling testing even if BUILD_TESTING is provided
    enable_testing()
    include(FetchContent)
    # use new policy to add timestamps to fetched data
    cmake_policy(SET CMP0135 NEW)
    FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/af29db7ec28d6df1c7f0f745186884091e602e07.zip
    )
    # For Windows: Prevent overriding the parent project's compiler/linker settings
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
    include(GoogleTest)
    include(cmake/Testing.cmake)
endif()

# libtopology and libdialect use libavoid headers without linking the avoid
# target, so they do not inherit its LIBAVOID_NO_DLL (see libavoid/CMakeLists.txt).
if (NOT BUILD_SHARED_LIBS)
    add_compile_definitions(LIBAVOID_NO_DLL)
endif()

add_subdirectory(libavoid)
add_subdirectory(libcola)
add_subdirectory(libtopology)
add_subdirectory(libvpsc)
add_subdirectory(libdialect)
