#pragma once

#include "../modules/math/vec2.hpp"
#include "../modules/math/rect.hpp"
#include "../modules/math/color.hpp"
#include "../modules/renderer/renderer.hpp"
#include "../modules/renderer/camera.hpp"
#include "../modules/physics/physics_engine.hpp"
#include "editor.hpp"
#include "scene_serializer.hpp"

#include <string>
#include <memory>
#include <functional>

namespace Boxer {

/**
 * @brief Main Boxer Game Engine.
 * Orchestrates the Game, Physics Engine (modules/physics), and Renderer (modules/renderer).
 */
class Engine {
public:
    Engine();
    ~Engine();

    // Initialization and Lifecycle
    bool init(int argc, char* argv[], const std::string& title = "Boxer 2D Engine",
              int width = 1280, int height = 720, const std::string& sceneJsonPath = "balls.json");
    bool init(const RendererConfig& config = RendererConfig{}, const std::string& sceneJsonPath = "balls.json");
    void shutdown();

    // World context holder supporting both `engine.world = world;` and `engine.world = &world;`
    struct WorldHolder {
        Engine* engine = nullptr;
        World* ptr = nullptr;

        WorldHolder& operator=(World& w);
        WorldHolder& operator=(World* w);
        World* operator->() { return ptr; }
        const World* operator->() const { return ptr; }
        operator World*() { return ptr; }
        operator World&() { return *ptr; }
    } world;

    void setWorld(World* w);
    void setWorld(World& w);
    [[nodiscard]] World* getWorld() { return world.ptr; }

    void captureInitialWorld();
    void resetWorld();

    // State Queries & Setters
    [[nodiscard]] bool isRunning() const { return m_running; }
    void stop() { m_running = false; }

    [[nodiscard]] bool isEditMode() const { return m_editMode; }
    void setEditMode(bool editMode);

    [[nodiscard]] bool isDemoMode() const { return m_demoMode; }
    void setDemoMode(bool demoMode);

    void setCustomCameraEnabled(bool enabled) { m_customCameraEnabled = enabled; }
    [[nodiscard]] bool isCustomCameraEnabled() const { return m_customCameraEnabled; }

    [[nodiscard]] bool isPaused() const { return m_paused; }
    void setPaused(bool paused) { m_paused = paused; }
    void togglePause() { m_paused = !m_paused; }

    [[nodiscard]] const std::string& getSceneFilePath() const { return m_sceneFilePath; }
    void setSceneFilePath(const std::string& path) {
        m_sceneFilePath = path;
        m_editor.setSceneFilePath(path);
    }

    // Module Accessors
    Renderer& getRenderer() { return m_renderer; }
    Camera2D& getCamera() { return m_camera; }
    Editor& getEditor() { return m_editor; }
    AudioEngine& getAudio() { return m_audio; }
    ParticleSystem& getParticleSystem() { return m_particleSystem; }

    // Delta Time & Runtime
    [[nodiscard]] float getDeltaTime() const { return m_deltaTime; }
    [[nodiscard]] float getRunTime() const { return m_runTime; }

    // Callbacks for custom game hooks
    std::function<void(const SDL_Event&)> onEvent;
    std::function<void(float dt)> onUpdate;
    std::function<void(Renderer&)> onRender;
    std::function<void()> onReset;

    // Main Engine Step:
    // 1. Passes kinematic bodies/world to Physics Engine (modules/physics) to compute next positions
    // 2. Hands the entire World to Renderer (modules/renderer) to draw it
    void step();

    // Runs the engine loop until stopped or window closed, then shuts down
    void run();

private:
    void processEvents();

    Renderer m_renderer;
    Camera2D m_camera;
    Editor m_editor;
    AudioEngine m_audio;
    ParticleSystem m_particleSystem;
    Texture m_gridTexture;

    World m_initialWorldState;
    bool m_hasInitialWorldState = false;

    bool m_running = true;
    bool m_editMode = false;
    bool m_demoMode = false;
    bool m_customCameraEnabled = false;
    bool m_paused = false;
    bool m_showCollisionField = false;
    std::string m_sceneFilePath = "balls.json";

    uint64_t m_lastTimeNs = 0;
    float m_deltaTime = 0.0f;
    float m_runTime = 0.0f;
};

} // namespace Boxer
