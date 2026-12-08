#-----------------------------------------------------------------------------------------
# Irrlicht (vendored dependency of SilverCube)
#
# Builds Irrlicht 1.9 as a static library from a source tree. The source list mirrors
# source/Irrlicht/Makefile from upstream, restricted to what SilverCube uses (OpenGL +
# Burning's software renderer, no Direct3D9, no SDL/FB/console devices).
#
# Expected tree layout (set SILVERCUBE_IRRLICHT_DIR to the directory that contains it):
#   irrlicht/
#     include/*.h
#     source/Irrlicht/*.cpp, *.h, aesGladman/, bzip2/, jpeglib/, libpng/, lzma/, zlib/
#
# When SILVERCUBE_IRRLICHT_DIR is not set, CMake downloads the upstream source archive
# (github.com/zaki/irrlicht, branch master = Irrlicht 1.9 trunk) into the build tree.
#-----------------------------------------------------------------------------------------

include(FetchContent)

set(SILVERCUBE_IRRLICHT_DIR "" CACHE PATH
    "Path to an Irrlicht source tree (the directory containing include/ and source/). Empty: fetch it.")

set(SILVERCUBE_IRRLICHT_URL
    "https://github.com/zaki/irrlicht/archive/refs/heads/master.tar.gz"
    CACHE STRING "Irrlicht source archive URL used when SILVERCUBE_IRRLICHT_DIR is empty")

if(SILVERCUBE_IRRLICHT_DIR)
    set(_irr_root "${SILVERCUBE_IRRLICHT_DIR}")
    message(STATUS "SilverCube: using Irrlicht source tree at ${_irr_root}")
else()
    message(STATUS "SilverCube: fetching Irrlicht 1.9 (trunk)")
    FetchContent_Declare(
        irrlicht
        URL "${SILVERCUBE_IRRLICHT_URL}"
        DOWNLOAD_EXTRACT_TIMESTAMP ON
    )
    FetchContent_MakeAvailable(irrlicht)
    set(_irr_root "${irrlicht_SOURCE_DIR}")
endif()

set(_irr_src "${_irr_root}/source/Irrlicht")

if(NOT EXISTS "${_irr_src}/Irrlicht.cpp")
    message(FATAL_ERROR "SilverCube: '${_irr_src}' does not look like an Irrlicht source tree "
                        "(Irrlicht.cpp not found). Set SILVERCUBE_IRRLICHT_DIR to the folder "
                        "containing include/ and source/, or clear it to fetch Irrlicht.")
endif()

#-----------------------------------------------------------------------------------------
# Source list (mirrors source/Irrlicht/Makefile)
#-----------------------------------------------------------------------------------------
file(GLOB _irr_engine "${_irr_src}/*.cpp")
file(GLOB _irr_aes    "${_irr_src}/aesGladman/*.cpp")
file(GLOB _irr_lzma   "${_irr_src}/lzma/*.c")

# jpeglib / libpng / zlib / bzip2: bundled third party code
set(_irr_jpeg
    jaricom jcapimin jcapistd jcarith jccoefct jccolor jcdctmgr jchuff jcinit jcmainct
    jcmarker jcmaster jcomapi jcparam jcprepct jcsample jctrans jdapimin jdapistd jdarith
    jdatadst jdatasrc jdcoefct jdcolor jddctmgr jdhuff jdinput jdmainct jdmarker jdmaster
    jdmerge jdpostct jdsample jdtrans jerror jfdctflt jfdctfst jfdctint jidctflt jidctfst
    jidctint jmemmgr jmemnobs jquant1 jquant2 jutils)
list(TRANSFORM _irr_jpeg PREPEND "${_irr_src}/jpeglib/" OUTPUT_VARIABLE _irr_jpeg_files)
list(TRANSFORM _irr_jpeg_files APPEND ".c")

set(_irr_png png pngerror pngget pngmem pngpread pngread pngrio pngrtran pngrutil pngset
             pngtrans pngwio pngwrite pngwtran pngwutil)
list(TRANSFORM _irr_png PREPEND "${_irr_src}/libpng/" OUTPUT_VARIABLE _irr_png_files)
list(TRANSFORM _irr_png_files APPEND ".c")

set(_irr_zlib adler32 compress crc32 deflate inffast inflate inftrees trees uncompr zutil)
list(TRANSFORM _irr_zlib PREPEND "${_irr_src}/zlib/" OUTPUT_VARIABLE _irr_zlib_files)
list(TRANSFORM _irr_zlib_files APPEND ".c")

set(_irr_bzip2 blocksort bzlib bzcompress crctable decompress huffman randtable)
list(TRANSFORM _irr_bzip2 PREPEND "${_irr_src}/bzip2/" OUTPUT_VARIABLE _irr_bzip2_files)
list(TRANSFORM _irr_bzip2_files APPEND ".c")

set(_irr_cxx "${_irr_engine}" "${_irr_aes}")
set(_irr_c   "${_irr_jpeg_files}" "${_irr_png_files}" "${_irr_zlib_files}" "${_irr_bzip2_files}" "${_irr_lzma}")

# Platform specific device and driver sources
if(WIN32)
    list(FILTER _irr_cxx EXCLUDE REGEX "CIrrDeviceLinux|CIrrDeviceSDL|CIrrDeviceFB|CIrrDeviceConsole|CIrrDeviceOSX")
    list(APPEND _irr_cxx "${_irr_src}/CIrrDeviceWin32.cpp")
    set(_irr_defs NO_IRR_COMPILE_WITH_DIRECT3D_9_ NO_IRR_COMPILE_WITH_DIRECTINPUT_JOYSTICK_ NO_IRR_COMPILE_WITH_CONSOLE_DEVICE_)
    set(_irr_libs opengl32 gdi32 winmm)
elseif(APPLE)
    list(FILTER _irr_cxx EXCLUDE REGEX "CIrrDeviceWin32|CIrrDeviceLinux|CIrrDeviceSDL|CIrrDeviceFB|CIrrDeviceConsole")
    # Three sources import Cocoa: the device, its GL manager and COSOperator (sysctl/host
    # info). All must compile as Objective-C++; OBJCXX is enabled in the top-level
    # CMakeLists. COSOperator is a .cpp, so it is pulled out of the C++ glob and added
    # back to the target with the Objective-C++ dialect.
    list(REMOVE_ITEM _irr_cxx "${_irr_src}/COSOperator.cpp")
    set(_irr_objcxx "${_irr_src}/CIrrDeviceOSX.mm" "${_irr_src}/CNSOGLManager.mm"
                    "${_irr_src}/COSOperator.cpp")
    set_source_files_properties(${_irr_objcxx}
        PROPERTIES LANGUAGE OBJCXX COMPILE_OPTIONS "-x;objective-c++")
    # Irrlicht 1.9's OpenGL driver targets Windows/Linux: it wants GL 3.x+ tokens and a
    # GLX-style proc loader, neither of which Apple's legacy <OpenGL/gl.h> provides. Build
    # with the portable Burning software renderer instead; Engine::init() follows the
    # driver fallback chain, so the editor and the game work either way.
    set(_irr_defs NO_IRR_COMPILE_WITH_OPENGL_
                   NO_IRR_COMPILE_WITH_DIRECT3D_9_
                   NO_IRR_COMPILE_WITH_DIRECTINPUT_JOYSTICK_
                   NO_IRR_COMPILE_WITH_CONSOLE_DEVICE_)
    set(_irr_libs "-framework Cocoa" "-framework Carbon" "-framework IOKit"
                  "-framework CoreFoundation")
else()
    list(FILTER _irr_cxx EXCLUDE REGEX "CIrrDeviceWin32|CIrrDeviceOSX|CIrrDeviceSDL|CIrrDeviceFB|CIrrDeviceConsole")
    list(APPEND _irr_cxx "${_irr_src}/CIrrDeviceLinux.cpp")
    set(_irr_defs NO_IRR_COMPILE_WITH_DIRECT3D_9_ NO_IRR_COMPILE_WITH_DIRECTINPUT_JOYSTICK_ NO_IRR_COMPILE_WITH_CONSOLE_DEVICE_)
    set(_irr_libs GL Xxf86vm X11 Xcursor Xinerama Xrandr Xi)
endif()

#-----------------------------------------------------------------------------------------
# Build
#-----------------------------------------------------------------------------------------
add_library(irrlicht STATIC ${_irr_cxx})
target_sources(irrlicht PRIVATE ${_irr_c} ${_irr_objcxx})

# Irrlicht's headers switch between dllimport and static linkage based on _IRR_STATIC_LIB_,
# so every consumer has to see it.
target_compile_definitions(irrlicht PUBLIC _IRR_STATIC_LIB_)

# The bundled copies of zlib / libjpeg / libpng must be found before any system ones:
# Irrlicht's libpng asserts PNG_ZLIB_VERNUM == ZLIB_VERNUM and refuses a mixed pair.
target_include_directories(irrlicht
    BEFORE
    PUBLIC  "${_irr_root}/include"
    PRIVATE "${_irr_src}"
            "${_irr_src}/zlib"
            "${_irr_src}/jpeglib"
            "${_irr_src}/libpng"
)

target_compile_definitions(irrlicht PRIVATE ${_irr_defs})

# Irrlicht ships with a 1.8-era code base: build it as C++17 with GCC's default
# language dialect (gnu++17) and silence the harmless warnings of bundled libraries.
if(NOT MSVC)
    target_compile_options(irrlicht PRIVATE -w -fno-strict-aliasing)
endif()

target_link_libraries(irrlicht PUBLIC ${_irr_libs})
if(UNIX AND NOT APPLE)
    target_link_libraries(irrlicht PUBLIC pthread)
endif()

set_target_properties(irrlicht PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(SilverCube::irrlicht ALIAS irrlicht)
