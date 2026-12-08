/**********************************************************************************************
*
*   SilverCube - Engine core (Irrlicht backend)
*
*   Wraps an Irrlicht device and implements the 64 x 64 world grid of blocks.
*
*   LICENSE: GPLv3 (see LICENSE)
*
**********************************************************************************************/

#include <algorithm>
#include <cmath>

#include "silvercube.h"

using namespace irr;

namespace silvercube
{

//----------------------------------------------------------------------------------
// Grid
//----------------------------------------------------------------------------------
Grid::Grid() = default;

bool Grid::inBounds(int x, int z)
{
    return (x >= 0) && (x < kGridSize) && (z >= 0) && (z < kGridSize);
}

core::vector3df Grid::cellCenter(int x, int z) const
{
    const float half = static_cast<float>(kGridSize) * kCellSize * 0.5f;

    return core::vector3df(
        static_cast<float>(x) * kCellSize - half + kCellSize * 0.5f,
        kCellSize * 0.5f,
        static_cast<float>(z) * kCellSize - half + kCellSize * 0.5f);
}

Block *Grid::find(int x, int z)
{
    for (auto &block : m_blocks)
    {
        if ((block.x == x) && (block.z == z)) return &block;
    }

    return nullptr;
}

const Block *Grid::blockAt(int x, int z) const
{
    for (const auto &block : m_blocks)
    {
        if ((block.x == x) && (block.z == z)) return &block;
    }

    return nullptr;
}

bool Grid::isSolid(int x, int z) const
{
    return blockAt(x, z) != nullptr;
}

bool Grid::addBlock(int x, int z, const video::SColor &color)
{
    if (!inBounds(x, z) || isSolid(x, z)) return false;

    Block block;
    block.x = x;
    block.z = z;
    block.color = color;
    block.node = nullptr;

    m_blocks.push_back(block);
    return true;
}

bool Grid::removeBlock(int x, int z)
{
    for (auto it = m_blocks.begin(); it != m_blocks.end(); ++it)
    {
        if ((it->x == x) && (it->z == z))
        {
            m_blocks.erase(it);
            return true;
        }
    }

    return false;
}

void Grid::clear()
{
    m_blocks.clear();
}

bool Grid::pick(scene::ISceneCollisionManager *collision, const core::line3df &ray,
                int &cellX, int &cellZ) const
{
    if (!collision) return false;

    // Intersect the camera ray with the grid plane (y = 0): the plane spans the whole
    // grid and the cell size is 1.0, so floor() of the hit point is the cell index.
    core::plane3df plane(core::vector3df(0.0f, 0.0f, 0.0f), core::vector3df(0.0f, 1.0f, 0.0f));
    core::vector3df hit;

    if (!plane.getIntersectionWithLine(ray.start, ray.end - ray.start, hit)) return false;

    const float half = static_cast<float>(kGridSize) * kCellSize * 0.5f;
    const int x = static_cast<int>(std::floor((hit.X + half) / kCellSize));
    const int z = static_cast<int>(std::floor((hit.Z + half) / kCellSize));

    if (!inBounds(x, z)) return false;

    cellX = x;
    cellZ = z;
    return true;
}

//----------------------------------------------------------------------------------
// Engine: device and scene setup
//----------------------------------------------------------------------------------
Engine::Engine() = default;

Engine::~Engine()
{
    shutdown();
}

bool Engine::init(const Config &config)
{
    if (m_device) return true;

    if (!createIrrlichtDevice(config)) return false;

    m_driver = m_device->getVideoDriver();
    m_scene = m_device->getSceneManager();
    m_gui = m_device->getGUIEnvironment();

    if (!m_driver || !m_scene || !m_gui)
    {
        shutdown();
        return false;
    }

    createScene();

    m_device->setWindowCaption(L"SilverCube");
    return true;
}

bool Engine::createIrrlichtDevice(const Config &config)
{
    // Try hardware OpenGL first, then Burning's software renderer so the editor also
    // runs on machines without working GL drivers.
    std::vector<video::E_DRIVER_TYPE> candidates;

    if (config.useOpenGL) candidates.push_back(video::EDT_OPENGL);
    candidates.push_back(video::EDT_BURNINGSVIDEO);

    for (video::E_DRIVER_TYPE type : candidates)
    {
        m_device = createDevice(type, core::dimension2d<u32>(config.width, config.height),
                                32, false, true, false, nullptr);
        if (m_device)
        {
            m_driverType = type;
            break;
        }
    }

    return m_device != nullptr;
}

void Engine::createScene()
{
    // Camera: frames the whole grid from a fixed orbit
    m_camera = m_scene->addCameraSceneNode(nullptr, core::vector3df(0.0f, 50.0f, -50.0f));
    m_camera->setNearValue(0.5f);
    m_camera->setFarValue(4000.0f);
    m_camera->bindTargetAndRotation(true);

    m_scene->setAmbientLight(video::SColorf(0.45f, 0.45f, 0.5f));

    scene::ILightSceneNode *sun = m_scene->addLightSceneNode(nullptr,
        core::vector3df(-80.0f, 160.0f, -60.0f), video::SColorf(1.0f, 0.96f, 0.88f), 4000.0f);
    if (sun)
    {
        video::SLight light;
        light.Type = video::ELT_DIRECTIONAL;
        light.Direction = core::vector3df(0.5f, -1.0f, 0.35f);
        light.DiffuseColor = video::SColorf(1.0f, 0.96f, 0.88f);
        light.AmbientColor = video::SColorf(0.2f, 0.2f, 0.22f);
        sun->setLightData(light);
    }

    // Grid plane and the marked center cell
    setCameraOrbit(core::vector3df(0.0f, 0.0f, 0.0f), 78.0f, 45.0f, 38.0f);
}

void Engine::shutdown()
{
    if (m_device)
    {
        m_device->drop();
        m_device = nullptr;
        m_driver = nullptr;
        m_scene = nullptr;
        m_gui = nullptr;
        m_camera = nullptr;
    }
}

bool Engine::run()
{
    return (m_device != nullptr) && m_device->run();
}

void Engine::sleep(u32 ms) const
{
    if (m_device) m_device->sleep(ms);
}

//----------------------------------------------------------------------------------
// Camera
//----------------------------------------------------------------------------------
void Engine::setCameraOrbit(const core::vector3df &target, float distance,
                            float yawDegrees, float pitchDegrees)
{
    m_cameraTarget = target;
    m_cameraDistance = std::max(distance, 2.0f);
    m_cameraYaw = yawDegrees;
    m_cameraPitch = std::min(std::max(pitchDegrees, 5.0f), 88.0f);

    if (!m_camera) return;

    const float yaw = m_cameraYaw * core::DEGTORAD;
    const float pitch = m_cameraPitch * core::DEGTORAD;

    const core::vector3df offset(
        std::cos(pitch) * std::sin(yaw),
        std::sin(pitch),
        std::cos(pitch) * std::cos(yaw));

    m_camera->setPosition(m_cameraTarget + offset * m_cameraDistance);
    m_camera->setTarget(m_cameraTarget);
}

//----------------------------------------------------------------------------------
// Block scene nodes
//----------------------------------------------------------------------------------
void Engine::setNodeColor(scene::IMeshSceneNode *node, const video::SColor &color, bool selected)
{
    if (!node) return;

    video::SMaterial &material = node->getMaterial(0);
    material.DiffuseColor = color;
    material.AmbientColor = video::SColor(255,
        color.getRed() / 3, color.getGreen() / 3, color.getBlue() / 3);
    material.EmissiveColor = selected ? video::SColor(40, 40, 30, 0) : video::SColor(0, 0, 0, 0);
    material.SpecularColor = video::SColor(60, 60, 60, 60);
    material.Shininess = 20.0f;
}

void Engine::createBlockNode(Block &block)
{
    if (!m_scene) return;

    const core::vector3df center = m_grid.cellCenter(block.x, block.z);

    scene::IMeshSceneNode *node = m_scene->addCubeSceneNode(kCellSize * 0.96f, nullptr, -1, center);
    if (!node) return;

    node->setMaterialFlag(video::EMF_LIGHTING, true);
    node->setMaterialFlag(video::EMF_BACK_FACE_CULLING, true);
    setNodeColor(node, block.color, false);

    block.node = node;
}

void Engine::rebuildGridScene()
{
    // Level files can be loaded before init() (editor --test, headless tools): with no
    // scene there is nothing to rebuild, the blocks are drawn once a device exists.
    if (!m_scene) return;

    for (auto &block : m_grid.blocks())
    {
        if (block.node)
        {
            block.node->remove();
            block.node = nullptr;
        }
        createBlockNode(block);
    }
}

//----------------------------------------------------------------------------------
// Framing and overlay
//----------------------------------------------------------------------------------
void Engine::draw()
{
    if (!m_device || !m_driver) return;

    m_driver->beginScene(video::ECBF_COLOR | video::ECBF_DEPTH, video::SColor(255, 14, 16, 22));

    drawSelectionMarkers();
    m_scene->drawAll();
    drawGridLines();

    m_driver->endScene();
}

void Engine::drawGridLines() const
{
    if (!m_driver) return;

    // Thin lines over the water/ground plane: one per cell edge
    const float half = static_cast<float>(kGridSize) * kCellSize * 0.5f;
    const video::SColor lineColor(70, 120, 128, 140);

    for (int i = 0; i <= kGridSize; ++i)
    {
        const float t = -half + static_cast<float>(i) * kCellSize;

        m_driver->setMaterial(video::SMaterial());
        m_driver->draw3DLine(core::vector3df(t, 0.0f, -half), core::vector3df(t, 0.0f, half), lineColor);
        m_driver->draw3DLine(core::vector3df(-half, 0.0f, t), core::vector3df(half, 0.0f, t), lineColor);
    }
}

void Engine::drawSelectionMarkers() const
{
    if (!m_driver) return;

    // A thin square around the selected cell, 0.02 above the grid plane
    if ((m_selectedX >= 0) && (m_selectedZ >= 0))
    {
        const core::vector3df center = m_grid.cellCenter(m_selectedX, m_selectedZ);
        const float s = kCellSize * 0.5f;
        const float y = 0.01f;
        const video::SColor color(255, 240, 196, 92);

        const core::vector3df a(center.X - s, y, center.Z - s);
        const core::vector3df b(center.X + s, y, center.Z - s);
        const core::vector3df c(center.X + s, y, center.Z + s);
        const core::vector3df d(center.X - s, y, center.Z + s);

        m_driver->draw3DLine(a, b, color);
        m_driver->draw3DLine(b, c, color);
        m_driver->draw3DLine(c, d, color);
        m_driver->draw3DLine(d, a, color);
    }
}

void Engine::refreshHighlights()
{
}

void Engine::setSelectedCell(int x, int z)
{
    m_selectedX = x;
    m_selectedZ = z;
}

//----------------------------------------------------------------------------------
// Picking and scene queries
//----------------------------------------------------------------------------------
bool Engine::pickCell(const core::vector2di &screenPos, int &cellX, int &cellZ) const
{
    if (!m_scene || !m_camera) return false;

    scene::ISceneCollisionManager *collision = m_scene->getSceneCollisionManager();
    if (!collision) return false;

    const core::line3df ray = collision->getRayFromScreenCoordinates(screenPos, m_camera);

    return m_grid.pick(collision, ray, cellX, cellZ);
}

u32 Engine::lastFPS() const
{
    return m_driver ? m_driver->getFPS() : 0;
}

} // namespace silvercube
