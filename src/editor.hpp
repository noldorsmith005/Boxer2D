#pragma once

#include "../modules/physics/physics_engine.hpp"
#include "../modules/renderer/renderer.hpp"
#include "../modules/renderer/camera.hpp"
#include "../modules/particles/particle_system.hpp"
#include "../modules/audio/audio_engine.hpp"
#include "../modules/scripting/script.hpp"
#include "ui.hpp"

#include <SDL3/SDL.h>
#include <string>
#include <memory>
#include <vector>

namespace Boxer {

enum class SelectionType {
    None,
    Body,
    RenderObject,
    ParticleEmitter,
    Joint
};

class Editor {
public:
    Editor() = default;
    ~Editor() = default;

    void init(World* world, Camera2D* camera, AudioEngine* audio = nullptr,
              ParticleSystem* particleSystem = nullptr, const std::string& sceneFilePath = "balls.json");
    void setWorld(World* world) { m_world = world; }
    void setCamera(Camera2D* camera) { m_camera = camera; }
    void setAudio(AudioEngine* audio) { m_audio = audio; }
    void setParticleSystem(ParticleSystem* ps) { m_particleSystem = ps; }
    void setSceneFilePath(const std::string& path) { m_sceneFilePath = path; }
    [[nodiscard]] const std::string& getSceneFilePath() const { return m_sceneFilePath; }

    [[nodiscard]] bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled) { m_enabled = enabled; }

    // Event handling (returns true if event was consumed by editor)
    bool handleEvent(const SDL_Event& event, const Renderer& renderer);

    // Update editor logic
    void update(float dt);

    // Render editor UI, overlays, selection outlines, handles, inspector, toolbar
    void render(Renderer& renderer);

    // Action helpers
    bool saveScene();
    bool reloadScene();
    void selectBody(Body* body);
    void selectRenderObject(int index);
    void selectEmitter(uint32_t id);
    void selectJoint(uint32_t id);
    void deselect();
    void deleteSelected();
    void duplicateSelected();

    // Entity Creation Helpers
    StaticBody* createStaticBody(const Vec2& worldPos, BodyShapeType shape = BodyShapeType::Rectangle);
    KinematicBody* createRigidBody(const Vec2& worldPos, BodyShapeType shape = BodyShapeType::Circle);
    RenderObject* createRenderObject(const Vec2& worldPos, RenderObjectType type = RenderObjectType::Ring);
    RenderObject* createTextBox(const Vec2& worldPos, const std::string& text = "Text Box");
    ParticleEmitter* createParticleEmitter(const Vec2& worldPos, EmitterPreset preset = EmitterPreset::Sparks);
    DistanceJoint* createDistanceJoint(uint32_t bodyAId, uint32_t bodyBId, float length = 120.0f);

    [[nodiscard]] SelectionType getSelectionType() const { return m_selectionType; }
    [[nodiscard]] Body* getSelectedBody() const { return m_selectedBody; }

private:
    void renderWorldGizmos(Renderer& renderer);
    void renderToolbar(Renderer& renderer, const Vec2& screenSize);
    void renderInspector(Renderer& renderer, const Vec2& screenSize);
    void renderAudioPanel(Renderer& renderer, const Vec2& screenSize);

    Body* pickBodyAt(const Vec2& worldPos);
    int pickRenderObjectAt(const Vec2& worldPos);
    ParticleEmitter* pickEmitterAt(const Vec2& worldPos);
    DistanceJoint* pickJointAt(const Vec2& worldPos);
    int pickHandleAt(const Vec2& worldPos, const Rect& bbox, float handleSizeWorld);

    World* m_world = nullptr;
    Camera2D* m_camera = nullptr;
    AudioEngine* m_audio = nullptr;
    ParticleSystem* m_particleSystem = nullptr;
    std::string m_sceneFilePath = "balls.json";
    bool m_enabled = false;

    // GUI Context
    UIContext m_ui;
    int m_activeInspectorTab = 0; // 0: Transform, 1: Physics, 2: Visual, 3: Script
    bool m_showAudioPanel = false;
    bool m_showCreationMenu = false;
    int m_creationSubmenu = 0; // 0: None, 1: Body, 2: RenderObj, 3: Emitter

    // Selection state
    SelectionType m_selectionType = SelectionType::None;
    Body* m_selectedBody = nullptr;
    int m_selectedRenderObjIdx = -1;
    uint32_t m_selectedEmitterId = 0;
    uint32_t m_selectedJointId = 0;
    Body* m_hoveredBody = nullptr;

    // Joint creation state
    bool m_jointCreationMode = false;
    uint32_t m_jointFirstBodyId = 0;

    // Dragging & Manipulation state
    enum class DragState {
        None,
        MoveEntity,
        ScaleHandle,
        RotateEntity,
        PanCamera
    };
    DragState m_dragState = DragState::None;
    int m_activeHandle = -1; // 0..7
    Vec2 m_dragStartMouseWorld = {0.0f, 0.0f};
    Vec2 m_dragStartMouseScreen = {0.0f, 0.0f};
    Vec2 m_dragStartCamPos = {0.0f, 0.0f};
    Vec2 m_initialEntityPos = {0.0f, 0.0f};
    Vec2 m_initialEntityRad = {0.0f, 0.0f};
    float m_initialRotation = 0.0f;

    // Notification toast
    std::string m_notificationText;
    float m_notificationTimer = 0.0f;
    Color m_notificationColor = Color::Green();

    // Panels
    Rect m_toolbarRect = Rect{0.0f, 0.0f, 1280.0f, 48.0f};
    Rect m_inspectorRect = Rect{0.0f, 0.0f, 310.0f, 520.0f};
    Rect m_audioPanelRect = Rect{0.0f, 0.0f, 260.0f, 200.0f};

    // UI Input Event Caches
    Vec2 m_cachedMouseScreen = {0.0f, 0.0f};
    bool m_cachedLeftDown = false;
    bool m_cachedLeftPressed = false;
    bool m_cachedLeftReleased = false;
    std::string m_cachedTypedText;
    SDL_Keycode m_cachedKeyPressed = SDLK_UNKNOWN;
    bool m_dropdownOpen = false;
};

} // namespace Boxer
