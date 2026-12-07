/**********************************************************************************************
*
*   SilverCube - A lightweight C game engine built on raylib
*
*   Public API for the SilverCube engine core.
*   Link against the `silvercube_engine` library and include this header.
*
*   LICENSE: GPLv3 (see LICENSE)
*
**********************************************************************************************/

#ifndef SILVERCUBE_H
#define SILVERCUBE_H

#include <stdbool.h>

#include "raylib.h"

#if defined(__cplusplus)
extern "C" {
#endif

//----------------------------------------------------------------------------------
// Defines
//----------------------------------------------------------------------------------
// Default window
#define SC_WINDOW_WIDTH       1280
#define SC_WINDOW_HEIGHT      720
#define SC_WINDOW_TITLE       "SilverCube"

// World grid
#define SC_GRID_SIZE          64         // Cells per side of the world grid (cubes)
#define SC_GRID_CELL_SIZE     1.0f       // World size of one grid cell

//----------------------------------------------------------------------------------
// Types and Structures Definition
//----------------------------------------------------------------------------------
// Engine configuration, usually built with silver_config_default()
typedef struct SilverConfig {
    int screenWidth;
    int screenHeight;
    const char *title;
} SilverConfig;

// A world grid made of SC_GRID_SIZE x SC_GRID_SIZE cube cells
typedef struct SilverGrid {
    int size;                // Cells per side
    float cellSize;          // World size of one cell
} SilverGrid;

//----------------------------------------------------------------------------------
// Engine functions
//----------------------------------------------------------------------------------
// Engine lifecycle
SilverConfig silver_config_default(void);              // Default engine configuration
void silver_init(SilverConfig config);                 // Create the window and initialize the engine
void silver_close(void);                               // Shut down the engine and close the window
bool silver_should_close(void);                        // Check if the window should close (ESC or close button)
void silver_frame_begin(void);                         // Begin drawing a frame
void silver_frame_end(void);                           // End drawing a frame

// World grid
SilverGrid silver_grid_create(void);                   // Create a default world grid
void silver_grid_clear(SilverGrid *grid);              // Remove every solid cell
void silver_grid_set_cell(SilverGrid *grid, int x, int z, bool solid);   // Make a cell solid or empty
bool silver_grid_is_solid(const SilverGrid *grid, int x, int z);         // Check if a cell is solid
bool silver_grid_mouse_cell(const SilverGrid *grid, Camera camera, Vector2 mouse, int *cellX, int *cellZ); // Cell under the mouse cursor
Vector3 silver_grid_cell_center(const SilverGrid *grid, int x, int z);   // World position of a cell center (on the grid plane)
void silver_grid_draw_floor(const SilverGrid *grid);   // Draw the solid ground under the cells

// Camera
Camera silver_camera_create(const SilverGrid *grid);   // Create an orbit camera framing the whole grid
void silver_camera_update(Camera *camera, const SilverGrid *grid);        // Right mouse drag orbits, wheel zooms

// Primitives
void silver_draw_cube(Vector3 center, float size, Color color);             // Filled cube with dark edges
void silver_draw_cube_wires(Vector3 center, float size, Color color);       // Wireframe cube

#if defined(__cplusplus)
}
#endif

#endif // SILVERCUBE_H
