#include "engine.hpp"
#include <iostream>
#include <algorithm>

namespace Boxer {

Engine::Engine() {
    world.engine = this;
}

Engine::~Engine() {
    shutdown();
}

Engine::WorldHolder& Engine::WorldHolder::operator=(World& w) {
    ptr = &w;
    if (engine) engine->captureInitialWorld();
    return *this;
}

Engine::WorldHolder& Engine::WorldHolder::operator=(World* w) {
    ptr = w;
    if (engine) engine->captureInitialWorld();
    return *this;
}

void Engine::setWorld(World* w) {
    world = w;
}

void Engine::setWorld(World& w) {
    world = &w;
}

void Engine::captureInitialWorld() {
    if (world.ptr) {
        m_initialWorldState = *world.ptr;
        m_hasInitialWorldState = true;
    }
}

void Engine::resetWorld() {
    if (world.ptr && m_hasInitialWorldState) {
        *world.ptr = m_initialWorldState;
    }
    if (m_demoMode) {
        m_paused = true;
    }
    if (onReset) {
        onReset();
    }
}

bool Engine::init(int argc, char* argv[], const std::string& title, int width, int height, const std::string& sceneJsonPath) {
    m_sceneFilePath = sceneJsonPath;
    m_editMode = false;
    m_demoMode = false;
    m_paused = false;

    // Parse command-line flags
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-e" || arg == "--edit" || arg == "--editor") {
            m_editMode = true;
            m_paused = true;
        } else if (arg == "-d" || arg == "--demo") {
            m_demoMode = true;
            m_paused = true;
        } else if (arg.size() > 5 && arg.substr(arg.size() - 5) == ".json") {
            m_sceneFilePath = arg;
        }
    }

    RendererConfig config;
    config.title = title;
    config.windowWidth = width;
    config.windowHeight = height;
    config.logicalWidth = width;
    config.logicalHeight = height;
    config.vsync = true;
    config.highDPI = true;
    config.logicalPresentation = SDL_LOGICAL_PRESENTATION_LETTERBOX;
    config.clearColor = Color(16, 20, 28);

    return init(config, m_sceneFilePath);
}

bool Engine::init(const RendererConfig& config, const std::string& sceneJsonPath) {
    m_sceneFilePath = sceneJsonPath;

    if (!m_renderer.init(config)) {
        std::cerr << "[Boxer Engine] Error: Failed to initialize renderer!" << std::endl;
        return false;
    }

    // Configure camera
    Vec2 logicalSize = m_renderer.getLogicalSize();
    m_camera.position = Vec2{0.0f, 0.0f};
    m_camera.offset = logicalSize * 0.5f;
    m_camera.zoom = 1.0f;

    // Initialize Audio Engine
    m_audio.init();

    // Initialize Edit Mode if enabled
    if (m_editMode) {
        m_editor.init(world.ptr, &m_camera, &m_audio, &m_particleSystem, m_sceneFilePath);
        m_renderer.setWindowTitle(config.title + " [Edit Mode - Simulation Paused]");
    } else if (m_demoMode) {
        m_renderer.setWindowTitle(config.title + " [Demo Mode]");
    }

    m_lastTimeNs = SDL_GetTicksNS();
    m_running = true;
    return true;
}

void Engine::setEditMode(bool editMode) {
    m_editMode = editMode;
    if (m_editMode) {
        m_paused = true;
        m_editor.init(world.ptr, &m_camera, &m_audio, &m_particleSystem, m_sceneFilePath);
    } else {
        m_editor.setEnabled(false);
    }
}

void Engine::setDemoMode(bool demoMode) {
    m_demoMode = demoMode;
    if (m_demoMode) {
        m_paused = true;
    }
}

void Engine::shutdown() {
    m_audio.shutdown();
    m_particleSystem.clear();
    m_gridTexture.destroy();
    m_renderer.shutdown();
    m_running = false;
}

void Engine::processEvents() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            m_running = false;
            return;
        }

        // Convert window pixel coordinates to logical coordinates
        m_renderer.convertEvent(event);

        if (m_editMode) {
            if (world.ptr) m_editor.setWorld(world.ptr);
            m_editor.setCamera(&m_camera);
            m_editor.setAudio(&m_audio);
            m_editor.setParticleSystem(&m_particleSystem);
            if (m_editor.handleEvent(event, m_renderer)) {
                continue;
            }
        }

        // Keybindings
        if (event.type == SDL_EVENT_KEY_DOWN) {
            if (m_demoMode) {
                // In Demo Mode: Spacebar toggles Play/Pause, R resets simulation
                if (event.key.key == SDLK_SPACE) {
                    m_paused = !m_paused;
                } else if (event.key.key == SDLK_R) {
                    resetWorld();
                }
            } else if (m_editMode) {
                if (event.key.key == SDLK_SPACE) {
                    m_paused = !m_paused;
                } else if (event.key.key == SDLK_R) {
                    resetWorld();
                } else if (event.key.key == SDLK_F1) {
                    m_showCollisionField = !m_showCollisionField;
                }
            }
        }

        if (onEvent) {
            onEvent(event);
        }
    }
}

void Engine::step() {
    if (!m_running) return;

    // 1. Compute delta time
    uint64_t nowNs = SDL_GetTicksNS();
    m_deltaTime = static_cast<float>(nowNs - m_lastTimeNs) / 1000000000.0f;
    m_lastTimeNs = nowNs;
    if (m_deltaTime > 0.1f) m_deltaTime = 0.1f;
    m_runTime += m_deltaTime;

    // 2. Process window & input events
    processEvents();
    if (!m_running) return;

    // 3. Audio Listener & Stream Update
    m_audio.setListener(m_camera.position);
    m_audio.update();

    // 4. Update editor animations / timers
    if (m_editMode) {
        m_editor.update(m_deltaTime);
    }

    // 5. Custom game update hook
    if (onUpdate) {
        onUpdate(m_deltaTime);
    }

    // 6. Physics & Particle Simulation Step
    if (!m_editMode && !m_paused && world.ptr) {
        world.ptr->step(m_deltaTime);
        m_particleSystem.update(m_deltaTime, world.ptr);
    }

    // 7. Rendering Phase (Hands the entire World to Renderer to draw)
    m_renderer.beginFrame();

    if (m_editMode || m_customCameraEnabled) {
        m_renderer.setCamera(m_camera);
    } else {
        // Locked fullscreen scene window with no camera controls
        Camera2D lockedCam;
        lockedCam.position = Vec2{0.0f, 0.0f};
        lockedCam.offset = m_renderer.getLogicalSize() * 0.5f;
        lockedCam.zoom = 1.0f;
        m_renderer.setCamera(lockedCam);
    }

    // 7a. Background Grid Lines in Edit Mode
    if (m_editMode) {
        m_renderer.setDrawColor(Color(25, 32, 45, 120));
        for (float gx = -1200.0f; gx <= 1200.0f; gx += 40.0f) {
            m_renderer.drawLine(gx, -800.0f, gx, 800.0f);
        }
        for (float gy = -800.0f; gy <= 800.0f; gy += 40.0f) {
            m_renderer.drawLine(-1200.0f, gy, 1200.0f, gy);
        }
    }

    // 7b. World Bounds
    if (world.ptr && world.ptr->boundsEnabled) {
        m_renderer.setDrawColor(Color(45, 55, 75));
        m_renderer.drawRect(world.ptr->bounds);
    }

    // 7c. Draw Entire World via Renderer (Static bodies, Kinematic bodies, shapes, colors, render objects)
    if (world.ptr) {
        m_renderer.drawWorld(*world.ptr, m_showCollisionField);
    }

    // 7d. Draw Particle System
    m_particleSystem.render(m_renderer);

    // 7e. Custom Game Render Callback
    if (onRender) {
        onRender(m_renderer);
    }

    // 7f. Edit Window Overlays (Toolbar, Inspector, Handles, Gizmos)
    if (m_editMode) {
        m_editor.render(m_renderer);
    }

    // 7g. Screen Space End Frame
    m_renderer.resetCamera();
    m_renderer.endFrame();
}

void Engine::run() {
    while (isRunning()) {
        step();
    }
    shutdown();
}

} // namespace Boxer
