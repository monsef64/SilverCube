# SilverCube

SilverCube is a lightweight **C++** game engine built on [Irrlicht](https://irrlicht.sourceforge.io/), with a
small readable core, a 64 x 64 block world and a built-in level editor made with the Irrlicht GUI.

The project ships two programs:

| Program | What it is |
|---|---|
| `silvercube_editor` | Level editor: place and erase colored blocks on the 64 x 64 grid, save/load levels |
| `silvercube` | Game runtime: plays a saved level with an orbit camera |

![SilverCube editor](docs/preview.png)

```
SilverCube/
├── CMakeLists.txt              Build system (compiles Irrlicht from source)
├── cmake/irrlicht.cmake        Irrlicht 1.9 static library build
├── include/silvercube.h        Engine API (namespace silvercube)
├── src/
│   ├── engine.cpp              Engine: Irrlicht device, grid, camera, picking
│   ├── editor.cpp              Level editor (Irrlicht GUI) + headless --test
│   └── game.cpp                Game runtime
└── levels/level01.silverlevel  Sample level
```

## Requirements

- A C++17 compiler: GCC, Clang or MSVC
- [CMake](https://cmake.org/) 3.20 or newer
- Git (to clone this repository)
- A GPU with OpenGL 3.x drivers — Irrlicht also falls back to its Burning software renderer

**Irrlicht is downloaded and compiled automatically by CMake** (branch `master` of
[zaki/irrlicht](https://github.com/zaki/irrlicht), which is Irrlicht 1.9 trunk). No system package needed.
The only exception is Linux, which needs the X11/OpenGL development headers (installed below).

## Build

### Linux (Debian / Ubuntu)

```bash
sudo apt update
sudo apt install build-essential cmake git \
                 libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev \
                 libxcursor-dev libxi-dev libxext-dev libxxf86vm-dev

git clone https://github.com/monsef64/SilverCube.git
cd SilverCube

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

./build/silvercube_editor      # editor
./build/silvercube             # play the sample level
```

Fedora: `sudo dnf install gcc-c++ cmake mesa-libGL-devel libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel libXext-devel libXxf86vm-devel`

Arch: `sudo pacman -S base-devel cmake mesa libxrandr libxinerama libxcursor libxi libxxf86vm`

### Windows (MSVC / Visual Studio)

Install [Visual Studio 2022](https://visualstudio.microsoft.com/) with the *Desktop development with C++*
workload, then open a *Developer PowerShell* in the repository folder:

```powershell
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

.\build\Release\silvercube_editor.exe
.\build\Release\silvercube.exe
```

No extra dependencies: Irrlicht uses its Win32 device and OpenGL.

### macOS

```bash
xcode-select --install
brew install cmake

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

./build/silvercube_editor
```

Irrlicht's macOS device (Cocoa / NSOpenGL) is built automatically.

## The editor

| Input | Action |
|---|---|
| Left click / drag | Build a block (Build mode) or erase (Erase mode) |
| `B` / `E` / `S` | Build / Erase / Select mode |
| Right mouse drag | Orbit the camera |
| Middle mouse drag | Pan the camera |
| Mouse wheel, `+` / `-` | Zoom |
| `R` | Reset the view |
| Palette buttons | Pick the block color |
| New / Load / Save | Work with `levels/editor.silverlevel` |
| Play / Stop | Preview toggle |
| `ESC` | Quit |

The status bar shows the current mode, hovered cell and block count. The toolbar, palette and status
bar are all Irrlicht GUI widgets (`IGUIEnvironment`), styled through `IGUISkin`.

`silvercube_editor --test` runs the headless self-test of the grid and level file format (used in CI).

## The game runtime

```bash
./build/silvercube                       # loads levels/level01.silverlevel
./build/silvercube levels/my_level       # or any level file
```

| Input | Action |
|---|---|
| Right mouse drag | Orbit |
| Mouse wheel | Zoom |
| `W` `A` `S` `D` | Pan the camera over the grid |
| `R` | Reload the level file |
| `F1` | Toggle the help bar |
| `ESC` | Quit |

## Level format

Plain text, one block per line — easy to diff, hand-edit or generate:

```
# SilverCube level
size 64 64
32 32 226 184 82
33 32 196 92 74
```

## Build options

| CMake option | Default | Meaning |
|---|---|---|
| `SILVERCUBE_IRRLICHT_DIR` | *(empty)* | Path to an Irrlicht source tree; empty = download it |
| `SILVERCUBE_IRRLICHT_URL` | zaki/irrlicht master | Archive fetched when no local tree is given |
| `SILVERCUBE_BUILD_EDITOR` | `ON` | Build `silvercube_editor` |
| `SILVERCUBE_BUILD_GAME` | `ON` | Build `silvercube` |
| `SILVERCUBE_STRICT` | `OFF` | Warnings as errors for SilverCube code |

Already have Irrlicht checked out? Build offline against it:

```bash
cmake -B build -DSILVERCUBE_IRRLICHT_DIR=/path/to/irrlicht
```

## Using the engine

```cpp
#include <irrlicht.h>
#include "silvercube.h"

int main()
{
    silvercube::Engine engine;
    if (!engine.init()) return 1;

    // A 64 x 64 grid; blocks are drawn by the engine
    engine.grid().addBlock(32, 32, irr::video::SColor(255, 226, 184, 82));
    engine.rebuildGridScene();

    engine.setCameraOrbit(irr::core::vector3df(0, 0, 0), 105.0f, 45.0f, 38.0f);

    while (engine.run())
    {
        engine.draw();
    }

    return 0;
}
```

### Engine API (namespace `silvercube`)

| Function | Description |
|---|---|
| `Engine::init(Config)` / `shutdown()` | Create / destroy the Irrlicht device (OpenGL, then software fallback) |
| `Engine::run()` / `draw()` | Pump one frame / render scene + overlay |
| `engine.device()`, `.driver()`, `.scene()`, `.gui()` | Raw Irrlicht systems |
| `engine.grid()` | The 64 x 64 `Grid` |
| `Grid::addBlock()` / `removeBlock()` / `isSolid()` / `clear()` | World mutation and queries |
| `Grid::cellCenter()` | World position of a cell center (block sits on the grid plane) |
| `Engine::pickCell()` | Grid cell under a screen position (ray/plane picking) |
| `Engine::setCameraOrbit()` | Orbit camera around a target |
| `Engine::setSelectedCell()` | Highlight box on the grid plane |
| `Engine::rebuildGridScene()` | Recreate the block scene nodes (after editing or loading) |

## Continuous integration

`.github/workflows/build.yml` builds on every push and pull request:

- **Linux**: Irrlicht + engine + editor + game, then the headless self-test and an Xvfb smoke run
- **Windows**: MSVC (Win32 device)
- **macOS**: Apple Silicon (Cocoa device)

Each job uploads the binaries as a workflow artifact. The Linux build also runs
`silvercube_editor --test`, which validates the grid maths and the level file round trip.

## License

GPLv3, see [LICENSE](LICENSE). Irrlicht is zlib licensed; its license is available upstream.
