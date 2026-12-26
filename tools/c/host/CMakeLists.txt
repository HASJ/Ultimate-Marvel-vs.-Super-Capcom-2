# Build only the generators that run on the build machine. No editor, PCRE2,
# Windows GUI or netplay dependencies from the rest of tools/c.
cmake_minimum_required(VERSION 3.21)
# the time at which the configure began to read: a file saved after it may not be what the configure read
# (tools/c/lib/build_inputs.c marks it as unsure)
file(TOUCH ${CMAKE_BINARY_DIR}/CMakeFiles/configure_started)
project(mvc2_host_generators C)
if(CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "The generators must run on the build machine; use its native compiler.")
endif()
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(MVC2_HOST_BUILD_INPUTS "Build the program that lists what the Windows port's build read" OFF)
option(MVC2_HOST_PATCH_API "Build the Windows port's patch API generator" ON)
get_filename_component(TOOLS ${CMAKE_CURRENT_SOURCE_DIR}/.. ABSOLUTE)
get_filename_component(COMPILER_DIR ${CMAKE_C_COMPILER} DIRECTORY)
if(MINGW)
    add_compile_definitions(__USE_MINGW_ANSI_STDIO=1)
endif()
# code_hash.c calls lib/sha256.c, which is not in this library: gen_unifont would then need its hash library (OpenSSL on
# POSIX hosts). A program that uses code_hash adds sha256.c and links bcrypt or OpenSSL::Crypto, as gen_patch_api does.
add_library(generator_util STATIC ${TOOLS}/lib/util.c ${TOOLS}/lib/code_hash.c ${CMAKE_CURRENT_SOURCE_DIR}/input_log_stub.c)
target_include_directories(generator_util PUBLIC ${TOOLS}/lib)

if(MINGW)
    # Keep the native executables independent of the MinGW DLL search path.
    find_library(HOST_ZLIB NAMES libz.a HINTS ${COMPILER_DIR}/../lib REQUIRED)
    find_library(HOST_UNISTRING NAMES libunistring.a HINTS ${COMPILER_DIR}/../lib REQUIRED)
else()
    find_package(ZLIB REQUIRED)
    set(HOST_ZLIB ZLIB::ZLIB)
    find_library(HOST_UNISTRING NAMES unistring REQUIRED)
endif()
# As in tools/c, the glyph tables follow libunistring's Unicode data.
# Use libunistring 1.4.2 (Unicode 17) to match the reference Python 3.15 output.
find_path(HOST_UNISTRING_INCLUDE unicase.h HINTS ${COMPILER_DIR}/../include REQUIRED)
add_executable(gen_unifont ${TOOLS}/cmd/gen_unifont.c)
target_include_directories(gen_unifont PRIVATE ${HOST_UNISTRING_INCLUDE})
if(MINGW)
    target_compile_definitions(gen_unifont PRIVATE IN_LIBUNISTRING)
endif()
target_link_libraries(gen_unifont PRIVATE generator_util ${HOST_ZLIB} ${HOST_UNISTRING})

# what a build was made from (lib/build_inputs.c): the native Windows build alone runs it
if(MVC2_HOST_BUILD_INPUTS)
    add_executable(gen_build_inputs ${CMAKE_CURRENT_SOURCE_DIR}/build_inputs_main.c ${TOOLS}/lib/build_inputs.c
                   ${TOOLS}/lib/sha256.c ${TOOLS}/lib/proc.c)
    target_link_libraries(gen_build_inputs PRIVATE generator_util bcrypt shell32)
endif()

add_executable(paint_pack ${TOOLS}/cmd/paint_pack.c)
target_link_libraries(paint_pack PRIVATE ${HOST_ZLIB} $<$<NOT:$<PLATFORM_ID:Windows>>:m>)

if(MVC2_HOST_PATCH_API)
    add_executable(gen_patch_api ${TOOLS}/cmd/gen_patch_api.c ${TOOLS}/lib/sha256.c)
    target_link_libraries(gen_patch_api PRIVATE generator_util)
    if(WIN32)
        target_sources(gen_patch_api PRIVATE ${TOOLS}/lib/proc.c)
        target_link_libraries(gen_patch_api PRIVATE bcrypt shell32)
    else()
        find_package(OpenSSL REQUIRED COMPONENTS Crypto)
        target_compile_definitions(gen_patch_api PRIVATE _POSIX_C_SOURCE=200809L)
        target_link_libraries(gen_patch_api PRIVATE OpenSSL::Crypto)
    endif()
endif()
