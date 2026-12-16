# Changelog

## [Unreleased]
### Changed
- libavoid: routing is faster for diagrams with many connectors, and routes are unchanged. After each A* search, only the vertices that search used are cleared, instead of every vertex in the router, so clearing no longer takes time proportional to connectors × vertices. In the benchmarks, a grid of 400 shapes with connectors between neighbours routes about 4× faster, the scenes of `performance01` and `reallyslowrouting` about 22% faster, and the large scenes with hyperedges routed through junctions 26–31% faster.
- libavoid: building the orthogonal visibility graph is faster for diagrams with many shapes, and the graph and routes are unchanged. Each candidate segment of the graph was compared with every horizontal segment found before it, to merge the ones that overlap, so the time grew with the square of the number of segments; it is now compared only with the segments on its own line. Building the graph of a grid of 400 shapes takes 60% fewer instructions, and of 1,200 shapes 80% fewer. A grid of 1,200 shapes with few connectors routes 35% faster. Routing as a whole gains less, since the graph build is a small part of it: in the benchmarks, 2% for a grid of 400 shapes with connectors between neighbours and 2–3% for hyperedges routed through junctions. From mjwybrow/adaptagrams#90.
- libavoid: `Router::deleteConnector()` removes the connector from the scene at once, as before, but frees it at the start of the next `processTransaction()` (or in `~Router()`) instead of immediately. Calling it again for the same connector before then does nothing.
- libavoid: `Router::newAndDeletedObjectListsFromHyperedgeImprovement()` and `HyperedgeRerouter::newAndDeletedObjectLists()` describe only the last `processTransaction()`. They used to keep the entries of an earlier transaction, some of them freed. The improvement lists are empty after a transaction in which hyperedge improvement did not run.
- libavoid: `HyperedgeRerouter::newAndDeletedObjectLists(index)` accepts only an index returned by `registerHyperedgeForRerouting()` before the last `processTransaction()`. Any other index, for example one read after a later transaction that rerouted nothing, fails an assertion in debug builds, and prints a warning and returns empty lists in release builds.
- libavoid: a hyperedge registered with `HyperedgeRerouter` that can't be rerouted gets empty lists from `newAndDeletedObjectLists(index)` and a warning on stderr, as an invalid hyperedge already did. This now also covers a hyperedge registered more than once in a transaction (only the first registration is rerouted), a registration whose junction, terminal shape or hyperedge contents are deleted with `deleteJunction()` or `deleteShape()` before the transaction, and a list of fewer than three terminals. A terminal on a pin class its shape doesn't have is a caller error: it fails an assertion in debug builds, and prints a warning and is ignored in release builds. ([#47](https://github.com/Aksem/adaptagrams/issues/47))

### Fixed
- libavoid: after `HyperedgeRerouter` reroutes an orthogonal hyperedge, routing a connector no longer reads freed memory (use after free, which crashed some release builds). The spanning tree of the rerouting left pointers on the router's vertices, to temporary vertices it freed and to vertices that the next transaction frees. The search of a connector whose source vertex the tree went through followed them, in the same transaction when crossing connectors were rerouted, or in a later one. ([#59](https://github.com/Aksem/adaptagrams/issues/59))
- libavoid: when several trees of a hyperedge are equally short, `HyperedgeRerouter` picks the same one whatever the heap layout and the order in which shapes and connectors were created (two terminals at the same point are still ordered by which was created first). It chose by the addresses of the terminals' vertices, so the junctions and routes of the same scene could differ between runs, between platforms, and after unrelated changes to libavoid that allocate memory differently. For the same scene, the tree it picks now can differ from the one earlier versions picked. A hyperedge registered through a junction still depends on where that junction was: the old junction is part of the visibility graph that the new tree is searched in. With hyperedge improvement on, the improved routes still depend on heap layout. ([#48](https://github.com/Aksem/adaptagrams/issues/48))
- libavoid: the connectors that `HyperedgeRerouter` creates for a hyperedge registered as a list of terminals are attached to the terminals. They used to have empty ends. ([#47](https://github.com/Aksem/adaptagrams/issues/47))
- libavoid: the connectors of a hyperedge that `HyperedgeRerouter` finds invalid are routed as normal connectors. They were skipped by the router, and kept the pin visibility assigned for rerouting. ([#47](https://github.com/Aksem/adaptagrams/issues/47))
- libavoid: `HyperedgeRerouter` no longer reads a junction or shape that was deleted after the hyperedge was registered (use after free), and no longer reroutes a hyperedge twice when it is registered through two of its junctions (use after free). ([#47](https://github.com/Aksem/adaptagrams/issues/47))
- libavoid: the lists of objects created and deleted by hyperedge improvement and rerouting, and every object in them, are valid until the next `processTransaction()`, as documented. Connectors deleted by the improver or the rerouter were freed before the lists could be read, and deleted junctions were freed while the next transaction could still return them. ([#44](https://github.com/Aksem/adaptagrams/issues/44))
- libavoid: `HyperedgeRerouter::newAndDeletedObjectLists(index)` checks `index` against the results of the last transaction. It checked against `count()`, which is 0 once the transaction has been processed, so the results of any hyperedge but the first failed the assertion.
- libavoid: every `ActionInfo` constructor initialises `firstMove`. All but the shape-move constructor left it uninitialised (undefined behaviour), and a junction move read it to decide whether to reroute connectors when `PartialFeedback` and `PartialTime` are set.

### Added
- CMake: option `ADAPTAGRAMS_SANITIZE` builds everything with AddressSanitizer (LeakSanitizer included) and UndefinedBehaviorSanitizer, for GCC and Clang. CI runs the unit tests with it on Linux.
- Benchmarks of libavoid in `cola/libavoid/benchmarks/`, built with the CMake option `ADAPTAGRAMS_BENCHMARKS` (Google Benchmark, fetched by CMake; the build type defaults to Release): the large scenes of the tests `performance01`, `slowrouting` and `reallyslowrouting`, hyperedges routed through junctions with each hyperedge improvement option and through `HyperedgeRerouter`, a fan-in scene like the one of [#38](https://github.com/Aksem/adaptagrams/issues/38), a grid of shapes with connectors between neighbours, from mjwybrow/adaptagrams#90, and the same grid with connectors in one row only.
- `tools/bench-compare.sh BASE [HEAD]` compares wall time, instructions executed (Callgrind) and peak heap (Massif) of the benchmarks between two versions of libavoid. CI runs it on pull requests that change `cola/libavoid/` against their merge base, and fails if a workload executes more than 2% more instructions.
- CMake: option `AVOID_PROFILE` defines the macro of the same name, which turns on libavoid's timers of routing phases (`libavoid/timer.h`), printed by `Router::printInfo()` and by the benchmarks.
- libavoid: with `AVOID_PROFILE`, a new timer, `Crossings`, times the rerouting of crossing connectors (`Router::improveCrossings()`, run when `crossingPenalty` or `fixedSharedPathPenalty` is set). It could take most of a transaction without showing in any timer.

## [2.0.0] - 2026-12-03
This release changes behaviour that existing code may rely on; see the items marked **Breaking**.

### Changed
- libavoid: `ConnDirUp` and `ConnDirDown` in a `Checkpoint`'s arrival and departure directions were swapped. They now follow libavoid's y-down convention, as connection pins do: `ConnDirUp` is the side with smaller y. **Breaking:** code that passed the opposite flag to work around this must be updated. ([#36](https://github.com/Aksem/adaptagrams/issues/36))
- libavoid: orthogonal nudging is faster. When the VPSC solver finds no split point for a violated constraint, `Block::findMinLMBetween` now returns `nullptr` instead of throwing `UnsatisfiableException`, and `IncSolver::satisfy` marks the constraint unsatisfiable as before. Routes are unchanged. A scene could throw hundreds of thousands of times, which was very slow in WebAssembly builds ([libavoid-js#51](https://github.com/Aksem/libavoid-js/issues/51)); natively, the scene from that issue routes about 2× faster.
- CMake: the shared library's SOVERSION now follows the major version, so libavoid is `libavoid.so.2`.
- Autotools: the package version (`VERSION`, and `Version` in the `.pc` files) is read from `project()` in `cola/CMakeLists.txt` instead of being fixed at 0.1.

### Removed
- libavoid: `Avoid::UnsatisfiableException` (in `libavoid/vpsc.h`). Nothing throws it any more. **Breaking** for code that names the type.
- The `cola/bindings/webassembly/libavoid-js` submodule. libavoid-js is developed in its own repository, and CI now builds it against each commit of this one.

### Fixed
- Windows: the libraries build with MSVC, and CI builds and tests them on Windows. `<windows.h>` in the log headers no longer defines `min`/`max` macros, MFC's `<afx.h>` is used only when `USE_MFC_ASSERT` is defined, and static builds define `LIBAVOID_NO_DLL` for libavoid and the targets that link it.
- The autotools build no longer fails for want of GNU files such as `NEWS` (`AUTOMAKE_OPTIONS = foreign`).
- libavoid: the "Unsatisfied constraint" error of the VPSC solver used in orthogonal nudging is now thrown as `std::runtime_error`, readable through `what()`. It was thrown as a `const char*` that pointed into a destroyed temporary string, so the message read by the catcher was freed memory. **Breaking:** code that catches `const char*` around `Router::processTransaction()` has to catch `std::runtime_error` (or `std::exception`) instead.

## [1.0.9] - 2026-11-13
### Fixed
- libavoid: the junction constructor of `ShapeConnectionPin` now initialises `m_unique_id`. It was left uninitialised (undefined behaviour), so a junction pin whose garbage id clashed with an existing pin's id was never stored in the pin set and was never deleted by the junction.

## [1.0.8] - 2026-11-11
### Fixed
- libdialect: the TGLF reader (`buildGraphFromTglf`) no longer does its parsing inside `COLA_ASSERT`. Under `NDEBUG` (Release builds) nothing was parsed, so graphs had no edges or constraints and tests such as `chainconfig01` and `treeboxes01` crashed.

## [1.0.7] - 2026-11-11
### Fixed
- libavoid: routing is now deterministic: ties in `CmpVertInf`, crossing removal and `CmpNodesInDim` are broken by creation order instead of heap layout.
- libavoid: `getNewUniqueId()` is safe to call from several threads, so concurrent Routers give the same result as a single thread.
- Corrected the description of `ConnRef::hasValidRoute`.

## [1.0.6] - 2026-02-23
### Added
- `ConnRef::hasValidRoute` and `ConnRef::hasCrossingObstacles`.
### Fixed
- Router destructor assertion when objects (e.g. connections) were added but `processTransaction` was not called.

## [1.0.5] - 2026-02-23
### Fixed
- Reroute a connection if its checkpoints were changed.

## [1.0.4] - 2025-04-23
### Fixed
- Better detection of whether variables in orthogonal nudging are satisfied, avoiding an assertion error.

## [1.0.3] - 2025-04-19
### Added
- `ConnRef::setCallbackFunction` accepts `std::function`.
### Changed
- CI: Ubuntu 24.04 and macOS 13.

## [1.0.2] - 2025-04-11
### Fixed
- Another assertion error in orthogonal nudging, for variables with `id == channelRightID` (similar to 1.0.1).

## [1.0.1] - 2025-04-10
### Fixed
- Assertion error in orthogonal nudging (#24).

## [1.0.0] - 2024-03-12
- First versioned release of the adaptagrams package.
