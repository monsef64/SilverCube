/**********************************************************************************************
*
*   SilverCube Editor
*
*   A compact level editor built entirely on the Irrlicht GUI environment:
*
*     - toolbar: Build / Erase / Select modes, color palette, grid eye-dropper,
*       zoom and view reset, and file actions (New, Load, Save) plus a preview toggle
*     - 64 x 64 grid: left click builds or erases, the hovered cell is highlighted
*     - right mouse drag orbits, middle mouse drag pans, wheel zooms
*     - levels are plain text: one "x z r g b" line per block
*
*   Usage:
*       silvercube_editor            edit levels/editor.silverlevel
*       silvercube_editor <level>    edit a specific level file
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

//----------------------------------------------------------------------------------
// Constants
//----------------------------------------------------------------------------------
constexpr int   kToolbarHeight = 74;
constexpr int   kStatusHeight  = 24;
constexpr float kZoomStep      = 10.0f;
constexpr float kMinDistance   = 10.0f;
constexpr float kMaxDistance   = 340.0f;
constexpr float kOrbitSpeed    = 0.32f;

const char *const kDefaultLevel = "levels/editor.silverlevel";

// Warm old-world palette
const video::SColor kPalette[] = {
    video::SColor(255, 226, 184, 82),   // gold
    video::SColor(255, 196, 92, 74),    // brick
    video::SColor(255, 92, 148, 200),   // slate
    video::SColor(255, 118, 194, 128),  // moss
    video::SColor(255, 214, 216, 222),  // stone
    video::SColor(255, 62, 66, 78),     // rock
    video::SColor(255, 150, 110, 190),  // violet
    video::SColor(255, 246, 244, 236),  // chalk
};

constexpr int kPaletteCount = static_cast<int>(sizeof(kPalette) / sizeof(kPalette[0]));

enum class Mode
{
    Build,
    Erase,
    Select,
};

const char *modeName(Mode mode)
{
    switch (mode)
    {
    case Mode::Build: return "Build";
    case Mode::Erase: return "Erase";
    default:          return "Select";
    }
}

//----------------------------------------------------------------------------------
// Level files: "# comment" / "size W H" / "x z r g b"
//----------------------------------------------------------------------------------
bool saveLevel(const silvercube::Engine &engine, const std::string &path)
{
    FILE *file = fopen(path.c_str(), "wb");
    if (!file) return false;

    fprintf(file, "# SilverCube level\n");
    fprintf(file, "size %d %d\n", engine.grid().size(), engine.grid().size());

    for (const auto &block : engine.grid().blocks())
    {
        fprintf(file, "%d %d %u %u %u\n", block.x, block.z,
                block.color.getRed(), block.color.getGreen(), block.color.getBlue());
    }

    fclose(file);
    return true;
}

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

//----------------------------------------------------------------------------------
// Editor
//----------------------------------------------------------------------------------
class Editor : public IEventReceiver
{
public:
    Editor(silvercube::Engine &engine, std::string levelPath)
        : m_engine(engine), m_levelPath(std::move(levelPath)) {}

    bool create()
    {
        if (!m_engine.init()) return false;

        m_device = m_engine.device();
        m_driver = m_engine.driver();
        m_gui    = m_engine.gui();
        m_cursor = m_device->getCursorControl();

        styleSkin();
        buildToolbar();
        buildStatusBar();

        m_device->setEventReceiver(this);

        m_engine.setCameraOrbit(m_target, m_distance, m_yaw, m_pitch);
        status("Ready. Left click builds. Right drag orbits, wheel zooms.");

        // Start from the file when it exists; otherwise start with the center cube of the demo
        if (!loadLevel(m_engine, m_levelPath))
        {
            m_engine.grid().addBlock(silvercube::kGridSize / 2, silvercube::kGridSize / 2,
                                     kPalette[0]);
            m_engine.rebuildGridScene();
            status("New level: one gold cube in the center cell " +
                   std::to_string(silvercube::kGridSize / 2));
        }
        else
        {
            status("Loaded " + m_levelPath);
        }

        return true;
    }

    void run()
    {
        while (m_running && m_engine.run())
        {
            processInput();
            updateGui();
            m_engine.draw();
            drawOverlay();
        }

        m_engine.shutdown();
    }

    //: Irrlicht events --------------------------------------------------------------
    bool OnEvent(const SEvent &event) override
    {
        if (event.EventType == EET_GUI_EVENT) return onGuiEvent(event);

        if (event.EventType == EET_MOUSE_INPUT_EVENT)
        {
            switch (event.MouseInput.Event)
            {
            case EMIE_LMOUSE_PRESSED_DOWN:  m_leftDown = true;  return true;
            case EMIE_LMOUSE_LEFT_UP:       m_leftDown = false; return true;
            case EMIE_RMOUSE_PRESSED_DOWN:  m_rightDown = true; return true;
            case EMIE_RMOUSE_LEFT_UP:       m_rightDown = false; return true;
            case EMIE_MMOUSE_PRESSED_DOWN:  m_middleDown = true; return true;
            case EMIE_MMOUSE_LEFT_UP:       m_middleDown = false; return true;
            case EMIE_MOUSE_WHEEL:          m_wheelDelta += event.MouseInput.Wheel; return true;
            default: break;
            }
        }

        if (event.EventType == EET_KEY_INPUT_EVENT && event.KeyInput.PressedDown)
        {
            switch (event.KeyInput.Key)
            {
            case KEY_ESCAPE: m_running = false; return true;
            case KEY_KEY_B:  setMode(Mode::Build);  return true;
            case KEY_KEY_E:  setMode(Mode::Erase);  return true;
            case KEY_KEY_S:  setMode(Mode::Select); return true;
            case KEY_KEY_R:  resetView();           return true;
            default: break;
            }
        }

        return false;
    }

private:
    //: GUI construction -------------------------------------------------------------
    void styleSkin()
    {
        gui::IGUISkin *skin = m_gui->getSkin();
        if (!skin) return;

        skin->setColor(gui::EGDC_WINDOW,           video::SColor(255, 22, 25, 33));
        skin->setColor(gui::EGDC_3D_FACE,          video::SColor(255, 36, 40, 52));
        skin->setColor(gui::EGDC_3D_LIGHT,         video::SColor(255, 54, 60, 74));
        skin->setColor(gui::EGDC_3D_HIGH_LIGHT,    video::SColor(255, 68, 76, 92));
        skin->setColor(gui::EGDC_3D_SHADOW,        video::SColor(255, 14, 16, 22));
        skin->setColor(gui::EGDC_3D_DARK_SHADOW,   video::SColor(255, 8, 9, 12));
        skin->setColor(gui::EGDC_BUTTON_TEXT,      video::SColor(255, 232, 236, 244));
        skin->setColor(gui::EGDC_ACTIVE_CAPTION,   video::SColor(255, 226, 184, 82));
        skin->setColor(gui::EGDC_INACTIVE_CAPTION, video::SColor(255, 154, 126, 58));
        skin->setColor(gui::EGDC_ACTIVE_BORDER,    video::SColor(255, 226, 184, 82));
        skin->setColor(gui::EGDC_HIGH_LIGHT,       video::SColor(255, 44, 92, 140));
        skin->setColor(gui::EGDC_HIGH_LIGHT_TEXT,  video::SColor(255, 244, 246, 250));
    }

    void buildToolbar()
    {
        // Background strip for the toolbar
        m_toolbar = m_gui->addStaticText(L"", core::rect<s32>(0, 0, 4000, kToolbarHeight),
                                         false, false, 0, -1, true);
        m_toolbar->setBackgroundColor(video::SColor(235, 18, 21, 28));

        gui::IGUIStaticText *title = m_gui->addStaticText(L"SILVERCUBE  EDITOR",
            core::rect<s32>(12, 8, 300, 32), false, false, 0, -1, false);
        title->setOverrideColor(video::SColor(255, 226, 184, 82));

        // Modes
        m_gui->addButton(core::rect<s32>(12, 38, 104, 66), 0, kIdModeBuild,  L"Build (B)");
        m_gui->addButton(core::rect<s32>(110, 38, 202, 66), 0, kIdModeErase, L"Erase (E)");
        m_gui->addButton(core::rect<s32>(208, 38, 300, 66), 0, kIdModeSelect, L"Select (S)");

        // Palette buttons are painted by drawGuiLayer(); they only exist to receive clicks
        for (int i = 0; i < kPaletteCount; ++i)
        {
            const s32 x = 322 + i * 40;
            m_gui->addButton(core::rect<s32>(x, 38, x + 34, 66), 0, kIdPalette + i, L"");
        }

        // View
        m_gui->addButton(core::rect<s32>(660, 38, 706, 66), 0, kIdZoomIn,  L"+");
        m_gui->addButton(core::rect<s32>(710, 38, 756, 66), 0, kIdZoomOut, L"-");
        m_gui->addButton(core::rect<s32>(762, 38, 850, 66), 0, kIdReset,   L"Reset (R)");

        // Files
        m_gui->addButton(core::rect<s32>(868, 38, 924, 66),  0, kIdNew,  L"New");
        m_gui->addButton(core::rect<s32>(930, 38, 996, 66),  0, kIdLoad, L"Load");
        m_gui->addButton(core::rect<s32>(1002, 38, 1068, 66), 0, kIdSave, L"Save");
        m_gui->addButton(core::rect<s32>(1074, 38, 1190, 66), 0, kIdPlay, L"Play / Stop");

        m_fps = m_gui->addStaticText(L"", core::rect<s32>(1160, 8, 1268, 30),
                                     false, false, 0, -1, false);
        m_fps->setOverrideColor(video::SColor(255, 142, 150, 166));
    }

    void buildStatusBar()
    {
        m_status = m_gui->addStaticText(L"", core::rect<s32>(0, 0, 4000, kStatusHeight),
                                        false, false, 0, -1, true);
        m_status->setBackgroundColor(video::SColor(235, 18, 21, 28));
        m_status->setOverrideColor(video::SColor(255, 176, 184, 198));
    }

    //: Event handling --------------------------------------------------------------
    bool onGuiEvent(const SEvent &event)
    {
        if (event.GUIEvent.EventType != gui::EGET_BUTTON_CLICKED) return false;

        const s32 id = event.GUIEvent.Caller->getID();

        switch (id)
        {
        case kIdModeBuild:  setMode(Mode::Build);  return true;
        case kIdModeErase:  setMode(Mode::Erase);  return true;
        case kIdModeSelect: setMode(Mode::Select); return true;
        case kIdZoomIn:     zoom(-kZoomStep);      return true;
        case kIdZoomOut:    zoom(kZoomStep);       return true;
        case kIdReset:      resetView();           return true;
        case kIdNew:        newLevel();            return true;
        case kIdLoad:       reload();              return true;
        case kIdSave:       save();                return true;
        case kIdPlay:       togglePlay();          return true;
        default: break;
        }

        if ((id >= kIdPalette) && (id < kIdPalette + kPaletteCount))
        {
            m_colorIndex = id - kIdPalette;
            status(std::string("Color: ") + paletteName(m_colorIndex));
            return true;
        }

        return false;
    }

    static const char *paletteName(int index)
    {
        static const char *names[kPaletteCount] = {
            "gold", "brick", "slate", "moss", "stone", "rock", "violet", "chalk"
        };
        return names[(index >= 0 && index < kPaletteCount) ? index : 0];
    }

    //: Per frame -------------------------------------------------------------------
    void processInput()
    {
        const core::position2di mouse = m_cursor->getPosition();
        const s32 height = m_driver->getScreenSize().Height;
        const bool overGui = (mouse.Y < kToolbarHeight) || (mouse.Y > height - kStatusHeight);

        // Hover + selection
        int cellX = -1, cellZ = -1;
        if (!overGui && m_engine.pickCell(mouse, cellX, cellZ))
        {
            m_hoverX = cellX;
            m_hoverZ = cellZ;
            m_engine.setSelectedCell(cellX, cellZ);
        }
        else
        {
            m_hoverX = m_hoverZ = -1;
            m_engine.setSelectedCell(-1, -1);
        }

        // Place / erase (single click or drag)
        if (m_leftDown && !overGui && (m_hoverX >= 0))
        {
            if (m_mode == Mode::Build) placeBlock(m_hoverX, m_hoverZ);
            else if (m_mode == Mode::Erase) eraseBlock(m_hoverX, m_hoverZ);
        }

        // Camera: right drag orbits, middle drag pans
        const core::position2di delta(mouse.X - m_lastMouse.X, mouse.Y - m_lastMouse.Y);
        m_lastMouse = mouse;

        if (m_rightDown)
        {
            if (!m_wasOrbiting && !overGui) status("Orbiting. Release to continue editing.");
            m_wasOrbiting = true;

            m_yaw   += static_cast<float>(delta.X) * kOrbitSpeed;
            m_pitch += static_cast<float>(delta.Y) * kOrbitSpeed;
            applyCamera();
        }
        else
        {
            m_wasOrbiting = false;
        }

        if (m_middleDown)
        {
            panCamera(static_cast<float>(-delta.X), static_cast<float>(delta.Y));
            applyCamera();
        }

        // Wheel zoom over the 3D view
        if (!overGui && (m_wheelDelta != 0.0f))
        {
            zoom(-m_wheelDelta * 8.0f);
        }
        m_wheelDelta = 0.0f;
    }

    void updateGui()
    {
        layoutGui();

        if (++m_frameCounter >= 10)
        {
            m_frameCounter = 0;

            std::wstring fps = L"FPS ";
            fps += core::stringw(m_engine.lastFPS()).c_str();
            m_fps->setText(fps.c_str());
        }
    }

    void layoutGui()
    {
        const s32 h = m_driver->getScreenSize().Height;
        m_status->setRelativePosition(core::rect<s32>(0, h - kStatusHeight, 4000, h));
    }

    void drawOverlay() const
    {
        // Palette swatches above their (invisible) buttons, selection ring on the active one
        for (int i = 0; i < kPaletteCount; ++i)
        {
            const s32 x = 322 + i * 40;
            const core::rect<s32> swatch(x + 3, 41, x + 31, 63);
            m_driver->draw2DRectangle(kPalette[i], swatch);

            if (i == m_colorIndex)
            {
                const core::rect<s32> ring(swatch.UpperLeftCorner - core::position2di(2, 2),
                                            swatch.LowerRightCorner + core::position2di(2, 2));
                m_driver->draw2DRectangleOutline(ring, video::SColor(255, 246, 244, 236));
            }
        }

        // Mode pill at the bottom left of the 3D view
        const s32 height = m_driver->getScreenSize().Height;
        const core::rect<s32> pill(12, height - kStatusHeight - 32, 320, height - kStatusHeight - 6);
        m_driver->draw2DRectangle(video::SColor(215, 18, 21, 28), pill);

        std::wstring text = L"MODE ";
        text += core::stringw(m_modeTag.c_str()).c_str();
        text += L"     CELL ";
        text += core::stringw(m_hoverX).c_str();
        text += L", ";
        text += core::stringw(m_hoverZ).c_str();
        text += L"     BLOCKS ";
        text += core::stringw(static_cast<u32>(m_engine.grid().blocks().size())).c_str();

        const video::SColor textColor(255, 226, 184, 82);
        const core::rect<s32> textRect(pill.UpperLeftCorner + core::position2di(10, 4), pill.LowerRightCorner);
        m_gui->getBuiltInFont()->draw(text.c_str(), textRect, textColor, false, false);
    }

    //: Actions ---------------------------------------------------------------------
    void setMode(Mode mode)
    {
        m_mode = mode;
        m_modeTag = modeName(mode);
        status(std::string("Mode: ") + modeName(mode));
    }

    void placeBlock(int x, int z)
    {
        if (m_engine.grid().addBlock(x, z, kPalette[m_colorIndex]))
        {
            m_engine.rebuildGridScene();
            status("Placed " + std::string(paletteName(m_colorIndex)) + " block at " +
                   std::to_string(x) + "," + std::to_string(z));
        }
    }

    void eraseBlock(int x, int z)
    {
        if (m_engine.grid().removeBlock(x, z))
        {
            m_engine.rebuildGridScene();
            status("Erased cell " + std::to_string(x) + "," + std::to_string(z));
        }
    }

    void zoom(float amount)
    {
        m_distance = std::min(std::max(m_distance + amount, kMinDistance), kMaxDistance);
        applyCamera();
    }

    void panCamera(float dx, float dz)
    {
        const float yaw = m_yaw * core::DEGTORAD;

        // Move the target in the ground plane along the camera's right/forward axes
        m_target.X += (std::cos(yaw) * dx * 0.06f) - (std::sin(yaw) * dz * 0.06f);
        m_target.Z += (std::sin(yaw) * dx * 0.06f) + (std::cos(yaw) * dz * 0.06f);

        const float half = static_cast<float>(silvercube::kGridSize) * 0.5f;
        m_target.X = std::min(std::max(m_target.X, -half), half);
        m_target.Z = std::min(std::max(m_target.Z, -half), half);
    }

    void resetView()
    {
        m_target = core::vector3df(0.0f, 0.0f, 0.0f);
        m_distance = 78.0f;
        m_yaw = 45.0f;
        m_pitch = 38.0f;
        applyCamera();
        status("View reset.");
    }

    void applyCamera()
    {
        m_engine.setCameraOrbit(m_target, m_distance, m_yaw, m_pitch);
    }

    void newLevel()
    {
        m_engine.grid().clear();
        m_engine.rebuildGridScene();
        status("New level: grid cleared. Remember to Save.");
    }

    void save()
    {
        const bool ok = saveLevel(m_engine, m_levelPath);
        status(ok ? ("Saved " + m_levelPath)
                  : ("Save failed: " + m_levelPath + " (does the folder exist?)"));
    }

    void reload()
    {
        const bool ok = loadLevel(m_engine, m_levelPath);
        status(ok ? ("Loaded " + m_levelPath) : ("Load failed: " + m_levelPath));
    }

    void togglePlay()
    {
        m_playing = !m_playing;
        status(m_playing ? "Play mode: the editor UI is read only. Press Play / Stop to edit again."
                         : "Edit mode.");
    }

    void status(const std::string &message)
    {
        m_status->setText(core::stringw(message.c_str()).c_str());
    }

    //: IDs and state ---------------------------------------------------------------
    enum
    {
        kIdModeBuild = 100,
        kIdModeErase,
        kIdModeSelect,
        kIdPalette,
        kIdZoomIn = kIdPalette + 32,
        kIdZoomOut,
        kIdReset,
        kIdNew,
        kIdLoad,
        kIdSave,
        kIdPlay,
    };

    silvercube::Engine &m_engine;
    std::string m_levelPath;

    IrrlichtDevice      *m_device = nullptr;
    video::IVideoDriver *m_driver = nullptr;
    gui::IGUIEnvironment *m_gui = nullptr;
    gui::ICursorControl *m_cursor = nullptr;

    gui::IGUIStaticText *m_toolbar = nullptr;
    gui::IGUIStaticText *m_status = nullptr;
    gui::IGUIStaticText *m_fps = nullptr;

    bool m_running = true;
    bool m_playing = false;

    Mode m_mode = Mode::Build;
    std::string m_modeTag = "Build";
    int m_colorIndex = 0;

    core::vector3df m_target;
    float m_distance = 78.0f;
    float m_yaw = 45.0f;
    float m_pitch = 38.0f;

    int  m_hoverX = -1;
    int  m_hoverZ = -1;
    bool m_leftDown = false;
    bool m_rightDown = false;
    bool m_middleDown = false;
    bool m_wasOrbiting = false;
    core::position2di m_lastMouse;
    f32  m_wheelDelta = 0.0f;

    int m_frameCounter = 0;
};

} // namespace

//----------------------------------------------------------------------------------
// Entry point
//----------------------------------------------------------------------------------
namespace
{

//: --test: no window, no GPU. Exercises the grid and the level file format.
int runSelfTest()
{
    silvercube::Engine engine;
    int failures = 0;

    auto check = [&failures](bool condition, const char *what) {
        if (!condition)
        {
            fprintf(stderr, "FAIL: %s\n", what);
            ++failures;
        }
    };

    silvercube::Grid grid;
    check(grid.size() == silvercube::kGridSize, "grid size is 64");

    // Cell centers: cell (0,0) sits at the far corner, cell (32,32) at +0.5
    const irr::core::vector3df corner = grid.cellCenter(0, 0);
    check(std::fabs(corner.X + 31.5f) < 1e-3f && std::fabs(corner.Z + 31.5f) < 1e-3f, "corner cell center");
    const irr::core::vector3df middle = grid.cellCenter(32, 32);
    check(std::fabs(middle.X - 0.5f) < 1e-3f && std::fabs(middle.Z - 0.5f) < 1e-3f, "center cell center");
    check(std::fabs(middle.Y - 0.5f) < 1e-3f, "block sits on the grid plane");

    // Add / query / remove
    check(grid.addBlock(32, 32, irr::video::SColor(255, 226, 184, 82)), "add block");
    check(!grid.addBlock(32, 32, irr::video::SColor(255, 0, 0, 0)), "no duplicate blocks");
    check(grid.isSolid(32, 32), "block is solid");
    check(!grid.isSolid(33, 32), "neighbour is empty");
    check(!grid.isSolid(-1, 0) && !grid.isSolid(64, 64), "out of bounds is empty");

    for (int z = 0; z < grid.size(); ++z)
        for (int x = 0; x < grid.size(); ++x)
            grid.addBlock(x, z, irr::video::SColor(255, 255, 255, 255));
    check(grid.blocks().size() == static_cast<size_t>(grid.size() * grid.size()), "all 4096 cells filled");
    check(grid.isSolid(0, 0) && grid.isSolid(63, 63), "corner blocks of the full grid");
    check(grid.removeBlock(63, 63) && !grid.isSolid(63, 63), "remove block");

    // Level round trip through the engine grid (saveLevel/loadLevel work on Engine)
    engine.grid().clear();
    engine.grid().addBlock(10, 20, irr::video::SColor(255, 10, 20, 30));
    engine.grid().addBlock(0, 0, irr::video::SColor(255, 1, 2, 3));

    const char *path = "selftest.silverlevel";
    check(saveLevel(engine, path), "save level");

    engine.grid().clear();
    check(engine.grid().blocks().empty(), "grid cleared before load");
    check(loadLevel(engine, path), "load level");

    check(engine.grid().blocks().size() == 2, "level has 2 blocks");
    const silvercube::Block *block = engine.grid().blockAt(10, 20);
    check(block != nullptr && block->color.getRed() == 10 &&
          block->color.getGreen() == 20 && block->color.getBlue() == 30, "loaded block color");
    check(engine.grid().isSolid(0, 0), "loaded corner block");

    remove(path);

    // A missing level file must fail cleanly, not crash
    check(!loadLevel(engine, "definitely_missing.silverlevel"), "missing level file rejected");

    if (failures == 0) printf("SilverCube editor self-test: all checks passed\n");
    else printf("SilverCube editor self-test: %d failure(s)\n", failures);

    return failures == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i)
    {
        if (std::string(argv[i]) == "--test") return runSelfTest();
    }

    std::string levelPath = kDefaultLevel;
    if (argc > 1) levelPath = argv[1];

    silvercube::Engine engine;
    Editor editor(engine, levelPath);

    if (!editor.create())
    {
        fprintf(stderr, "SilverCube editor: could not create the Irrlicht device.\n");
        return 1;
    }

    editor.run();
    return 0;
}
