# Legacy MSVC project files

The `.vcxproj` files in this directory, and `../../libavoid.vcxproj` with
`../../libavoid.sln`, are Visual Studio 2010 projects left over from the old
MSVC workflow (`.sln` and these test projects last changed in 2012, the library
project in 2016).

They are not used by any build or documented anywhere:

* the supported build is CMake, which builds the tests from
  `../CMakeLists.txt` (and the libraries from `CMakeLists.txt` at the top of
  the repository);
* the autotools build in `cola/configure.ac` builds them from `../Makefile.am`.

Modern Visual Studio will not open these files without converting them, and
several of them predate changes to the test sources they reference.  They are
kept only as a record of how the Windows build used to be put together.  If
that record is not wanted, they can be removed; `git log` has the history.
