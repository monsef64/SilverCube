/**********************************************************************************************
*
*   SilverCube - A lightweight C++ game engine built on Irrlicht
*
*   Public API for the SilverCube engine core.
*
*   SilverCube::Engine wraps an Irrlicht device (window, OpenGL driver, scene manager,
*   GUI environment) and owns the world grid. Games and the editor build on top of it.
*
*   LICENSE: GPLv3 (see LICENSE)
*
**********************************************************************************************/

#ifndef SILVERCUBE_H
#define SILVERCUBE_H

#include <string>
#include <vector>

#include <irrlicht.h>

namespace silvercube
{

//----------------------------------------------------------------------------------
// Defines
//----------------------------------------------------------------------------------
constexpr int   kWindowWidth  = 1280;            // Default window width
constexpr int   kWindowHeight = 720;             // Default window height
constexpr int   kGridSize     = 64;              // Cells per side of the world grid
constexpr float kCellSize     = 1.0f;            // World size of one block

//----------------------------------------------------------------------------------
// Configuration
//----------------------------------------------------------------------------------
struct Config
{
    int         width  = kWindowWidth;
    int         height = kWindowHeight;
    const char *title  = "SilverCube";

    //: Renderer preference order. The first available driver is used, so the engine
    //: also runs on machines without OpenGL (Burning's software renderer).
    bool        useOpenGL = true;
};

//----------------------------------------------------------------------------------
// World grid: kGridSize x kGridSize cells, each cell holds zero or one block
//----------------------------------------------------------------------------------
struct Block
{
    int                     x = 0;
    int                     z = 0;
    irr::video::SColor      color;          // Block color (alpha ignored)
    irr::scene::IMeshSceneNode *node = nullptr;  // Scene node, owned by the scene graph
};

class Grid
{
public:
    Grid();

    int   size() const { return kGridSize; }
    float cellSize() const { return kCellSize; }

    //: Cell helpers -----------------------------------------------------------------
    static bool inBounds(int x, int z);
    irr::core::vector3df cellCenter(int x, int z) const;   // Center of the block in the cell
    bool  isSolid(int x, int z) const;                     // True when the cell holds a block
    const Block *blockAt(int x, int z) const;

    //: A ray from the camera hits the cell under the cursor ---------------------------
    bool pick(irr::scene::ISceneCollisionManager *collision, const irr::core::line3df &ray,
              int &cellX, int &cellZ) const;

    //: Mutations, all scene-node creation happens in the engine ------------------------
    bool addBlock(int x, int z, const irr::video::SColor &color);
    bool removeBlock(int x, int z);
    void clear();

    std::vector<Block> &blocks() { return m_blocks; }
    const std::vector<Block> &blocks() const { return m_blocks; }

private:
    Block *find(int x, int z);

    std::vector<Block> m_blocks;
};

//----------------------------------------------------------------------------------
// Engine: window, renderer, scene, editor world
//----------------------------------------------------------------------------------
class Engine
{
public:
    Engine();
    ~Engine();

    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    //: Lifecycle --------------------------------------------------------------------
    bool init(const Config &config = Config());
    void shutdown();
    bool run();                    //: Pumps one frame; false once the window closes
    void draw();                   //: Full frame: scene + 2D overlay hooks
    void sleep(irr::u32 ms) const;

    //: Core systems -----------------------------------------------------------------
    irr::IrrlichtDevice              *device() const { return m_device; }
    irr::video::IVideoDriver         *driver() const { return m_driver; }
    irr::scene::ISceneManager        *scene()  const { return m_scene; }
    irr::gui::IGUIEnvironment        *gui()    const { return m_gui; }
    irr::scene::ICameraSceneNode     *camera() const { return m_camera; }
    irr::video::E_DRIVER_TYPE         driverType() const { return m_driverType; }

    //: World ------------------------------------------------------------------------
    Grid &grid() { return m_grid; }
    const Grid &grid() const { return m_grid; }

    //: Camera helpers ---------------------------------------------------------------
    void setCameraOrbit(const irr::core::vector3df &target, float distance,
                        float yawDegrees, float pitchDegrees);
    irr::core::vector3df cameraTarget() const { return m_cameraTarget; }
    float cameraDistance() const { return m_cameraDistance; }
    float cameraYaw() const { return m_cameraYaw; }
    float cameraPitch() const { return m_cameraPitch; }

    //: World <-> screen -------------------------------------------------------------
    bool pickCell(const irr::core::vector2di &screenPos, int &cellX, int &cellZ) const;

    //: Helpers to place/refresh block scene nodes ------------------------------------
    void rebuildGridScene();       //: Recreates every block node (used on load)
    void refreshHighlights();      //: Hover/selection boxes on the grid plane

    void setSelectedCell(int x, int z);
    int  selectedX() const { return m_selectedX; }
    int  selectedZ() const { return m_selectedZ; }

    //: FPS / window info -------------------------------------------------------------
    irr::u32 lastFPS() const;

private:
    bool createIrrlichtDevice(const Config &config);
    void createScene();
    void createBlockNode(Block &block);
    void setNodeColor(irr::scene::IMeshSceneNode *node, const irr::video::SColor &color, bool selected);
    void drawGridLines() const;
    void drawSelectionMarkers() const;

    irr::IrrlichtDevice          *m_device = nullptr;
    irr::video::IVideoDriver     *m_driver = nullptr;
    irr::scene::ISceneManager    *m_scene = nullptr;
    irr::gui::IGUIEnvironment    *m_gui = nullptr;
    irr::scene::ICameraSceneNode *m_camera = nullptr;
    irr::video::E_DRIVER_TYPE     m_driverType = irr::video::EDT_NULL;

    Grid m_grid;

    irr::core::vector3df m_cameraTarget;
    float m_cameraDistance = 50.0f;
    float m_cameraYaw = 45.0f;
    float m_cameraPitch = 35.0f;

    int m_selectedX = -1;
    int m_selectedZ = -1;
};

} // namespace silvercube

#endif // SILVERCUBE_H
