cmake_minimum_required(VERSION 3.20...3.31)

#-----------------------------------------------------------------------------------------
# SilverCube - a lightweight C++ game engine built on Irrlicht
#
# Desktop build:
#   cmake -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build -j
#   ./build/silvercube_editor          (level editor)
#   ./build/silvercube                 (game runtime)
#
# Irrlicht 1.9 (OpenGL + Burning's software renderer) is compiled from source as part of
# this tree, so no system package is required. See cmake/irrlicht.cmake.
#-----------------------------------------------------------------------------------------

project(SilverCube VERSION 0.2.0 LANGUAGES C CXX)

# Irrlicht's macOS device is Objective-C++, enable it before any target uses .mm files
if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

#-----------------------------------------------------------------------------------------
# Options
#-----------------------------------------------------------------------------------------
option(SILVERCUBE_BUILD_EDITOR "Build the SilverCube level editor" ON)
option(SILVERCUBE_BUILD_GAME   "Build the SilverCube game runtime" ON)
option(SILVERCUBE_STRICT       "Enable extra warnings and warnings-as-errors" OFF)

#-----------------------------------------------------------------------------------------
# Irrlicht
#-----------------------------------------------------------------------------------------
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(irrlicht)

#-----------------------------------------------------------------------------------------
# Engine library
#-----------------------------------------------------------------------------------------
add_library(silvercube_engine STATIC src/engine.cpp)
add_library(SilverCube::engine ALIAS silvercube_engine)

target_include_directories(silvercube_engine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

# Irrlicht headers are treated as system headers: its 1.8-era code produces plenty of
# harmless warnings under -Wall (unused parameters, deprecated implicit copies, ...).
target_link_libraries(silvercube_engine PUBLIC irrlicht)

set_target_properties(silvercube_engine PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)

if(MSVC)
    target_compile_options(silvercube_engine PRIVATE /W4 /permissive-)
else()
    target_compile_options(silvercube_engine PRIVATE -Wall -Wextra -isystem ${irrlicht_SOURCE_DIR}/include)
endif()

#-----------------------------------------------------------------------------------------
# Editor and game executables
#-----------------------------------------------------------------------------------------
if(SILVERCUBE_BUILD_EDITOR)
    add_executable(silvercube_editor src/editor.cpp)
    target_link_libraries(silvercube_editor PRIVATE silvercube_engine)
    set_target_properties(silvercube_editor PROPERTIES CXX_EXTENSIONS OFF)
endif()

if(SILVERCUBE_BUILD_GAME)
    add_executable(silvercube src/game.cpp)
    target_link_libraries(silvercube PRIVATE silvercube_engine)
    set_target_properties(silvercube PROPERTIES CXX_EXTENSIONS OFF)
endif()

if(SILVERCUBE_STRICT)
    foreach(target silvercube_engine silvercube_editor silvercube)
        if(TARGET ${target})
            if(MSVC)
                target_compile_options(${target} PRIVATE /WX)
            else()
                target_compile_options(${target} PRIVATE -Werror)
            endif()
        endif()
    endforeach()
endif()

#-----------------------------------------------------------------------------------------
# Levels folder: the editor saves into levels/ next to the working directory
#-----------------------------------------------------------------------------------------
file(MAKE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/levels")
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/levels" DESTINATION "${CMAKE_BINARY_DIR}")

#-----------------------------------------------------------------------------------------
# Install
#-----------------------------------------------------------------------------------------
include(GNUInstallDirs)

install(TARGETS silvercube_engine ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES include/silvercube.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/levels" DESTINATION ${CMAKE_INSTALL_DATADIR}/SilverCube)

if(TARGET silvercube_editor)
    install(TARGETS silvercube_editor RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
if(TARGET silvercube)
    install(TARGETS silvercube RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
