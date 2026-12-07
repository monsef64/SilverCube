/**********************************************************************************************
*
*   SilverCube - Engine core
*
*   Window creation, frame loop and grid/cube helpers on top of raylib.
*   Everything here is plain raylib API: the engine layer keeps it tidy and
*   gives the demo a small, readable set of building blocks.
*
*   LICENSE: GPLv3 (see LICENSE)
*
**********************************************************************************************/

#include <math.h>
#include <stddef.h>

#include "silvercube.h"

// raymath is header only. raylib already compiles the implementation inside rcore.c,
// so only include the (static inline on GCC/Clang, plain inline on MSVC) helpers here:
// defining RAYMATH_IMPLEMENTATION would duplicate every symbol in the final binary.
#include "raymath.h"

//----------------------------------------------------------------------------------
// Defines and module state
//----------------------------------------------------------------------------------
#define SC_SOLID_BITS         (SC_GRID_SIZE*SC_GRID_SIZE)       // One bit per grid cell
#define SC_GRID_HALF          ((float)SC_GRID_SIZE*SC_GRID_CELL_SIZE*0.5f)

#define SC_MIN_CAM_DISTANCE   2.0f
#define SC_MAX_CAM_DISTANCE   250.0f
#define SC_CAM_ORBIT_SPEED    0.35f

static struct {
    bool ready;                                             // Window is up and running
    unsigned char solid[(SC_SOLID_BITS + 7)/8];             // Solid cells bitmap, 4096 cells = 512 bytes
} silver = { 0 };

//----------------------------------------------------------------------------------
// Module internal functions
//----------------------------------------------------------------------------------
static inline int grid_index(int x, int z) { return z*SC_GRID_SIZE + x; }

static bool grid_in_bounds(const SilverGrid *grid, int x, int z)
{
    return (grid != NULL) && (x >= 0) && (x < grid->size) && (z >= 0) && (z < grid->size);
}

// World position of a cell center on the grid plane (y = 0)
static Vector3 cell_center(const SilverGrid *grid, int x, int z)
{
    const float half = (float)grid->size*grid->cellSize*0.5f;

    return (Vector3){
        (float)x*grid->cellSize - half + grid->cellSize*0.5f,
        0.0f,
        (float)z*grid->cellSize - half + grid->cellSize*0.5f
    };
}

//----------------------------------------------------------------------------------
// Engine lifecycle
//----------------------------------------------------------------------------------
SilverConfig silver_config_default(void)
{
    return (SilverConfig){
        .screenWidth = SC_WINDOW_WIDTH,
        .screenHeight = SC_WINDOW_HEIGHT,
        .title = SC_WINDOW_TITLE
    };
}

void silver_init(SilverConfig config)
{
    if (silver.ready) return;

    SetTraceLogLevel(LOG_INFO);
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);

    InitWindow(config.screenWidth, config.screenHeight, config.title);

    silver.ready = true;
}

void silver_close(void)
{
    if (!silver.ready) return;

    CloseWindow();

    silver.ready = false;
    silver.solid[0] = 0; // not needed, but keeps the struct tidy for a re-init
    for (int i = 0; i < (int)sizeof(silver.solid); i++) silver.solid[i] = 0;
}

bool silver_should_close(void)
{
    return WindowShouldClose();
}

void silver_frame_begin(void)
{
    if (!silver.ready) return;

    BeginDrawing();
    ClearBackground((Color){ 14, 16, 22, 255 });
}

void silver_frame_end(void)
{
    if (!silver.ready) return;

    EndDrawing();
}

//----------------------------------------------------------------------------------
// World grid
//----------------------------------------------------------------------------------
SilverGrid silver_grid_create(void)
{
    SilverGrid grid = {
        .size = SC_GRID_SIZE,
        .cellSize = SC_GRID_CELL_SIZE
    };

    return grid;
}

void silver_grid_clear(SilverGrid *grid)
{
    (void)grid;

    for (int i = 0; i < (int)sizeof(silver.solid); i++) silver.solid[i] = 0;
}

void silver_grid_set_cell(SilverGrid *grid, int x, int z, bool solid)
{
    if (!grid_in_bounds(grid, x, z)) return;

    const int index = grid_index(x, z);

    if (solid) silver.solid[index/8] |= (unsigned char)(1u << (index%8));
    else silver.solid[index/8] &= (unsigned char)~(1u << (index%8));
}

bool silver_grid_is_solid(const SilverGrid *grid, int x, int z)
{
    if (!grid_in_bounds(grid, x, z)) return false;

    const int index = grid_index(x, z);

    return (silver.solid[index/8] & (1u << (index%8))) != 0;
}

bool silver_grid_mouse_cell(const SilverGrid *grid, Camera camera, Vector2 mouse, int *cellX, int *cellZ)
{
    if (grid == NULL) return false;

    const Ray ray = GetScreenToWorldRay(mouse, camera);

    // Intersect the ray with the grid plane (y = 0)
    if (ray.direction.y == 0.0f) return false;

    const float t = -ray.position.y/ray.direction.y;
    if (t < 0.0f) return false;

    const Vector3 hit = { ray.position.x + ray.direction.x*t, 0.0f, ray.position.z + ray.direction.z*t };
    const float half = (float)grid->size*grid->cellSize*0.5f;
    const int x = (int)floorf((hit.x + half)/grid->cellSize);
    const int z = (int)floorf((hit.z + half)/grid->cellSize);

    if (!grid_in_bounds(grid, x, z)) return false;

    if (cellX) *cellX = x;
    if (cellZ) *cellZ = z;

    return true;
}

Vector3 silver_grid_cell_center(const SilverGrid *grid, int x, int z)
{
    if (grid == NULL) return (Vector3){ 0 };

    return cell_center(grid, x, z);
}

void silver_grid_draw_floor(const SilverGrid *grid)
{
    if (grid == NULL) return;

    const float half = (float)grid->size*grid->cellSize*0.5f;

    // Solid ground under the cells, pushed down a hair to avoid z-fighting with the grid lines
    DrawPlane((Vector3){ 0.0f, -0.002f, 0.0f }, (Vector2){ half*2.0f + grid->cellSize, half*2.0f + grid->cellSize }, (Color){ 32, 36, 46, 255 });
}

//----------------------------------------------------------------------------------
// Camera
//----------------------------------------------------------------------------------
Camera silver_camera_create(const SilverGrid *grid)
{
    const float half = (grid != NULL)? (float)grid->size*grid->cellSize*0.5f : SC_GRID_HALF;

    Camera camera = { 0 };
    camera.position = (Vector3){ half*0.78f, half*0.95f, half*0.78f };
    camera.target = (Vector3){ 0.0f, 0.0f, 0.0f };
    camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    return camera;
}

void silver_camera_update(Camera *camera, const SilverGrid *grid)
{
    if (camera == NULL) return;

    (void)grid; // camera limits are global for now

    // Zoom with the mouse wheel
    const float wheel = GetMouseWheelMove();

    if (wheel != 0.0f)
    {
        Vector3 offset = Vector3Subtract(camera->position, camera->target);
        float distance = Vector3Length(offset);

        distance = Clamp(distance*(1.0f - wheel*0.1f), SC_MIN_CAM_DISTANCE, SC_MAX_CAM_DISTANCE);
        offset = Vector3Scale(Vector3Normalize(offset), distance);
        camera->position = Vector3Add(camera->target, offset);
    }

    // Orbit around the grid center while the right mouse button is held
    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
    {
        const Vector2 motion = GetMouseDelta();

        UpdateCameraPro(camera, (Vector3){ 0 }, (Vector3){ -motion.x*SC_CAM_ORBIT_SPEED, motion.y*SC_CAM_ORBIT_SPEED, 0.0f }, 0.0f);
    }
}

//----------------------------------------------------------------------------------
// Primitives
//----------------------------------------------------------------------------------
void silver_draw_cube(Vector3 center, float size, Color color)
{
    DrawCube(center, size, size, size, color);
    DrawCubeWires(center, size, size, size, (Color){ 8, 10, 14, 255 });
}

void silver_draw_cube_wires(Vector3 center, float size, Color color)
{
    DrawCubeWires(center, size, size, size, color);
}
