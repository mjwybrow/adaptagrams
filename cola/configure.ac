AC_INIT([libcola],[0.1])
AC_CONFIG_MACRO_DIR([m4])
AC_CONFIG_SRCDIR(libcola/cola.h)
AC_CONFIG_HEADERS([libcola/config.h])
AM_INIT_AUTOMAKE
# able to choose or disable these two at configure time:
AC_ENABLE_STATIC
AC_ENABLE_SHARED
AC_PROG_CXX
AC_PROG_CC
AC_PROG_LIBTOOL
LT_INIT
AC_PROG_INSTALL
#AC_DEFINE(TRACE_LOGGING)
dnl ******************************
dnl   Compilation warnings
dnl ******************************
if test "$GXX" = "yes"; then
  # Use C++11 Extensions
  CXXFLAGS="-std=gnu++11 $CXXFLAGS"
  dnl Alternatively (https://askubuntu.com/a/773293),
  dnl CXXFLAGS="-std=c++11 $CXXFLAGS"
  case "$host_os" in
    darwin*)
      dnl See https://stackoverflow.com/a/14657009
      CXXFLAGS="-stdlib=libc++ $CXXFLAGS"
      ;;
  esac

  # Enable some warnings from g++.
  CXXFLAGS="-Wall -W -Wpointer-arith -Wcast-align -Wsign-compare -Woverloaded-virtual -Wswitch  $CXXFLAGS"

  dnl Test for arch-specific situations.
  case "$host_cpu" in
    mips|mipsel)
      dnl Symbol tables can get too large: this uses alternate tables
      dnl See http://bugs.debian.org/cgi-bin/bugreport.cgi?bug=283476
      CXXFLAGS="$CXXFLAGS -Wa,-xgot"
      CFLAGS="$CFLAGS -Wa,-xgot"
      ;;
  esac
fi

# If we are on a Windows OS using MinGW, extend the linker flags by '-no-undefined'
# to avoid linker warnings
if test "x$host_os" = "xmingw32"; then
  AM_LDFLAGS="$AM_LDFLAGS -no-undefined"
fi
# Distribute the changed linker flags among the Makefiles
AC_SUBST(AM_LDFLAGS)

#AC_CHECK_LIB(cairomm-1.0,cairo_create)
#
# cairomm is optional.  PKG_CHECK_MODULES() comes from pkg-config's pkg.m4, and
# on some setups (macOS with a Homebrew pkg-config and the system autoconf,
# say) that file is not in aclocal's search path.  autoconf then leaves the
# macro unexpanded, and the only symptom is a syntax error in the generated
# configure script (issue #53).  Check that the macro exists before using it,
# and carry on without cairomm if it does not.
m4_ifdef([PKG_PROG_PKG_CONFIG],
[
    PKG_PROG_PKG_CONFIG

    # Only cairomm-1.0 used to be looked for, but current distributions ship
    # cairomm-1.16 and cairomm-1.14 as well, so try those first (issue #49).
    PKG_CHECK_MODULES([CAIROMM], [cairomm-1.16], [cairomm=yes],
        [PKG_CHECK_MODULES([CAIROMM], [cairomm-1.14], [cairomm=yes],
            [PKG_CHECK_MODULES([CAIROMM], [cairomm-1.0], [cairomm=yes],
                [cairomm=no])])])
],
[
    AC_MSG_WARN([pkg-config macros (pkg.m4) not found, so cairomm cannot be detected and CairoMM support will be disabled; install pkg-config or add its share/aclocal directory to ACLOCAL_PATH])
    cairomm=no
])

if test "x$cairomm" = "xyes"; then
    # Newer cairomm releases (1.16 and later, built on sigc++-3.0) need C++14
    # or C++17, while this project is built with -std=gnu++11.  Detecting the
    # library is therefore not enough: check that its headers really compile
    # with the flags in use, and keep the previous behaviour (no CairoMM code)
    # if they do not.  Re-run configure with CXXFLAGS="-std=c++17" to enable
    # them.
    AC_LANG_PUSH([C++])
    AC_MSG_CHECKING([whether cairomm headers compile with the current C++ flags])
    save_CXXFLAGS="$CXXFLAGS"
    CXXFLAGS="$CXXFLAGS $CAIROMM_CFLAGS"
    AC_COMPILE_IFELSE([AC_LANG_PROGRAM([[#include <cairomm/context.h>]], [[]])],
        [cairomm_compiles=yes],
        [cairomm_compiles=no])
    CXXFLAGS="$save_CXXFLAGS"
    AC_MSG_RESULT([$cairomm_compiles])
    AC_LANG_POP([C++])

    if test "x$cairomm_compiles" != "xyes"; then
        AC_MSG_WARN([cairomm was found but its headers do not compile with the current C++ flags (cairomm 1.16 and later need C++14/17, this build uses gnu++11); CairoMM support disabled, reconfigure with CXXFLAGS="-std=gnu++17" to enable it])
        cairomm=no
    fi
fi

if test "x$cairomm" = "xyes"; then
	AC_DEFINE(HAVE_CAIROMM, 1, [Enable CairoMM code])
fi
AC_SUBST(CAIROMM_CFLAGS)
AC_SUBST(CAIROMM_LIBS)

AH_BOTTOM([ 
  
])

AC_CONFIG_FILES([Makefile libcola/Makefile libcola/tests/Makefile libvpsc/Makefile libvpsc/tests/Makefile libtopology/Makefile libtopology/tests/Makefile libavoid/Makefile libavoid/tests/Makefile libdialect/Makefile libdialect/tests/Makefile libcola/libcola.pc libavoid/libavoid.pc libvpsc/libvpsc.pc libtopology/libtopology.pc libdialect/libdialect.pc])
AC_OUTPUT
