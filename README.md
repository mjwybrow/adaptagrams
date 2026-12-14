Adaptagrams
===========

Adaptagrams is a library of tools and reusable code for adaptive diagramming
applications, for example: drawing tools, automated document and diagram
layout, smart presentation software, graph drawing, chart layout, etc.

Currently, the [Adaptagrams repository][repo] includes five cross-platform C++ 
libraries:

 *  [libvpsc][libvpsc]  
              - a solver for the Variable Placement with Separation 
		Constraints problem. This is a quadratic programming 
		problem in which the squared differences between a 
		placement vector and some ideal placement are minimised 
		subject to a set of separation constraints. This is very 
		useful in a number of layout problems.
 *  [libcola][libcola]  
    	      - a library for constraint graph layout.  Specifically, 
    		force-directed layout using the stress-majorization 
		method subject to separation constraints. Applications 
		include layout with non-overlapping nodes and clusters, 
		directed graph layout and layout preserving the crossing 
		properties of a given starting layout.  
	      - libcola depends on libvpsc.
 *  [libavoid][libavoid]  
    	      - a library providing high-quality object-avoiding polyline 
		and orthogonal connector routing for use in interactive 
		diagram editors. 
 *  [libtopology][libtopology]  
              - a library containing extensions to libcola to support 
		topology preserving constraint-based layout.  
	      - libtopology depends on libavoid, libcola and libvpsc.
 *  [libdialect][libdialect]  
              - a library for computing human-like orthogonal network
	        (DiAlEcT) layouts via the following steps: 
		D = Decompose/Distribute; A = Arrange; 
                E = Expand/Emend; and T = Transform.  
	      - libdialect depends on libavoid, libcola and libvpsc.

These libraries are collectively known as cola (for Constraint Layout). The
original Adaptagrams GitHub repository is maintained by [Michael Wybrow][mw]:

 *  [https://github.com/mjwybrow/adaptagrams/][repo]

This repository is an actively maintained fork of it, see
[Why this fork?](#why-this-fork) below.

The algorithms were developed by members of the [Immersive Analytics Lab][ialab] 
at [Monash University][monash] in Melbourne, Australia.  The Adaptagrams libraries 
were written by [Tim Dwyer][td], [Michael Wybrow][mw] and [Steve Kieffer][sk].

All code in the Adaptagrams repository is released as open source software
under the terms of the LGPL 2.1 or later, see the LICENSE file. 

We also dual-license the Adaptagrams libraries and for a fee we can provide
them under a less-restrictive commercial license as well as extend them to fit
your needs (contact us).  For this reason, if you contribute code to the
project and would like it to appear in the main Adaptagrams repository, we
require that you assign the copyright on your changes to Monash University with
the following statement: "I hereby assign copyright in this code to Monash
University, to be licensed under the same terms as the rest of the code."
 
Software using one or more of the Adaptagrams libraries include: 

 *  [Dunnart][dunnart], constraint-based diagram editor,
 *  [Inkscape][inkscape], the popular open source vector graphics editor,
 *  [Graphviz][graphviz], open source graph visualisation software,
 *  [Arcadia][arcadia], a visualisation tool for metabolic pathways,
 *  [Gaphas][gaphor], an open source Python-based diagramming widget for GTK+, and
 *  [BRL-CAD][brlcad], a powerful cross-platform open source solid modeling system that includes interactive geometry editing, high-performance ray-tracing for rendering and geometric analysis, image and signal-processing tools, a system performance analysis benchmark suite, libraries for robust geometric representation, with more than 20 years of active development.

Why this fork?
-------------

The original repository is updated only occasionally. This fork includes all
upstream changes and adds the following on top:

 *  **Modern CMake build.** Every library has its own CMake config, alongside
    the original automake build. The version is set in one place (`project()`
    in `cola/CMakeLists.txt`). Releases are tagged, follow semantic versioning
    and are listed in the [CHANGELOG](CHANGELOG.md). CI checks that each
    release tag matches the CMake version and has a changelog entry.
 *  **A working test suite and CI.** Tests use GoogleTest and run with `ctest`
    on Linux, macOS and Windows for every push and pull request. Broken
    existing tests are fixed. Many tests write SVG
    output so you can check routes by eye. New tests cover hierarchical
    routing, nudging, moving connection pins, checkpoints, mixed pin types,
    determinism and thread safety.
 *  **Deterministic routing.** Upstream libavoid breaks ties by comparing
    pointers, so the same input could give different routes from run to run,
    depending on where objects were placed in memory. This fork breaks ties by
    creation order, so the same input always gives the same routes. Unique ids
    are also thread-safe, so several `Router`s in different threads give the
    same result as one thread.
 *  **Bug fixes**, for example:
    - assertion failures in orthogonal nudging
      ([#24](https://github.com/Aksem/adaptagrams/issues/24));
    - connections not being rerouted after their checkpoints changed;
    - routing between child shapes inside a parent shape (hierarchical
      diagrams) in orthogonal mode;
    - libdialect parsing TGLF input inside `COLA_ASSERT`, so Release
      (`NDEBUG`) builds read nothing;
 *  **API additions** in libavoid: `ConnRef::hasValidRoute()`,
    `ConnRef::hasCrossingObstacles()`, `ConnRef::setCallbackFunction()` (takes
    a `std::function`), updating the position of a `ShapeConnectionPin`, and
    `ConnEnd::createConnEndFromJunctionRef()`.

See the [CHANGELOG](CHANGELOG.md) for the full list of changes in each release.

We don't want to split the community. We would be happy to see these changes
merged into the original repository, and we are glad to help with that.

Contributing and support
------------------------

This fork ([Aksem/adaptagrams](https://github.com/Aksem/adaptagrams)) is maintained
together with [libavoid-js][libavoid-js]. Contributions are very welcome! Feel free
to open a pull request, report a bug, suggest a feature or ask a question in
[GitHub Issues](https://github.com/Aksem/adaptagrams/issues).

Please keep in mind that we maintain this fork as an open-source initiative in our
free time. We read every issue and do our best to help, but we can't promise
response times or deadlines for fixes and new features.

If you need something done within a fixed timeframe, or want dedicated help, paid
support is available. This can be any kind of work on this repository, for example:

 *  bug fixes, new features or performance improvements in the Adaptagrams libraries,
 *  integrating Adaptagrams (natively or via libavoid-js) into your project,
 *  building new projects on top of these libraries.

To discuss your needs, please get in touch using the contact details on the
[maintainer's GitHub profile](https://github.com/Aksem).

Please note that this offer is separate from the commercial licensing described
above, which is provided by Monash University for the original Adaptagrams libraries.

Building
--------

The library code is all contained in the `cola` directory of the repository.

The only dependency is [Cairo][cairo] if debugging SVG output is to be included in several example test cases. The libraries themselves have no dependencies.

Both `cmake` and GNU `automake` can be used to build. We've tried to make the contents of the
repository as platform-agnostic as possible.

### CMake

Use common `cmake`, `make` and `make install`. Default options have values to build library as in release mode. Tests, debug logs and more can be enabled with apropriate options, see `CMakeLists.txt` of the library you want to build.

To enable tests use cmake builtin option `BUILD_TESTING` (`-DBUILD_TESTING=ON` in cmake command).

### Benchmarks

`cola/libavoid/benchmarks/` holds benchmarks of libavoid, written with [Google Benchmark][gbench]. Build them with `-DADAPTAGRAMS_BENCHMARKS=ON`, in Release, and run `libavoid/benchmarks/libavoid_benchmarks` in the build directory. Pass `--benchmark_filter=<regex>` to run only some of them, `--benchmark_list_tests` to list them.

With `-DAVOID_PROFILE=ON`, libavoid times its routing phases, and the benchmarks print the timers of each workload's last routing. Set `LIBAVOID_BENCH_SVG=<directory>` to write each workload's routes as SVG.

To compare a change with another version, run `tools/bench-compare.sh <base-ref> [<head-ref>]` (Linux, needs Valgrind). It builds the benchmarks against libavoid from both versions (the head defaults to the working tree) and prints a Markdown table of wall time, instructions executed (from Callgrind, nearly deterministic, so small changes show) and peak heap (from Massif) for each workload. See the comment at the top of the script for its options.

### GNU automake

You'll need to call `aclocal`,
`autoconf`, and `automake` before `configure`.

Run `./autogen.sh` to compile from scratch.

Use from other languages
------------------------

### Web/Javascript

* [webcola][webcola] (cola.js) is a JavaScript based rewrite of libcola which works well with [D3.js][d3]
* [webcola-wasm][webcola-wasm] fork of WebCola partially rewritten in Rust and compiled to WebAssembly
* [libavoid-js][libavoid-js] Javascript/WebAssembly bindings of C++ libavoid library

### SWIG (Python & Java)

Bindings for use of the Adaptagrams libraries can be generated using [SWIG][swig]. The repository contains a SWIG interface file `cola/adaptagrams.i`. We have successfully tested and used Adaptagrams from Java and Python in this way.

**Current state:** untested and can be buggy([one of issues][swigissue]).


[d3]: https://d3js.org/
[webcola]: https://ialab.it.monash.edu/webcola/
[webcola-wasm]: https://github.com/Ameobea/webcola-wasm
[swig]: http://www.swig.org/
[td]: https://users.monash.edu/~tdwyer/
[mw]: https://users.monash.edu/~mwybrow/
[sk]: https://skieffer.info/
[ialab]: http://ialab.it.monash.edu/
[monash]: http://wwww.csse.monash.edu.au/
[libvpsc]: http://www.adaptagrams.org/documentation/libvpsc.html
[libavoid]: http://www.adaptagrams.org/documentation/libavoid.html
[libcola]: http://www.adaptagrams.org/documentation/libcola.html
[libtopology]: http://www.adaptagrams.org/documentation/libtopology.html
[libdialect]: http://www.adaptagrams.org/documentation/libdialect.html
[dunnart]: http://users.monash.edu/~mwybrow/dunnart/
[inkscape]: http://www.inkscape.org/
[graphviz]: http://www.graphviz.org/
[arcadia]: http://arcadiapathways.sourceforge.net/
[gaphor]: http://gaphor.sourceforge.net/
[cairo]: http://cairographics.org/
[gbench]: https://github.com/google/benchmark
[repo]: https://github.com/mjwybrow/adaptagrams/
[brlcad]: http://brlcad.org/
[libavoid-js]: https://github.com/Aksem/libavoid-js
[swigissue]: https://github.com/mjwybrow/adaptagrams/issues/50
