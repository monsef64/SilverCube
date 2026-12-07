cmake_minimum_required(VERSION 3.20...3.31)

#-----------------------------------------------------------------------------------------
# SilverCube - A lightweight C game engine built on raylib
#
# Typical desktop build:
#   cmake -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build -j
#   ./build/silvercube
#
# Requires: a C11 compiler and the platform SDK of raylib (see README.md).
#-----------------------------------------------------------------------------------------

project(SilverCube VERSION 0.1.0 LANGUAGES C)

# NOTE: no global CMAKE_C_EXTENSIONS / CMAKE_C_FLAGS overrides here. Fetched dependencies
# (raylib, GLFW) need their default compiler dialect (gnu11) on Linux/macOS: strict -std=c11
# hides POSIX/X11 declarations and breaks their build. Our own targets are set to c11 below.
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

#-----------------------------------------------------------------------------------------
# Options
#-----------------------------------------------------------------------------------------
option(SILVERCUBE_FETCH_RAYLIB "Download and build raylib from source (recommended)" ON)
option(SILVERCUBE_BUILD_DEMO "Build the SilverCube demo executable" ON)
option(SILVERCUBE_STRICT "Enable extra compiler warnings and warnings-as-errors" OFF)

set(RAYLIB_VERSION "5.5"
    CACHE STRING "raylib version to fetch when SILVERCUBE_FETCH_RAYLIB is ON and no local raylib is found")

#-----------------------------------------------------------------------------------------
# Dependencies: raylib
#
# Order of preference:
#   1. SILVERCUBE_RAYLIB_DIR      - a path to a raylib source tree (offline / custom builds)
#   2. find_package(raylib)       - a system installed raylib (vcpkg, pacman, apt, homebrew, ...)
#   3. FetchContent               - download the pinned raylib release and build it as part of this tree
#
# raylib is always built as a static library, and its own examples/tests/games are disabled.
#-----------------------------------------------------------------------------------------
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build static libraries" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "Disable raylib examples" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "Disable raylib games" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "Disable raylib tests" FORCE)

find_package(raylib QUIET)

if(NOT raylib_FOUND)
    if(SILVERCUBE_RAYLIB_DIR AND NOT TARGET raylib)
        message(STATUS "SilverCube: using raylib source tree at ${SILVERCUBE_RAYLIB_DIR}")
        add_subdirectory("${SILVERCUBE_RAYLIB_DIR}" "${CMAKE_BINARY_DIR}/_deps/raylib-build" EXCLUDE_FROM_ALL)
    elseif(SILVERCUBE_FETCH_RAYLIB)
        message(STATUS "SilverCube: raylib not found locally, fetching raylib ${RAYLIB_VERSION}")

        include(FetchContent)
        FetchContent_Declare(
            raylib
            URL      "https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz"
            DOWNLOAD_EXTRACT_TIMESTAMP ON
        )
        FetchContent_MakeAvailable(raylib)
    else()
        message(FATAL_ERROR "SilverCube: raylib was not found.\n"
                            "  - install raylib (or point CMake to it with -Draylib_DIR=...), or\n"
                            "  - clone raylib and pass -DSILVERCUBE_RAYLIB_DIR=/path/to/raylib, or\n"
                            "  - enable downloads with -DSILVERCUBE_FETCH_RAYLIB=ON")
    endif()
endif()

message(STATUS "SilverCube: raylib is ready")

#-----------------------------------------------------------------------------------------
# Engine library
#-----------------------------------------------------------------------------------------
set(SILVERCUBE_SOURCES
    src/silvercube.c
)

add_library(silvercube_engine STATIC ${SILVERCUBE_SOURCES})
add_library(SilverCube::engine ALIAS silvercube_engine)

target_include_directories(silvercube_engine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(silvercube_engine PUBLIC raylib)

# libm ships with the C runtime on MSVC / MinGW-w64 and is implicit on macOS
if(UNIX AND NOT APPLE)
    target_link_libraries(silvercube_engine PRIVATE m)
endif()

set_target_properties(silvercube_engine PROPERTIES
    C_VISIBILITY_PRESET hidden
    POSITION_INDEPENDENT_CODE ON
    C_EXTENSIONS OFF                     # SilverCube sources stay strict C11
)

if(MSVC)
    target_compile_options(silvercube_engine PRIVATE /W4)
else()
    target_compile_options(silvercube_engine PRIVATE -Wall -Wextra)
endif()

if(SILVERCUBE_STRICT)
    if(MSVC)
        target_compile_options(silvercube_engine PRIVATE /WX)
    else()
        target_compile_options(silvercube_engine PRIVATE -Werror)
    endif()
endif()

#-----------------------------------------------------------------------------------------
# Demo executable
#-----------------------------------------------------------------------------------------
if(SILVERCUBE_BUILD_DEMO)
    add_executable(silvercube src/main.c)
    target_link_libraries(silvercube PRIVATE silvercube_engine)
    set_target_properties(silvercube PROPERTIES C_EXTENSIONS OFF)

    if(NOT MSVC)
        target_compile_options(silvercube PRIVATE -Wall -Wextra)
        if(SILVERCUBE_STRICT)
            target_compile_options(silvercube PRIVATE -Werror)
        endif()
    endif()
endif()

#-----------------------------------------------------------------------------------------
# Install rules
#-----------------------------------------------------------------------------------------
include(GNUInstallDirs)

install(TARGETS silvercube_engine
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES include/silvercube.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

if(SILVERCUBE_BUILD_DEMO)
    install(TARGETS silvercube RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
