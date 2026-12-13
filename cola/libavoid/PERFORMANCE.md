# Routing performance

Notes on where a transaction spends its time, how to measure it, and what was
changed to remove the quadratic pieces (issue #39).  Numbers below are from a
release build (`-O2`) on one machine; treat them as ratios, not absolutes.

## Measuring

`cola/libavoid/tests/scaling01.cpp` builds two kinds of diagram and prints the
time of one `processTransaction()`:

    ./scaling01                       # grid 8x8, 224 edges: smoke test, ~0.04 s
    ./scaling01 grid 20 20 5          # 1900 edges,  400 shapes
    ./scaling01 grid 30 40 5          # 5800 edges, 1200 shapes
    ./scaling01 strip 14 1600         # 1600 edges, 14 tall shapes
    ./scaling01 strip 14 6400         # 6400 edges, same shapes

The two scene shapes behave very differently:

* **grid** - small shapes in a grid, connectors between horizontal neighbours,
  one connection pin class per connector.  Routes are local, so this is close
  to an ordinary diagram, and most of the cost is per-connector work.
* **strip** - tall shapes side by side with one pin class on every edge, and
  many connectors competing for the same pins.  Routes run in parallel and
  almost every pair of routes interacts, which is the worst case for the
  crossing detection in nudging.

The sizes used by `ctest` are deliberately small (the test runs in well under a
second); pass bigger sizes on the command line for real measurements.

## Profiling

The router has a built-in per-phase timer which is compiled out by default
(`cola/libavoid/timer.h` defines the macros to nothing unless `AVOID_PROFILE`
is defined).  To get a breakdown, compile the library and the benchmark with
`-DAVOID_PROFILE` and call `router.timers.printAll(stdout)` after the
transaction, as `scaling01.cpp` already does:

    for f in cola/libavoid/*.cpp; do
        g++ -std=c++11 -O2 -DAVOID_PROFILE -I cola -c "$f" -o "$(basename "$f" .cpp).o"
    done
    ar rcs libavoid_prof.a *.o
    g++ -std=c++11 -O2 -DAVOID_PROFILE -I cola \
        cola/libavoid/tests/scaling01.cpp libavoid_prof.a -o scaling01

The phases that matter here are `OrthogGraph` (visibility graph construction),
`OrthogRoute` (the A\* search, one per connector) and `OrthogNudge` (the
orthogonal nudging pass, which includes building the nudging order info).

`improveCrossings()` and `improvePinChoice()` are not inside these timers; they
only do work when `crossingPenalty` or `fixedSharedPathPenalty` is set.

## What was quadratic, and what changed

Before this work, a transaction grew much faster than the number of connectors:
14 strips with 400, 800 and 1600 connectors took 0.12 s, 0.69 s and 3.60 s,
about 5.5x per doubling.  Five changes removed the quadratic pieces, all of them
"skip work that provably cannot matter" - none of them changes routing output,
which was checked by comparing every route of these scenes byte for byte.

1. **Nudging order info, all-pairs loops** (bounding boxes).  The two loops that
   build `m_point_orders` visited every connector pair, and at 800 connectors
   only about 8% of those pairs had overlapping route bounding boxes.  Compute
   the box of each route once and skip the rest.

2. **Nudging order info, crossing tests** (per-segment boxes and stack
   buffers).  `ConnectorCrossings::countForSegment()` copied nothing but did
   allocate two small arrays per call and test every polygon segment; it now
   skips segments whose boxes do not touch the segment under test and keeps its
   arrays on the stack.  At 6400 connectors this phase went from 6.96 s to
   5.98 s for the whole transaction.

3. **A\* cleanup**.  After every search, the router walked *every vertex* to
   clear the per-vertex pending/done lists, so one search cost O(vertices)
   however little it explored.  In the 30x40 grid the searches expand about four
   nodes and call `cost()` about five times each, yet that walk was 11.7 s of a
   13.5 s transaction.  Only the vertices the search touched are cleared now:
   the grid scenes went from 0.63/3.92/13.11 s to 0.21/0.85/1.73 s.

4. **Nudging region collection**.  For a seed segment, nudging collected every
   overlapping segment by scanning the remaining list from the beginning after
   each addition.  Segments are bucketed by their extent along the other
   dimension and candidates are kept in index order, which reproduces the same
   regions in the same order; at 5800 connectors the collection went from
   0.56 s to about 0.09 s.

5. **Route pair enumeration and line segment grouping**.  Pair enumeration is
   now a bucketed query by x extent instead of a full pair walk, and the
   visibility graph's segment set is grouped by line position instead of scanned
   linearly on every insert (`overlaps()` requires equal positions anyway).
   Building the graph for 1200 shapes went from 546 ms to 69 ms, and the 30x40
   grid transaction from 1.45 s to 0.77 s.

6. **Point order bookkeeping** (`PtOrder`).  For each point where connectors
   meet, nudging records which connector comes before which; `insertPoint()`
   looked a connector up by scanning the vector of connectors at that point, and
   `positionFor()` scanned the sorted vector on every comparison.  The crossing
   loop of the order info makes millions of these calls, so the scans were
   quadratic in the number of connectors meeting at a point: at 6400 connectors
   the profile showed 12.6 million insertions doing 3.1 billion pointer
   comparisons, plus 1.6 million lookups doing 263 million more.  Both now use a
   connector to index map, which leaves the vectors, and therefore the sort
   order, exactly as they were: the 6400 connector strip scene went from 4.74 s
   to 3.41 s with every route unchanged.

## Where it stands

Release build, `scaling01`, one transaction each:

| scene | connectors | shapes | before | now |
|---|---|---|---|---|
| grid 20x20 | 1900 | 400 | 0.79 s | 0.12 s |
| grid 20x40 | 3800 | 800 | 4.54 s | 0.47 s |
| grid 30x40 | 5800 | 1200 | 14.52 s | 0.71 s |
| strip 14 | 1600 | 14 | 3.91 s | 0.35 s |
| strip 14 | 6400 | 14 | about 6.9 s* | 3.41 s |

\* measured part-way through the work, after the first two changes; the earlier
changes did not affect this scene.

For the 30x40 grid the remaining time is roughly 290 ms in nudging, 73 ms
building the visibility graph and the rest elsewhere in path assembly.  In the
6400 connector strip scene nudging is 3.5 s of the 3.8 s transaction.

Inside nudging, measured by timing each stage of `execute()` and of the region
loop (release build with the router's timers):

| stage | strip 6400 | 30x40 grid |
|---|---|---|
| `buildOrthogonalNudgingOrderInfo` (the crossing/pair work) | **2.33 s** | 67 ms |
| region collection in the nudging loop | 0.57 s | 102 ms |
| sorting a region (`linesort`) | 0.12 s | ~0 |
| building the segment list and channel info | 0.04 s | 16 ms |
| building and solving the `IncSolver` problem | **0.001 s** | 0.001 s |
| writing positions back | <0.001 s | <0.001 s |

The solver is not the cost: it takes about a millisecond in both scenes.  The
cost is the pairwise crossing work in the order info, called once per route pair
that overlaps after the bounding box filters (1.57 million calls at 6400
connectors, ~1.5 us each), followed by region collection in the nudging loop.

## What is left

* **Dense diagrams are dominated by genuine pairwise work.**  In the strip scene
  almost every pair of routes really does interact, so filtering pairs cannot
  help; the remaining cost is the work done per pair.  The section below records
  what was measured about it.
* **A\* is no longer significant** once the per-search cleanup is bounded: the
  searches in these scenes are small because routes are short.
* **Crossing penalties are opt-in and expensive.**  Setting `crossingPenalty`
  (or `fixedSharedPathPenalty`) enables `improveCrossings()`, which reroutes
  whole connectors and is much slower than the default routing; it is also
  experimental.  If a pin seems to be chosen without regard to crossings, check
  that the penalty is set at all - it defaults to 0 - and that it is larger than
  the detour it is meant to beat (see `tests/pinCrossing01.cpp`).

## Measured and rejected: a segment index

A segment index inside `ConnectorCrossings` was the next candidate: index the
segments of a route pair so that counting crossings does not walk their
`O(S1 x S2)` combinations.  Measuring it first showed that in these scenes there
is almost no inner loop to remove, so it was not built.

Measurements, with `scaling01` as a release build and the router's own timers:

* 6400 connector strip scene: 5.6 s transaction, 5.2 s of it nudging, and 1.85 s
  of that in `buildOrthogonalNudgingOrderInfo()` (0.16 s splitting segments,
  1.69 s counting crossings; most of that 1.69 s turned out to be the point
  order bookkeeping that item 6 above has since removed).  The crossing loop
  made 1.57 million `countForSegment()` calls and tested 1.57 million polygon
  segments, i.e. one segment per call: the routes there are straight two point
  lines, so there is no second segment to index away.
* 30x40 grid scene: 297 ms of nudging, 30 ms of it building the order info, and
  the crossing loop performed no crossing calls at all once the bounding box
  filter had run.

So what costs time in the strip scene is the number of *pairs*, not the number
of segments per pair: between each pair of strips about 492 connectors attach to
the same four pins, so roughly 120 thousand pairs per strip pair, times 13, are
compared in full.  The alternatives were considered and are not worth taking on
for those diagrams:

* grouping connectors that share endpoints (same pin class, same shape pair) to
  work out their relative order once instead of pairwise.  That changes what
  nudging does with identical routes, for a gain that only shows up in diagrams
  that pile hundreds of connectors onto the same pins;
* leaving it alone: such diagrams are pathological by construction, and the cost
  is linear in the work they actually ask for;
* a segment index would only pay off for routes with many bends, where `S1 x S2`
  is genuinely large.  If such a scene ever matters, the grid or interval tree
  described above applies, and `ConnectorCrossings` would want the "prepare once
  per route" entry point at the same time.

If any of this is revisited, check it the same way:

* `scaling01` numbers for both scenes, since the two shapes of diagram react
  differently (the grid scene is mostly per-connector work, the strip scene is
  mostly pairwise geometry);
* every route must stay byte-identical: dump them as the tests do
  (`tests/routefingerprint.h`) for both scenes, and compare the diagram that
  `tests/performance01.cpp` writes (6516 lines at the time of writing).

## Choosing pins by crossings (`choosePinsByCrossingCount`)

A connector endpoint can be attached to a class of connection pins, and routing
decides which pin of the class to use.  It has to decide that before the other
routes exist, so it can only weigh the pins' connection costs
(`ShapeConnectionPin::setConnectionCost`) and the length of the route from each
pin.  Afterwards, `crossingPenalty` decides whether to move a route, and it
weighs a crossing against the detour that would avoid it, so a modest penalty
keeps the shorter route that crosses.

The `choosePinsByCrossingCount` routing option (default off) adds the opposite
trade-off.  It is an option rather than a change to the penalty because it
deliberately ignores length: the pin with the fewest crossings is kept whatever
route it needs.

```cpp
router.setRoutingOption(Avoid::choosePinsByCrossingCount, true);
```

What it does, once a transaction has routed and improved the crossings: for a
few connectors whose endpoint has two or more pins of the same class, it routes
the connector again with each of those pins and keeps the one with the fewest
crossings.  Pins are only compared when they have the same connection cost, so a
cost set with `setConnectionCost` still decides first, and only orthogonal
connectors are considered.

The work is bounded by the `pinChoiceConnectorLimit` routing parameter: at most
that many connectors are examined, and at most that many trial reroutes are
made, in one transaction.  The default is 16, and 0 switches the pass off.

Measured on a small scene: a connector leaves a shape through one of two equal
cost pins, and a fixed route crosses the way out of the cheaper one only.

| setting | pin | length | crossings |
|---|---|---|---|
| option off, penalty 0 | upper | 250 | 1 |
| option off, penalty 24 | upper | 250 | 1 |
| option off, penalty 100 | lower | 300 | 0 |
| option on, penalty 0 | lower | 300 | 0 |
| option on, penalty 24 | lower | 300 | 0 |
| option on, but the lower pin costs 10 | upper | 250 | 1 |

So the option works with no crossing penalty set at all, and it does not
override an explicit connection cost.  Note the price: 50 more units of route
and one more bend, in exchange for the crossing.

The limit is what decides how much of a diagram can be fixed.  With k
independent copies of that scene:

| clusters | default (16) | limit 64 |
|---|---|---|
| 8 | 8 switched, 0 crossings | 8 switched, 0 crossings |
| 16 | 16 switched, 0 crossings | 16 switched, 0 crossings |
| 32 | 16 switched, 16 crossings left | 32 switched, 0 crossings |

Cost on diagrams where there is nothing to fix is now inside measurement noise,
because the pass indexes the routes and skips any whose route overlaps nothing:
on the 30x40 grid scene (5800 connectors, 1200 shapes, two candidate pins per
connector) five paired runs gave 0.886/0.948, 1.169/1.479, 0.795/0.883,
0.803/0.788 and 0.866/0.815 seconds with the option off and on, and the 1600
connector strip scene showed no difference.  Running the grid scene with the
limit set to 0, 1, 16 and 64 gave indistinguishable times, which is what bounded
and indexed work should look like.

Caveats, so this is not a substitute for a crossing-free layout:

* routes get longer and can gain bends; the option is a visual trade-off, not an
  optimisation of the overall cost;
* it is greedy and per connector, in connector id order, and is not repeated
  after the routing that follows it, so moving one connector's pin can in
  principle shift a crossing onto another connector;
* it only counts crossings between orthogonal connectors, using a direct segment
  against segment test, so a crossing in the middle of a segment, or a crossing
  with a fixed route, still counts (the crossing detection used by
  `improveCrossings()` can miss those);
* only the connectors examined before the limit is reached are improved.

`tests/pinChoiceOption01.cpp` pins the table above down, including that a limit
of 0 switches the pass off.

## Notes on measuring

* Run-to-run variation on a busy machine is around 5%.  Compare builds on the
  same machine, in the same configuration, and prefer several runs.
* Debug builds are much slower than release builds (assertions and no
  optimisation): the test suite takes about 143 s in debug and 45 s in release,
  so do not mix debug timings with the numbers above.
* Timers are per router and are not reset between transactions; print them after
  a single transaction, as the benchmark does.
