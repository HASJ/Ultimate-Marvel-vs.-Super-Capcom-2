cmake_minimum_required(VERSION 3.20)
# the time at which the configure began to read: a file saved after it may not be what the configure read
# (tools/c/lib/build_inputs.c marks it as unsure)
file(TOUCH ${CMAKE_BINARY_DIR}/CMakeFiles/configure_started)
project(mvc2tools C)

# compile through ccache, when there is one
get_filename_component(MVC2_CCACHE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
include(${MVC2_CCACHE_ROOT}/ports/port/cmake/ccache.cmake)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes -Wmissing-prototypes)
add_compile_definitions(__USE_MINGW_ANSI_STDIO=1)
# Floats in SSE2 registers, as the port compiles the game (ports/CMakeLists.txt): the 32-bit gcc otherwise computes in
# x87's 80-bit registers and rounds twice, and a float or double result could then differ from Python's.
add_compile_options(-mfpmath=sse -msse2)

# The linker's map of a program, <build>/<program>.map: it says which members of the static libraries the program holds, so
# that its list of inputs names those alone (lib/build_inputs.c). An output of the link (a BYPRODUCT, which only a command
# after the link can have): a map that is gone is made again.
function(mvc2_link_map program)
  target_link_options(${program} PRIVATE -Wl,-Map=${program}.map)
  add_custom_command(TARGET ${program} POST_BUILD COMMAND ${CMAKE_COMMAND} -E true BYPRODUCTS ${program}.map VERBATIM)
endfunction()

# The static library: every lib/*.c.
file(GLOB MVC2TOOLS_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lib/*.c)
add_library(mvc2tools STATIC ${MVC2TOOLS_SOURCES})
target_include_directories(mvc2tools PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/lib)
# training_measure_fmt.h, the names the measuring harness and the job writers share (it includes nothing from the port).
# It lives in ports/port/training, not ports/port/include, so the game id does not move with it.
target_include_directories(mvc2tools PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../../ports/port/training)

# PCRE2 (10.49, in the MSYS2 mingw32 toolchain), linked statically so no libpcre2-8-0.dll is needed at run time.
# Only lib/pyre.c uses it; pyre.h hides it. The exact name libpcre2-8.a keeps find_library off the DLL import library.
get_filename_component(MVC2_COMPILER_DIR ${CMAKE_C_COMPILER} DIRECTORY)
find_path(PCRE2_INCLUDE_DIR pcre2.h HINTS ${MVC2_COMPILER_DIR}/../include)
find_library(PCRE2_LIBRARY NAMES libpcre2-8.a HINTS ${MVC2_COMPILER_DIR}/../lib)
if(NOT PCRE2_INCLUDE_DIR OR NOT PCRE2_LIBRARY)
  message(FATAL_ERROR "PCRE2 (pcre2.h and libpcre2-8.a) not found next to ${CMAKE_C_COMPILER}")
endif()
target_include_directories(mvc2tools SYSTEM PRIVATE ${PCRE2_INCLUDE_DIR})
target_compile_definitions(mvc2tools PUBLIC PCRE2_STATIC PCRE2_CODE_UNIT_WIDTH=8)
target_link_libraries(mvc2tools PUBLIC ${PCRE2_LIBRARY} bcrypt) # bcrypt: Windows CNG, the SHA-256 of lib/sha256.c
target_link_libraries(mvc2tools PUBLIC gdiplus) # gdiplus: Windows GDI+, the drawing of lib/art_gdip.c
target_link_libraries(mvc2tools PUBLIC winhttp ws2_32) # WinHTTP and Winsock: the HTTP calls and ports of lib/netplay_test.c

# One program per cmd/*.c, named after the file stem.
file(GLOB MVC2TOOLS_CMDS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cmd/*.c)
foreach(cmd_src IN LISTS MVC2TOOLS_CMDS)
  get_filename_component(cmd_name ${cmd_src} NAME_WE)
  add_executable(${cmd_name} ${cmd_src})
  target_link_libraries(${cmd_name} PRIVATE mvc2tools)
endforeach()
# Link zlib statically for the Unifont gzip reader, the filter sheet PNG writer and lib/png_read.c (every program links it).
# The exact name libz.a keeps find_library off the DLL import library.
find_library(ZLIB_STATIC_LIBRARY NAMES libz.a HINTS ${MVC2_COMPILER_DIR}/../lib)
if(NOT ZLIB_STATIC_LIBRARY)
  message(FATAL_ERROR "zlib not found next to ${CMAKE_C_COMPILER}: pacman -S mingw-w64-i686-zlib")
endif()
target_link_libraries(mvc2tools PUBLIC ${ZLIB_STATIC_LIBRARY})
target_link_libraries(gen_unifont PRIVATE ${ZLIB_STATIC_LIBRARY})
# GNU libunistring (in the MSYS2 mingw32 toolchain), linked statically: cmd/gen_unifont.c takes its upper case and NFD
# from it, so the table follows libunistring's Unicode version. IN_LIBUNISTRING keeps the headers from declaring its
# data (uninorm_nfd) as imported from a DLL.
find_library(UNISTRING_STATIC_LIBRARY NAMES libunistring.a HINTS ${MVC2_COMPILER_DIR}/../lib)
if(NOT UNISTRING_STATIC_LIBRARY)
  message(FATAL_ERROR "libunistring not found next to ${CMAKE_C_COMPILER}: pacman -S mingw-w64-i686-libunistring")
endif()
target_compile_definitions(gen_unifont PRIVATE IN_LIBUNISTRING)
target_link_libraries(gen_unifont PRIVATE ${UNISTRING_STATIC_LIBRARY})
target_link_libraries(make_filter_sheet PRIVATE ${ZLIB_STATIC_LIBRARY} ${UNISTRING_STATIC_LIBRARY})
target_link_options(make_filter_sheet PRIVATE -municode)
target_compile_definitions(test_mvc2_test PRIVATE MVC2_COMPILER_DIR="${MVC2_COMPILER_DIR}") # for its small builds

# The test runner: tests/runner.c plus every tests/test_*.c and test-only fixture printers.
file(GLOB MVC2TOOLS_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_*.c)
file(GLOB MVC2TOOLS_TEST_FIXTURES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/*.c)
list(SORT MVC2TOOLS_TESTS)
set(SUITE_LINES "")
foreach(test_src IN LISTS MVC2TOOLS_TESTS)
  get_filename_component(test_file ${test_src} NAME_WE)
  string(REGEX REPLACE "^test_" "" suite_name ${test_file})
  # a suite split in parts (a TEST_SUITE_PARTS(n) line, tests/test.h) is written SUITE_PARTS(name, n)
  file(STRINGS ${test_src} suite_parts REGEX "^TEST_SUITE_PARTS\\([0-9]+\\)")
  if(suite_parts)
    string(REGEX REPLACE "^TEST_SUITE_PARTS\\(([0-9]+)\\).*" "\\1" suite_parts "${suite_parts}")
    string(APPEND SUITE_LINES "SUITE_PARTS(${suite_name}, ${suite_parts})\n")
  else()
    string(APPEND SUITE_LINES "SUITE(${suite_name})\n")
  endif()
endforeach()
# Write test_suites.inc only when its text changes, so the runner is not rebuilt for nothing.
set(SUITES_INC ${CMAKE_CURRENT_BINARY_DIR}/test_suites.inc)
set(SUITES_OLD "")
if(EXISTS ${SUITES_INC})
  file(READ ${SUITES_INC} SUITES_OLD)
endif()
if(NOT "${SUITES_OLD}" STREQUAL "${SUITE_LINES}")
  file(WRITE ${SUITES_INC} "${SUITE_LINES}")
endif()

get_filename_component(MVC2_REPO_ROOT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
add_executable(tools_c_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/runner.c ${CMAKE_CURRENT_SOURCE_DIR}/tests/runner_shares.c
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/runner_reads.c ${MVC2TOOLS_TESTS} ${MVC2TOOLS_TEST_FIXTURES})
target_include_directories(tools_c_tests PRIVATE ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/tests)
# the paths of this checkout, for the two files that use them alone (the others call test_root and test_tmp): ccache would
# take a file compiled with them for another one in every checkout. The runner of the editor's tests is the same file.
set_source_files_properties(tests/runner.c tests/test_runner_shares.c PROPERTIES COMPILE_DEFINITIONS
  "MVC2_REPO_ROOT=\"${MVC2_REPO_ROOT_DIR}\";MVC2_TEST_TMP=\"${CMAKE_CURRENT_BINARY_DIR}/test_tmp\"")
target_link_libraries(tools_c_tests PRIVATE mvc2tools)
# the pages store runs the built gen_movelists (tests/test_pages_generated.c), so a build of the tests builds it too
add_dependencies(tools_c_tests gen_movelists)
add_executable(measure_cli_fixture tests/measure_cli_fixture.c)
add_dependencies(tools_c_tests measure_movelists measure_cli_fixture)
# the trace_compare suite runs the built trace_compare (tests/test_trace_compare.c)
add_dependencies(tools_c_tests trace_compare)

enable_testing()
add_test(NAME tools_c_tests COMMAND tools_c_tests)
# The fast tier (tests/runner.c --fast: seconds in all), only under `ctest -C Fast -L fast`, so a plain ctest still
# runs every suite once.
add_test(NAME tools_c_tests_fast CONFIGURATIONS Fast COMMAND tools_c_tests --fast)
set_tests_properties(tools_c_tests_fast PROPERTIES LABELS fast)
# without the mark the runners send whoever starts them to mvc2_test (docs/TESTING.md)
set_tests_properties(tools_c_tests tools_c_tests_fast PROPERTIES ENVIRONMENT MVC2_TEST_RUN=1)

# The move editor (tools/c/editor): the Tk bridge and the window modules in the library mvc2editor, their tests in
# move_editor_tests. Tcl/Tk 8.6 comes from the MSYS2 mingw32 toolchain and only the editor links it, not mvc2tools.
option(MVC2_EDITOR "Build the move editor and its tests (needs Tcl/Tk 8.6)" ON)
if(MVC2_EDITOR)
  if(CMAKE_VERSION VERSION_LESS 3.26)
    message(FATAL_ERROR
      "The move editor needs CMake 3.26 (copy_directory_if_different): -DMVC2_EDITOR=OFF leaves it out")
  endif()
  find_path(MVC2_TCL_INCLUDE_DIR tcl.h HINTS ${MVC2_COMPILER_DIR}/../include NO_DEFAULT_PATH)
  find_path(MVC2_TK_INCLUDE_DIR tk.h HINTS ${MVC2_COMPILER_DIR}/../include NO_DEFAULT_PATH)
  find_library(MVC2_TCL_LIBRARY NAMES libtcl86.dll.a HINTS ${MVC2_COMPILER_DIR}/../lib NO_DEFAULT_PATH)
  find_library(MVC2_TK_LIBRARY NAMES libtk86.dll.a HINTS ${MVC2_COMPILER_DIR}/../lib NO_DEFAULT_PATH)
  if(NOT MVC2_TCL_INCLUDE_DIR OR NOT MVC2_TK_INCLUDE_DIR OR NOT MVC2_TCL_LIBRARY OR NOT MVC2_TK_LIBRARY)
    message(FATAL_ERROR
      "Tcl/Tk 8.6 not found next to ${CMAKE_C_COMPILER}: pacman -S mingw-w64-i686-tcl mingw-w64-i686-tk")
  endif()

  # Every editor/*.c but main.c and bench_main.c (the programs' entries). Only editor/tkc.c includes tcl.h and tk.h.
  file(GLOB MVC2EDITOR_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/editor/*.c)
  list(FILTER MVC2EDITOR_SOURCES EXCLUDE REGEX "/(bench_)?main\\.c$")
  # One of the game's sounds made into samples (sound/sound_render.h), for the editor's Play: the PC port's sound code
  # (ports/port/snd) built as the port builds it, with sound/port_host.c in the game's place. Its warnings are the
  # port's to keep.
  set(MVC2_PORT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../ports/port)
  set(MVC2_PORT_SOUND ${MVC2_PORT_DIR}/snd/arm7.c ${MVC2_PORT_DIR}/snd/aica.c ${MVC2_PORT_DIR}/snd/aica_dsp_jit.c
    ${MVC2_PORT_DIR}/snd/snd_drv.c ${MVC2_PORT_DIR}/snd/snd_nl.c)
  add_library(mvc2sound STATIC ${CMAKE_CURRENT_SOURCE_DIR}/sound/sound_render.c
    ${CMAKE_CURRENT_SOURCE_DIR}/sound/port_host.c ${MVC2_PORT_SOUND})
  set_target_properties(mvc2sound PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
  set_source_files_properties(${MVC2_PORT_SOUND} PROPERTIES COMPILE_OPTIONS "-w")
  target_compile_options(mvc2sound PRIVATE -fwrapv -fno-strict-aliasing -fsigned-char -O2)
  target_include_directories(mvc2sound PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/sound PRIVATE ${MVC2_PORT_DIR}/include
    ${MVC2_PORT_DIR}/sys ${MVC2_PORT_DIR}/render ${MVC2_PORT_DIR}/nl ${MVC2_PORT_DIR}/snd)
  target_link_libraries(mvc2sound PUBLIC mvc2tools)
  add_library(mvc2editor STATIC ${MVC2EDITOR_SOURCES})
  target_include_directories(mvc2editor PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/editor)
  target_include_directories(mvc2editor SYSTEM PRIVATE ${MVC2_TCL_INCLUDE_DIR} ${MVC2_TK_INCLUDE_DIR})
  target_link_libraries(mvc2editor PUBLIC mvc2tools mvc2sound ${MVC2_TCL_LIBRARY} ${MVC2_TK_LIBRARY} dwmapi winmm)

  # The editor runs without MSYS2 on the PATH: Tcl, Tk and the DLLs they need go beside the programs, and the script
  # folders under tcl/ (Tk loads msgcat from tcl8). Every target that links mvc2editor gets them. They are copied when
  # one of the DLLs is another (a new Tcl/Tk brings its scripts and its DLLs together) or a copy is gone, not in every
  # build: eight programs to start and a thousand files to compare, for nothing. A single script changed or gone is not noticed:
  # delete tcl/ in the build folder, and the next build copies everything again.
  get_filename_component(MVC2_COMPILER_ROOT ${MVC2_COMPILER_DIR}/.. ABSOLUTE)
  set(MVC2EDITOR_COPY "")
  set(MVC2EDITOR_DLLS "")
  set(MVC2EDITOR_DLL_COPIES "")
  foreach(dll tcl86.dll tk86.dll zlib1.dll libgcc_s_dw2-1.dll libwinpthread-1.dll)
    if(NOT EXISTS ${MVC2_COMPILER_DIR}/${dll})
      message(FATAL_ERROR "${dll} not found next to ${CMAKE_C_COMPILER}")
    endif()
    list(APPEND MVC2EDITOR_COPY COMMAND ${CMAKE_COMMAND} -E copy_if_different ${MVC2_COMPILER_DIR}/${dll}
      ${CMAKE_CURRENT_BINARY_DIR})
    list(APPEND MVC2EDITOR_DLLS ${MVC2_COMPILER_DIR}/${dll})
    list(APPEND MVC2EDITOR_DLL_COPIES ${CMAKE_CURRENT_BINARY_DIR}/${dll})
  endforeach()
  foreach(dir tcl8.6 tk8.6 tcl8)
    if(NOT IS_DIRECTORY ${MVC2_COMPILER_ROOT}/lib/${dir})
      message(FATAL_ERROR
        "${MVC2_COMPILER_ROOT}/lib/${dir} not found: pacman -S mingw-w64-i686-tcl mingw-w64-i686-tk")
    endif()
    list(APPEND MVC2EDITOR_COPY COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
      ${MVC2_COMPILER_ROOT}/lib/${dir} ${CMAKE_CURRENT_BINARY_DIR}/tcl/${dir})
  endforeach()
  # the stamp lies in tcl/, so that it goes when the folder does
  add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/tcl/copied ${MVC2EDITOR_DLL_COPIES}
    ${MVC2EDITOR_COPY} COMMAND ${CMAKE_COMMAND} -E touch ${CMAKE_CURRENT_BINARY_DIR}/tcl/copied
    DEPENDS ${MVC2EDITOR_DLLS}
    COMMENT "Copying Tcl/Tk beside the editor's programs" VERBATIM)
  add_custom_target(mvc2editor_runtime DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/tcl/copied ${MVC2EDITOR_DLL_COPIES})
  add_dependencies(mvc2editor mvc2editor_runtime)

  # The editor's tests: tests/runner.c plus every editor/tests/test_*.c, with their own test_suites.inc.
  file(GLOB MVC2EDITOR_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/editor/tests/test_*.c)
  list(SORT MVC2EDITOR_TESTS)
  set(EDITOR_SUITE_LINES "")
  foreach(test_src IN LISTS MVC2EDITOR_TESTS)
    get_filename_component(test_file ${test_src} NAME_WE)
    string(REGEX REPLACE "^test_" "" suite_name ${test_file})
    file(STRINGS ${test_src} suite_parts REGEX "^TEST_SUITE_PARTS\\([0-9]+\\)")
    if(suite_parts)
      string(REGEX REPLACE "^TEST_SUITE_PARTS\\(([0-9]+)\\).*" "\\1" suite_parts "${suite_parts}")
      string(APPEND EDITOR_SUITE_LINES "SUITE_PARTS(${suite_name}, ${suite_parts})\n")
    else()
      string(APPEND EDITOR_SUITE_LINES "SUITE(${suite_name})\n")
    endif()
  endforeach()
  set(EDITOR_SUITES_INC ${CMAKE_CURRENT_BINARY_DIR}/editor_tests/test_suites.inc)
  set(EDITOR_SUITES_OLD "")
  if(EXISTS ${EDITOR_SUITES_INC})
    file(READ ${EDITOR_SUITES_INC} EDITOR_SUITES_OLD)
  endif()
  if(NOT "${EDITOR_SUITES_OLD}" STREQUAL "${EDITOR_SUITE_LINES}")
    file(WRITE ${EDITOR_SUITES_INC} "${EDITOR_SUITE_LINES}")
  endif()
  add_executable(move_editor_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/runner.c ${CMAKE_CURRENT_SOURCE_DIR}/tests/runner_shares.c
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/runner_reads.c
    ${CMAKE_CURRENT_SOURCE_DIR}/editor/tests/key_event_fixture.c ${CMAKE_CURRENT_SOURCE_DIR}/editor/tests/scratch_fixture.c
    ${MVC2EDITOR_TESTS})
  target_include_directories(move_editor_tests PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/editor_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_include_directories(move_editor_tests SYSTEM PRIVATE ${MVC2_TCL_INCLUDE_DIR})
  target_link_libraries(move_editor_tests PRIVATE mvc2editor)
  add_test(NAME move_editor_tests COMMAND move_editor_tests)
  add_test(NAME move_editor_tests_fast CONFIGURATIONS Fast COMMAND move_editor_tests --fast)
  set_tests_properties(move_editor_tests_fast PROPERTIES LABELS fast)
  set_tests_properties(move_editor_tests move_editor_tests_fast PROPERTIES ENVIRONMENT MVC2_TEST_RUN=1)

  # The program: the Windows GUI subsystem, so that no console window opens.
  # move_editor.rc holds the icon (Strider's Formation B), which app_shell.c also gives the Tk windows.
  enable_language(RC)
  add_executable(move_editor WIN32 ${CMAKE_CURRENT_SOURCE_DIR}/editor/main.c ${CMAKE_CURRENT_SOURCE_DIR}/editor/move_editor.rc)
  set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/editor/move_editor.rc PROPERTIES
    OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/editor/move_editor.ico)
  target_link_libraries(move_editor PRIVATE mvc2editor)
  target_link_options(move_editor PRIVATE -Wl,--large-address-aware)

  # The bench: loads characters into the withdrawn editor and leaves the timing spans (MVC2_TIMING) and its peak memory.
  # A console program, built like move_editor_tests (no large-address flag), so its memory is the tests' memory.
  add_executable(move_editor_bench ${CMAKE_CURRENT_SOURCE_DIR}/editor/bench_main.c)
  target_link_libraries(move_editor_bench PRIVATE mvc2editor psapi)
endif()

# What each program was made from: <build>/build_inputs/<program>.txt (lib/build_inputs.h), written at the end of a
# full build that linked a program or configured again, and only when it changed. A build that did neither leaves every
# list as it is: whatever a program was made from makes it link again. While a list names a file it is not sure of, the
# output "sure" is missing and each build lists again. The program that writes them is the one the port's build uses.
set(BUILD_INPUTS_PROGRAMS)
foreach(cmd_src IN LISTS MVC2TOOLS_CMDS)
  get_filename_component(cmd_name ${cmd_src} NAME_WE)
  list(APPEND BUILD_INPUTS_PROGRAMS ${cmd_name})
endforeach()
list(APPEND BUILD_INPUTS_PROGRAMS tools_c_tests measure_cli_fixture)
if(MVC2_EDITOR)
  list(APPEND BUILD_INPUTS_PROGRAMS move_editor move_editor_bench move_editor_tests)
endif()
set(BUILD_INPUTS_FILES)
set(BUILD_INPUTS_LISTS)
foreach(program IN LISTS BUILD_INPUTS_PROGRAMS)
  mvc2_link_map(${program})
  list(APPEND BUILD_INPUTS_FILES $<TARGET_FILE_NAME:${program}>)
  list(APPEND BUILD_INPUTS_LISTS ${CMAKE_CURRENT_BINARY_DIR}/build_inputs/${program}.txt)
endforeach()
add_executable(gen_build_inputs ${CMAKE_CURRENT_SOURCE_DIR}/host/build_inputs_main.c)
target_link_libraries(gen_build_inputs PRIVATE mvc2tools)
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/build_inputs/sure ${BUILD_INPUTS_LISTS}
  COMMAND gen_build_inputs --root ${MVC2_REPO_ROOT_DIR} --build ${CMAKE_CURRENT_BINARY_DIR}
    --each ${CMAKE_CURRENT_BINARY_DIR}/build_inputs --sure ${CMAKE_CURRENT_BINARY_DIR}/build_inputs/sure ${BUILD_INPUTS_FILES}
  DEPENDS gen_build_inputs ${BUILD_INPUTS_PROGRAMS} ${CMAKE_BINARY_DIR}/CMakeFiles/configure_started ${CMAKE_C_COMPILER}
  COMMENT "Listing what the programs were made from" VERBATIM)
add_custom_target(tools_c_build_inputs ALL DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/build_inputs/sure ${BUILD_INPUTS_LISTS})
