/**********************************************************************************************
*
*   SilverCube - A lightweight C game engine built on raylib
*
*   SilverCube demo: a 64 x 64 world grid with a cube sitting in the center.
*   The cube is created and removed with the C key.
*
*   Controls:
*       C               - toggle the center cube
*       Right mouse     - orbit the camera
*       Mouse wheel     - zoom
*       ESC / close     - quit
*
*   LICENSE: GPLv3 (see LICENSE)
*
**********************************************************************************************/

#include "silvercube.h"

//----------------------------------------------------------------------------------
// Defines and module state
//----------------------------------------------------------------------------------
#define SC_CENTER_CELL        (SC_GRID_SIZE/2)              // Cell (32,32) of the 64x64 grid
#define SC_CUBE_SIZE          (SC_GRID_CELL_SIZE*0.96f)     // A hair smaller than the cell
#define SC_CUBE_HALF          (SC_CUBE_SIZE*0.5f)

#define SC_COLOR_CUBE         (Color){ 226, 184, 82, 255 }  // Warm old-world gold
#define SC_COLOR_CUBE_EDGE    (Color){ 36, 28, 12, 255 }
#define SC_COLOR_TEXT         (Color){ 236, 238, 244, 255 }
#define SC_COLOR_TEXT_DIM     (Color){ 142, 150, 166, 255 }

static SilverGrid grid;
static Camera camera;
static bool centerCube = false;

//----------------------------------------------------------------------------------
// Module functions
//----------------------------------------------------------------------------------
// A cell sits on the grid plane, so cubes are lifted by half their size
static Vector3 cell_cube_center(int x, int z)
{
    Vector3 center = silver_grid_cell_center(&grid, x, z);
    center.y = SC_CUBE_HALF;

    return center;
}

static void draw_world(void)
{
    BeginMode3D(camera);
        silver_grid_draw_floor(&grid);
        DrawGrid(grid.size, grid.cellSize);

        // Every solid cell is a cube standing on the grid
        for (int z = 0; z < grid.size; z++)
        {
            for (int x = 0; x < grid.size; x++)
            {
                if (!silver_grid_is_solid(&grid, x, z)) continue;

                silver_draw_cube(cell_cube_center(x, z), SC_CUBE_SIZE, SC_COLOR_CUBE);
            }
        }

        // Highlight the cell under the mouse cursor
        int hoverX = 0, hoverZ = 0;

        if (silver_grid_mouse_cell(&grid, camera, GetMousePosition(), &hoverX, &hoverZ))
        {
            Vector3 center = silver_grid_cell_center(&grid, hoverX, hoverZ);
            DrawCubeWires((Vector3){ center.x, 0.0f, center.z }, grid.cellSize, 0.01f, grid.cellSize, (Color){ 90, 170, 255, 255 });
        }

    EndMode3D();
}

static void draw_hud(void)
{
    DrawText("SilverCube", 16, 12, 30, SC_COLOR_TEXT);
    DrawText(TextFormat("World grid: %d x %d cells (%d cubes)", grid.size, grid.size, grid.size*grid.size), 16, 48, 18, SC_COLOR_TEXT_DIM);
    DrawText("C - toggle center cube", 16, 74, 18, SC_COLOR_TEXT_DIM);
    DrawText("Right mouse - orbit   Wheel - zoom   ESC - quit", 16, 98, 18, SC_COLOR_TEXT_DIM);

    if (centerCube) DrawText("Center cube: ON", 16, 124, 18, SC_COLOR_CUBE);
    else DrawText("Center cube: OFF", 16, 124, 18, SC_COLOR_TEXT_DIM);

    DrawFPS(GetScreenWidth() - 96, 12);
}

//----------------------------------------------------------------------------------
// Main entry point
//----------------------------------------------------------------------------------
int main(void)
{
    silver_init(silver_config_default());

    grid = silver_grid_create();
    camera = silver_camera_create(&grid);

    // The center cube starts disabled: the ground of cell (32,32) is empty, C puts a cube on it
    //silver_grid_set_cell(&grid, SC_CENTER_CELL, SC_CENTER_CELL, true);

    while (!silver_should_close())
    {
        if (IsKeyPressed(KEY_C))
        {
            centerCube = !centerCube;
            silver_grid_set_cell(&grid, SC_CENTER_CELL, SC_CENTER_CELL, centerCube);
        }

        silver_camera_update(&camera, &grid);

        silver_frame_begin();
            draw_world();
            draw_hud();
        silver_frame_end();
    }

    silver_close();

    return 0;
}
