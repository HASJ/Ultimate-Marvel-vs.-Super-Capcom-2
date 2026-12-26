# Compiles go through ccache where there is one on the PATH, so that a new worktree, a merge or a branch switch takes the
# objects that any checkout of this PC has made from the same text and options. Included by ports/CMakeLists.txt and
# tools/c/CMakeLists.txt with MVC2_CCACHE_ROOT, the checkout.
#
# The paths are made relative to the checkout (base_dir), and the folder a compile ran in is left out (hash_dir): the debug
# information of an object can name the worktree that compiled it first. With depend_mode a compile that is not known yet
# costs no run of the preprocessor. ccache knows a compile again by the headers that it read, so it cannot see a new header
# that now lies before one of them on the include path: the names of all headers of the checkout count in every look-up
# (extra_files_to_hash). tools/c/lib/build_inputs.c knows ccache, and lists what it would list without it.
option(MVC2_CCACHE "compile through ccache when it is found" ON)
if(MVC2_CCACHE AND NOT CMAKE_C_COMPILER_LAUNCHER)
    find_program(MVC2_CCACHE_PROGRAM ccache)
    if(MVC2_CCACHE_PROGRAM)
        set(_NAMES)
        foreach(_DIR include src ports/port ports/third_party tools/c/lib tools/c/editor tools/c/tests tools/c/sound tools/c/third_party
                tools/c/host tools/c/cmd)
            foreach(_KIND h hpp inc inl)
                list(APPEND _NAMES ${MVC2_CCACHE_ROOT}/${_DIR}/*.${_KIND})
            endforeach()
        endforeach()
        file(GLOB_RECURSE _HEADERS RELATIVE ${MVC2_CCACHE_ROOT} CONFIGURE_DEPENDS ${_NAMES})
        list(SORT _HEADERS)
        list(JOIN _HEADERS "\n" _HEADERS)
        file(GENERATE OUTPUT ${CMAKE_BINARY_DIR}/ccache_headers.txt CONTENT "${_HEADERS}\n")
        set(CMAKE_C_COMPILER_LAUNCHER ${MVC2_CCACHE_PROGRAM} base_dir=${MVC2_CCACHE_ROOT} hash_dir=false depend_mode=true
            extra_files_to_hash=${CMAKE_BINARY_DIR}/ccache_headers.txt)
        set(CMAKE_CXX_COMPILER_LAUNCHER ${CMAKE_C_COMPILER_LAUNCHER})
    endif()
endif()
