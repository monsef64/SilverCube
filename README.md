# SilverCube

SilverCube is a lightweight C game engine built on [raylib](https://www.raylib.com/), with a small, readable
core for 2D and 3D games and an old-world style.

The demo opens a window with a **64 x 64 world grid** and **one cube in the center**. The cube is shown
automatically at startup and can be hidden/shown again with the **C** key.

![SilverCube demo](docs/preview.png)

*(Software render of the demo scene, generated from the same camera math and colors as `src/main.c`.)*

```
SilverCube/
├── CMakeLists.txt              Build system (fetches and compiles raylib automatically)
├── include/silvercube.h        Public engine API
├── src/
│   ├── silvercube.c            Engine core: window, frame loop, grid, camera, primitives
│   └── main.c                  Demo: 64x64 grid + center cube toggled with C
└── .github/workflows/build.yml GitHub Actions: compiles the engine on Linux, Windows and macOS
```

## Requirements

- A C11 compiler: GCC, Clang or MSVC
- [CMake](https://cmake.org/) 3.20 or newer
- Git (only to clone this repository)
- A GPU with OpenGL 3.3 drivers

raylib itself is downloaded and compiled automatically by CMake, so nothing else has to be installed.
The only exception is Linux, which needs the X11/OpenGL development headers (installed below).

## Build on your PC

### Linux (Debian / Ubuntu)

```bash
sudo apt update
sudo apt install build-essential cmake git \
                 libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev \
                 libxcursor-dev libxi-dev libxext-dev

git clone https://github.com/monsef64/SilverCube.git
cd SilverCube

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

./build/silvercube
```

Fedora: `sudo dnf install gcc cmake mesa-libGL-devel libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel libXext-devel`

Arch: `sudo pacman -S base-devel cmake mesa`

### Windows (MSVC / Visual Studio)

Install [Visual Studio 2022](https://visualstudio.microsoft.com/) with the *Desktop development with C++*
workload, then open a *Developer PowerShell* in the repository folder:

```powershell
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

.\build\Release\silvercube.exe
```

No extra dependencies: raylib compiles its own windowing layer (GLFW) and links DirectX/OpenGL through Windows.

### Windows (MinGW)

```bash
gcc --version   # MinGW-w64 in PATH
cmake -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/silvercube.exe
```

### macOS

```bash
xcode-select --install
brew install cmake

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/silvercube
```

If CMake cannot find its Xcode toolchain, run `cmake -B build -G Xcode` instead.

## Build options

| CMake option              | Default | Meaning                                                   |
|---------------------------|---------|-----------------------------------------------------------|
| `SILVERCUBE_FETCH_RAYLIB` | `ON`    | Download raylib and build it as part of the project        |
| `SILVERCUBE_BUILD_DEMO`   | `ON`    | Build the `silvercube` demo executable                     |
| `SILVERCUBE_STRICT`       | `OFF`   | Treat warnings as errors                                   |
| `RAYLIB_VERSION`          | `5.5`   | raylib release fetched when no local raylib is found       |

Already have raylib installed (vcpkg, pacman, apt, Homebrew)? CMake uses `find_package(raylib)` first.
Have raylib checked out somewhere? Point CMake at it:

```bash
cmake -B build -DSILVERCUBE_FETCH_RAYLIB=OFF -DSILVERCUBE_RAYLIB_DIR=/path/to/raylib
```

The engine library is also exported as the CMake target `SilverCube::engine` and can be installed with
`cmake --install build --prefix /your/prefix` (library + `silvercube.h`).

## The demo

| Input        | Action                 |
|--------------|------------------------|
| `C`          | Show / hide the center cube |
| Right mouse  | Orbit the camera around the grid center (drag right → view turns right) |
| Mouse wheel  | Zoom in / out          |
| `ESC`        | Quit                   |

The mouse hovered cell is outlined in blue.

## Using the engine in a game

```c
#include "silvercube.h"

int main(void)
{
    silver_init(silver_config_default());

    SilverGrid grid = silver_grid_create();
    Camera camera = silver_camera_create(&grid);

    silver_grid_set_cell(&grid, 32, 32, true);   // a cube in the center cell

    while (!silver_should_close())
    {
        silver_camera_update(&camera, &grid);

        silver_frame_begin();
            BeginMode3D(camera);
                silver_grid_draw_floor(&grid);
                DrawGrid(grid.size, grid.cellSize);

                for (int z = 0; z < grid.size; z++)
                    for (int x = 0; x < grid.size; x++)
                        if (silver_grid_is_solid(&grid, x, z))
                        {
                            Vector3 c = silver_grid_cell_center(&grid, x, z);
                            silver_draw_cube((Vector3){ c.x, 0.48f, c.z }, 0.96f, (Color){ 226, 184, 82, 255 });
                        }
            EndMode3D();
        silver_frame_end();
    }

    silver_close();
    return 0;
}
```

### Engine API

| Function | Description |
|----------|-------------|
| `silver_config_default()` | Default window configuration (1280x720, "SilverCube") |
| `silver_init(config)` / `silver_close()` | Create / destroy the window and engine state |
| `silver_should_close()` | `true` when ESC is pressed or the window is closed |
| `silver_frame_begin()` / `silver_frame_end()` | Frame drawing brackets |
| `silver_grid_create()` | 64 x 64 grid with 1.0 world units per cell |
| `silver_grid_set_cell()` / `silver_grid_is_solid()` | Write / read a cell |
| `silver_grid_clear()` | Remove every solid cell |
| `silver_grid_cell_center()` | World position of a cell center on the grid plane |
| `silver_grid_mouse_cell()` | Grid cell under the mouse cursor |
| `silver_grid_draw_floor()` | Ground plane under the cells |
| `silver_camera_create()` / `silver_camera_update()` | Orbit camera framing the grid |
| `silver_draw_cube()` / `silver_draw_cube_wires()` | Cube primitives with dark edges |

## Continuous integration

`.github/workflows/build.yml` compiles the engine and demo on every push and pull request:

- **Linux** (Ubuntu): raylib + GLFW/X11, followed by a headless smoke test under `xvfb`
- **Windows**: MSVC with raylib's bundled GLFW, no extra dependencies
- **macOS**: Apple Silicon build

Each job builds with `-DSILVERCUBE_STRICT=ON` (warnings as errors) and uploads the executable as a
workflow artifact. The Linux job also runs the demo under `xvfb` to prove it opens and renders.
Download the latest binaries from the [Actions tab](../../actions/workflows/build.yml).

## License

GPLv3, see [LICENSE](LICENSE).
