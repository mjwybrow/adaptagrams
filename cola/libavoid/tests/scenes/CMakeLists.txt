# Scenes shared by the tests in cola/libavoid/tests/ and the benchmarks in
# cola/libavoid/benchmarks/ (see scenes.h). Include them as "scenes/scenes.h".
#
# The benchmarks also add this directory when they are built on their own
# against another version of libavoid (benchmarks/CMakeLists.txt), so it uses
# nothing but the avoid target.
add_library(avoid_test_scenes STATIC
    performance01.cpp
    reallyslowrouting.cpp
    slowrouting.cpp
)
target_include_directories(avoid_test_scenes PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(avoid_test_scenes PUBLIC avoid)
