/**********************************************************************************************
*
*   SilverCube - game runtime
*
*   Plays a level saved by the editor. The camera can be orbited freely around the level and
*   the level file can be reloaded without restarting (useful while iterating in the editor).
*
*   Controls:
*       Right mouse drag   - orbit the camera
*       Mouse wheel        - zoom
*       WASD               - pan the orbit target over the grid
*       R                  - reload the level file
*       F1                 - toggle the block count / help overlay
*       ESC / close        - quit
*
*   Usage:
*       silvercube                       loads levels/level01.silverlevel if present
*       silvercube <levelfile>           loads a specific level
*
*   LICENSE: GPLv3 (see LICENSE)
*
**********************************************************************************************/

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include <irrlicht.h>

#include "silvercube.h"

using namespace irr;

namespace
{

constexpr float kZoomStep   = 9.0f;
constexpr float kMinDistance = 6.0f;
constexpr float kMaxDistance = 320.0f;
constexpr float kOrbitSpeed  = 0.32f;
constexpr float kPanSpeed    = 22.0f;

//: Level file reader, same format the editor writes
bool loadLevel(silvercube::Engine &engine, const std::string &path)
{
    FILE *file = fopen(path.c_str(), "rb");
    if (!file) return false;

    engine.grid().clear();

    char line[128];
    while (fgets(line, sizeof(line), file))
    {
        if ((line[0] == '#') || (line[0] == '\n') || (line[0] == '\r')) continue;

        int x = 0, z = 0;
        unsigned int r = 255, g = 255, b = 255;
        int sizeX = 0, sizeZ = 0;

        if (sscanf(line, "size %d %d", &sizeX, &sizeZ) == 2) continue;
        if (sscanf(line, "%d %d %u %u %u", &x, &z, &r, &g, &b) != 5) continue;

        engine.grid().addBlock(x, z, video::SColor(255, r, g, b));
    }

    fclose(file);
    engine.rebuildGridScene();

    return true;
}

class Game : public IEventReceiver
{
public:
    Game(silvercube::Engine &engine, std::string levelPath)
        : m_engine(engine), m_levelPath(std::move(levelPath)) {}

    bool create()
    {
        if (!m_engine.init()) return false;

        m_device = m_engine.device();
        m_driver = m_engine.driver();
        m_gui    = m_engine.gui();
        m_cursor = m_device->getCursorControl();

        m_device->setEventReceiver(this);

        m_engine.setCameraOrbit(m_target, m_distance, m_yaw, m_pitch);

        if (loadLevel(m_engine, m_levelPath)) m_loaded = true;
        else
        {
            // Fallback: the classic demo scene, one cube in the center cell
            m_engine.grid().addBlock(silvercube::kGridSize / 2, silvercube::kGridSize / 2,
                                     video::SColor(255, 226, 184, 82));
            m_engine.rebuildGridScene();
            m_loaded = false;
        }

        createHud();
        return true;
    }

    void run()
    {
        while (m_running && m_engine.run())
        {
            processInput();
            m_engine.draw();
            drawHud();
        }

        m_engine.shutdown();
    }

    bool OnEvent(const SEvent &event) override
    {
        if (event.EventType == EET_MOUSE_INPUT_EVENT)
        {
            switch (event.MouseInput.Event)
            {
            case EMIE_RMOUSE_PRESSED_DOWN: m_orbiting = true; return true;
            case EMIE_RMOUSE_LEFT_UP:      m_orbiting = false; return true;
            case EMIE_MOUSE_WHEEL:         m_wheelDelta += event.MouseInput.Wheel; return true;
            default: break;
            }
        }

        if (event.EventType == EET_KEY_INPUT_EVENT && event.KeyInput.PressedDown)
        {
            switch (event.KeyInput.Key)
            {
            case KEY_ESCAPE:    m_running = false; return true;
            case KEY_KEY_R:     reload(); return true;
            case KEY_F1:        m_showHelp = !m_showHelp; return true;
            default: break;
            }

            if ((event.KeyInput.Key == KEY_KEY_W) || (event.KeyInput.Key == KEY_KEY_S) ||
                (event.KeyInput.Key == KEY_KEY_A) || (event.KeyInput.Key == KEY_KEY_D))
            {
                m_panKeys[event.KeyInput.Key] = true;
                return true;
            }
        }

        if (event.EventType == EET_KEY_INPUT_EVENT && !event.KeyInput.PressedDown)
        {
            if ((event.KeyInput.Key == KEY_KEY_W) || (event.KeyInput.Key == KEY_KEY_S) ||
                (event.KeyInput.Key == KEY_KEY_A) || (event.KeyInput.Key == KEY_KEY_D))
            {
                m_panKeys[event.KeyInput.Key] = false;
                return true;
            }
        }

        return false;
    }

private:
    void createHud()
    {
        const s32 height = m_driver->getScreenSize().Height;

        m_help = m_gui->addStaticText(
            L"Right drag: orbit   Wheel: zoom   WASD: pan   R: reload   F1: help   ESC: quit",
            core::rect<s32>(12, height - 34, 900, height - 10), false, false, 0, -1, true);
        m_help->setBackgroundColor(video::SColor(200, 18, 21, 28));
        m_help->setOverrideColor(video::SColor(255, 226, 184, 82));

        m_info = m_gui->addStaticText(L"", core::rect<s32>(12, 12, 620, 40), false, false, 0, -1, false);
        m_info->setOverrideColor(video::SColor(255, 236, 238, 244));
    }

    void processInput()
    {
        const core::position2di mouse = m_cursor->getPosition();
        const core::position2di delta(mouse.X - m_lastMouse.X, mouse.Y - m_lastMouse.Y);
        m_lastMouse = mouse;

        if (m_orbiting)
        {
            m_yaw   += static_cast<float>(delta.X) * kOrbitSpeed;
            m_pitch += static_cast<float>(delta.Y) * kOrbitSpeed;
            applyCamera();
        }

        if (m_wheelDelta != 0.0f)
        {
            m_distance = std::min(std::max(m_distance - m_wheelDelta * kZoomStep,
                                           kMinDistance), kMaxDistance);
            m_wheelDelta = 0.0f;
            applyCamera();
        }

        // Pan the target over the grid with WASD
        float forward = 0.0f;
        float right = 0.0f;

        if (m_panKeys[KEY_KEY_W]) forward += 1.0f;
        if (m_panKeys[KEY_KEY_S]) forward -= 1.0f;
        if (m_panKeys[KEY_KEY_D]) right += 1.0f;
        if (m_panKeys[KEY_KEY_A]) right -= 1.0f;

        const u32 now = m_engine.device()->getTimer()->getTime();
        const float dt = (m_lastFrameTime != 0) ? static_cast<float>(now - m_lastFrameTime) / 1000.0f : 0.0f;
        m_lastFrameTime = now;

        if ((forward != 0.0f) || (right != 0.0f))
        {
            const float scale = std::min(dt, 0.05f);
            pan(forward * kPanSpeed * scale, right * kPanSpeed * scale);
            applyCamera();
        }
    }

    void pan(float forward, float right)
    {
        const float yaw = m_yaw * core::DEGTORAD;

        m_target.X += (std::sin(yaw) * right) + (std::cos(yaw) * forward);
        m_target.Z += (std::cos(yaw) * right) - (std::sin(yaw) * forward);

        const float half = static_cast<float>(silvercube::kGridSize) * 0.5f;
        m_target.X = std::min(std::max(m_target.X, -half), half);
        m_target.Z = std::min(std::max(m_target.Z, -half), half);
    }

    void applyCamera()
    {
        m_engine.setCameraOrbit(m_target, m_distance, m_yaw, m_pitch);
    }

    void reload()
    {
        m_loaded = loadLevel(m_engine, m_levelPath);
    }

    void drawHud()
    {
        std::wstring info = L"SilverCube";
        info += m_loaded ? L"   level loaded" : L"   demo scene (level file missing)";
        info += L"   blocks: ";
        info += core::stringw(static_cast<u32>(m_engine.grid().blocks().size())).c_str();
        info += L"   fps: ";
        info += core::stringw(m_engine.lastFPS()).c_str();

        m_info->setText(info.c_str());
        m_help->setVisible(m_showHelp);
    }

    silvercube::Engine &m_engine;
    std::string m_levelPath;

    IrrlichtDevice *m_device = nullptr;
    video::IVideoDriver *m_driver = nullptr;
    gui::IGUIEnvironment *m_gui = nullptr;
    gui::ICursorControl *m_cursor = nullptr;

    gui::IGUIStaticText *m_help = nullptr;
    gui::IGUIStaticText *m_info = nullptr;

    bool m_running = true;
    bool m_showHelp = true;
    bool m_loaded = false;
    bool m_orbiting = false;

    core::vector3df m_target;
    float m_distance = 95.0f;
    float m_yaw = 45.0f;
    float m_pitch = 36.0f;

    core::position2di m_lastMouse;
    f32 m_wheelDelta = 0.0f;
    bool m_panKeys[0x100] = {};
    u32 m_lastFrameTime = 0;
};

} // namespace

int main(int argc, char *argv[])
{
    std::string levelPath = "levels/level01.silverlevel";
    if (argc > 1) levelPath = argv[1];

    silvercube::Engine engine;
    Game game(engine, levelPath);

    if (!game.create())
    {
        fprintf(stderr, "SilverCube: could not create the Irrlicht device.\n");
        return 1;
    }

    game.run();
    return 0;
}
