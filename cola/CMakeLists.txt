
set(COMMON_COMPILE_DEFINITIONS
    # $<$<PLATFORM_ID:Windows>:_SILENCE_ALL_CXX17_DEPRECATION_WARNINGS>
    # $<$<PLATFORM_ID:Windows>:_CRT_SECURE_NO_WARNINGS>
    # $<$<PLATFORM_ID:Windows>:LIBAVOID_NO_DLL>
    # $<$<PLATFORM_ID:Windows>:_WIN32_WINNT=0x0501>
    # $<$<PLATFORM_ID:Windows>:_USE_MATH_DEFINES>

    # libavoid
    # No NDEBUG here: CMake already defines it for the Release configurations,
    # and defining it unconditionally would disable COLA_ASSERT in Debug builds
    # too, silently disabling the invariant checks the regression tests rely on.
    #
    # Nor LIBAVOID_EXPORTS: it decides whether AVOID_EXPORT expands to
    # dllexport or dllimport, so it must be set on the libavoid target alone
    # (see libavoid/CMakeLists.txt) and never be inherited by consumers.
    $<$<PLATFORM_ID:Windows>:NOMINMAX>
    $<$<PLATFORM_ID:Windows>:WIN32>
    $<$<PLATFORM_ID:Windows>:_WINDOWS>

    $<$<PLATFORM_ID:Unix>:-Wall>
    $<$<PLATFORM_ID:Unix>:-Wpointer-arith>
    $<$<PLATFORM_ID:Unix>:-Wcast-align>
    $<$<PLATFORM_ID:Unix>:-Wsign-compare>
    $<$<PLATFORM_ID:Unix>:-Woverloaded-virtual>
    $<$<PLATFORM_ID:Unix>:-Wswitch>
)

# Installs a library target and its public headers, and generates the matching
# pkg-config file, mirroring what the automake build does with libtool and
# pkgconfig_DATA.
#
# adaptagrams_add_library_target(<name> <header subdir> <headers...>)
function(adaptagrams_add_library_target LIB_NAME HEADER_DIR)

    install(
        TARGETS ${LIB_NAME}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    )

    install(
        FILES ${ARGN}
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${HEADER_DIR}
    )

    # pkg-config file, if the library ships one (libproject does not, matching
    # the automake build).
    set(_pc_template ${CMAKE_CURRENT_SOURCE_DIR}/lib${LIB_NAME}.pc.in)
    if(EXISTS ${_pc_template})
        set(VERSION ${PROJECT_VERSION})
        # Relocatable, so that the file stays correct when the installation is
        # relocated with "cmake --install --prefix" or packaged with DESTDIR.
        set(prefix "\${pcfiledir}/../..")
        set(exec_prefix "\${prefix}")
        set(libdir "\${exec_prefix}/${CMAKE_INSTALL_LIBDIR}")
        set(includedir "\${prefix}/${CMAKE_INSTALL_INCLUDEDIR}")
        # @ONLY, so that the ${libdir} / ${includedir} references in the
        # template are left for pkg-config to expand rather than expanded here.
        configure_file(
            ${_pc_template}
            ${CMAKE_CURRENT_BINARY_DIR}/lib${LIB_NAME}.pc
            @ONLY
        )
        install(
            FILES ${CMAKE_CURRENT_BINARY_DIR}/lib${LIB_NAME}.pc
            DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig
        )
    endif()
endfunction()

# Test executables have to be able to load the library DLLs at run time.  CMake
# sets an rpath for the build tree on Unix, but there is no equivalent on
# Windows, so put the directory holding the shared libraries on PATH instead.
function(adaptagrams_set_test_environment TEST_NAME)
    set_tests_properties(${TEST_NAME} PROPERTIES
        ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
endfunction()

add_subdirectory(libavoid)
add_subdirectory(libcola)
add_subdirectory(libdialect)
add_subdirectory(libtopology)
add_subdirectory(libvpsc)

