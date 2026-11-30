#include "editor.hpp"
#include "scene_serializer.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>

namespace Boxer {

static const std::vector<Color> s_palette = {
    Color(0, 225, 255),    // Cyan
    Color(46, 204, 113),   // Emerald Green
    Color(241, 196, 15),   // Sun Yellow
    Color(230, 126, 34),   // Vibrant Orange
    Color(231, 76, 60),    // Coral Red
    Color(255, 45, 120),   // Neon Pink
    Color(155, 89, 182),   // Amethyst Purple
    Color(52, 152, 219),   // Sky Blue
    Color(52, 73, 94),     // Slate Gray
    Color(149, 165, 166),  // Silver
    Color(245, 245, 250),  // Crisp White
    Color(25, 30, 42)      // Midnight Navy
};

void Editor::init(World* world, Camera2D* camera, AudioEngine* audio,
                  ParticleSystem* particleSystem, const std::string& sceneFilePath) {
    m_world = world;
    m_camera = camera;
    m_audio = audio;
    m_particleSystem = particleSystem;
    m_sceneFilePath = sceneFilePath;
    m_enabled = true;
}

void Editor::update(float dt) {
    if (m_notificationTimer > 0.0f) {
        m_notificationTimer -= dt;
    }
}

// =============================================================================
// Entity Picking & Gizmo Helpers
// =============================================================================

Body* Editor::pickBodyAt(const Vec2& worldPos) {
    if (!m_world) return nullptr;
    float margin = m_camera ? (12.0f / m_camera->zoom) : 12.0f;

    for (auto it = m_world->getKinematicBodies().rbegin(); it != m_world->getKinematicBodies().rend(); ++it) {
        auto* b = it->get();
        if (b->containsPoint(worldPos.x, worldPos.y)) return b;
        if (b->getBoundingBox().expanded(margin).contains(worldPos)) return b;
    }

    for (auto it = m_world->getStaticBodies().rbegin(); it != m_world->getStaticBodies().rend(); ++it) {
        auto* b = it->get();
        if (b->containsPoint(worldPos.x, worldPos.y)) return b;
        if (b->getBoundingBox().expanded(margin).contains(worldPos)) return b;
    }

    return nullptr;
}

int Editor::pickRenderObjectAt(const Vec2& worldPos) {
    if (!m_world) return -1;
    float margin = m_camera ? (14.0f / m_camera->zoom) : 14.0f;
    const auto& objs = m_world->getRenderObjects();

    for (int i = static_cast<int>(objs.size()) - 1; i >= 0; --i) {
        const auto& obj = objs[i];
        if (obj.type == RenderObjectType::Text) {
            float textW = static_cast<float>(obj.text.length() * 8) * obj.textScale;
            float textH = 10.0f * obj.textScale;
            Rect bbox{obj.position.x, obj.position.y, textW, textH};
            if (bbox.expanded(margin).contains(worldPos)) return i;
        } else if (obj.type == RenderObjectType::Rect || obj.type == RenderObjectType::FilledRect ||
                   obj.type == RenderObjectType::RoundedRect || obj.type == RenderObjectType::FilledRoundedRect) {
            Rect bbox{obj.position.x - obj.size.x * 0.5f, obj.position.y - obj.size.y * 0.5f, obj.size.x, obj.size.y};
            if (bbox.expanded(margin).contains(worldPos)) return i;
        } else {
            float maxR = std::max(obj.radius, std::max(obj.outerRadius, 16.0f)) + margin;
            if (obj.position.distanceSquaredTo(worldPos) <= maxR * maxR) return i;
        }
    }
    return -1;
}

ParticleEmitter* Editor::pickEmitterAt(const Vec2& worldPos) {
    if (!m_particleSystem) return nullptr;
    float margin = m_camera ? (14.0f / m_camera->zoom) : 14.0f;

    for (auto& e : m_particleSystem->getEmitters()) {
        if (e.getBoundingBox().expanded(margin).contains(worldPos)) {
            return &e;
        }
    }
    return nullptr;
}

DistanceJoint* Editor::pickJointAt(const Vec2& worldPos) {
    if (!m_world) return nullptr;
    float threshold = m_camera ? (12.0f / m_camera->zoom) : 12.0f;

    for (auto& j : m_world->getDistanceJoints()) {
        Vec2 pA = m_world->getJointAnchorAWorld(j);
        Vec2 pB = m_world->getJointAnchorBWorld(j);

        Vec2 seg = pB - pA;
        float lenSq = seg.lengthSquared();
        if (lenSq < 1e-4f) continue;

        float t = std::clamp((worldPos - pA).dot(seg) / lenSq, 0.0f, 1.0f);
        Vec2 proj = pA + seg * t;
        if (worldPos.distanceSquaredTo(proj) <= threshold * threshold) {
            return &j;
        }
    }
    return nullptr;
}

int Editor::pickHandleAt(const Vec2& worldPos, const Rect& bbox, float handleSizeWorld) {
    float hRadius = std::max(handleSizeWorld * 0.9f, 14.0f / (m_camera ? m_camera->zoom : 1.0f));

    Vec2 handles[8] = {
        Vec2{bbox.x, bbox.y},                         // 0: TL
        Vec2{bbox.x + bbox.w, bbox.y},                 // 1: TR
        Vec2{bbox.x + bbox.w, bbox.y + bbox.h},        // 2: BR
        Vec2{bbox.x, bbox.y + bbox.h},                 // 3: BL
        Vec2{bbox.x + bbox.w * 0.5f, bbox.y},         // 4: Top
        Vec2{bbox.x + bbox.w, bbox.y + bbox.h * 0.5f}, // 5: Right
        Vec2{bbox.x + bbox.w * 0.5f, bbox.y + bbox.h}, // 6: Bottom
        Vec2{bbox.x, bbox.y + bbox.h * 0.5f}          // 7: Left
    };

    for (int i = 0; i < 8; ++i) {
        if (worldPos.distanceSquaredTo(handles[i]) <= hRadius * hRadius) {
            return i;
        }
    }
    return -1;
}

// =============================================================================
// Selection & Deselection
// =============================================================================

void Editor::selectBody(Body* body) {
    deselect();
    m_selectionType = SelectionType::Body;
    m_selectedBody = body;
    if (m_audio) m_audio->playSynth(SynthSoundType::Select, 0.6f);
}

void Editor::selectRenderObject(int index) {
    deselect();
    m_selectionType = SelectionType::RenderObject;
    m_selectedRenderObjIdx = index;
    if (m_audio) m_audio->playSynth(SynthSoundType::Select, 0.6f);
}

void Editor::selectEmitter(uint32_t id) {
    deselect();
    m_selectionType = SelectionType::ParticleEmitter;
    m_selectedEmitterId = id;
    if (m_audio) m_audio->playSynth(SynthSoundType::Select, 0.6f);
}

void Editor::selectJoint(uint32_t id) {
    deselect();
    m_selectionType = SelectionType::Joint;
    m_selectedJointId = id;
    if (m_audio) m_audio->playSynth(SynthSoundType::Select, 0.6f);
}

void Editor::deselect() {
    m_selectionType = SelectionType::None;
    m_selectedBody = nullptr;
    m_selectedRenderObjIdx = -1;
    m_selectedEmitterId = 0;
    m_selectedJointId = 0;
    m_activeHandle = -1;
    m_dragState = DragState::None;
    m_ui.clearFocus();
}

// =============================================================================
// Entity Creation
// =============================================================================

StaticBody* Editor::createStaticBody(const Vec2& worldPos, BodyShapeType shape) {
    if (!m_world) return nullptr;
    StaticBody sb(worldPos.x, worldPos.y, 80.0f, 20.0f);
    sb.shapeType = shape;
    sb.friction = 0.25f;
    sb.color = Color(55, 75, 105);
    sb.outlineColor = Color(100, 150, 240);
    sb.outlineThickness = 1.5f;

    StaticBody* ptr = m_world->addStaticBody(sb);
    selectBody(ptr);

    if (m_audio) m_audio->playSynth(SynthSoundType::Click, 0.8f);
    m_notificationText = "Created Static Body #" + std::to_string(ptr->id);
    m_notificationColor = Color::Green();
    m_notificationTimer = 3.0f;
    return ptr;
}

KinematicBody* Editor::createRigidBody(const Vec2& worldPos, BodyShapeType shape) {
    if (!m_world) return nullptr;
    KinematicBody rb(worldPos.x, worldPos.y, 24.0f, 24.0f);
    rb.shapeType = shape;
    rb.mass = 3.0f;
    rb.density = 1.0f;
    rb.rigidity = 0.85f;
    rb.colliding = true;
    rb.color = Color::Cyan();
    rb.outlineColor = Color::White();
    rb.outlineThickness = 1.5f;

    KinematicBody* ptr = m_world->addKinematicBody(rb);
    selectBody(ptr);

    if (m_audio) m_audio->playSynth(SynthSoundType::Click, 0.8f);
    m_notificationText = "Created Rigid Body #" + std::to_string(ptr->id);
    m_notificationColor = Color::Cyan();
    m_notificationTimer = 3.0f;
    return ptr;
}

RenderObject* Editor::createRenderObject(const Vec2& worldPos, RenderObjectType type) {
    if (!m_world) return nullptr;
    RenderObject ro;
    ro.type = type;
    ro.position = worldPos;
    ro.radius = 32.0f;
    ro.innerRadius = 26.0f;
    ro.outerRadius = 34.0f;
    ro.size = Vec2{64.0f, 48.0f};
    ro.thickness = 3.0f;
    ro.color = Color(255, 60, 160, 200);

    m_world->addRenderObject(ro);
    int idx = static_cast<int>(m_world->getRenderObjects().size()) - 1;
    selectRenderObject(idx);

    if (m_audio) m_audio->playSynth(SynthSoundType::Click, 0.8f);
    m_notificationText = "Created Visual Render Object";
    m_notificationColor = Color::Magenta();
    m_notificationTimer = 3.0f;
    return &m_world->getRenderObjects().back();
}

RenderObject* Editor::createTextBox(const Vec2& worldPos, const std::string& text) {
    if (!m_world) return nullptr;
    RenderObject ro;
    ro.type = RenderObjectType::Text;
    ro.position = worldPos;
    ro.text = text;
    ro.textScale = 1.5f;
    ro.color = Color::White();

    m_world->addRenderObject(ro);
    int idx = static_cast<int>(m_world->getRenderObjects().size()) - 1;
    selectRenderObject(idx);

    if (m_audio) m_audio->playSynth(SynthSoundType::Click, 0.8f);
    m_notificationText = "Created World Text Box";
    m_notificationColor = Color::Yellow();
    m_notificationTimer = 3.0f;
    return &m_world->getRenderObjects().back();
}

ParticleEmitter* Editor::createParticleEmitter(const Vec2& worldPos, EmitterPreset preset) {
    if (!m_particleSystem) return nullptr;
    ParticleEmitter pe;
    pe.position = worldPos;
    pe.applyPreset(preset);

    ParticleEmitter* ptr = m_particleSystem->addEmitter(pe);
    if (ptr) {
        selectEmitter(ptr->id);
    }

    if (m_audio) m_audio->playSynth(SynthSoundType::Click, 0.8f);
    m_notificationText = "Created Particle Emitter";
    m_notificationColor = Color::Orange();
    m_notificationTimer = 3.0f;
    return ptr;
}

DistanceJoint* Editor::createDistanceJoint(uint32_t bodyAId, uint32_t bodyBId, float length) {
    if (!m_world) return nullptr;
    DistanceJoint dj;
    dj.bodyAId = bodyAId;
    dj.bodyBId = bodyBId;
    dj.length = length;
    dj.stiffness = 1.0f;
    dj.thickness = 3.5f;
    dj.color = Color(180, 205, 235, 220);

    DistanceJoint* ptr = m_world->addDistanceJoint(dj);
    if (ptr) {
        selectJoint(ptr->id);
    }

    if (m_audio) m_audio->playSynth(SynthSoundType::Click, 0.8f);
    m_notificationText = "Created Distance Joint";
    m_notificationColor = Color::CornflowerBlue();
    m_notificationTimer = 3.0f;
    return ptr;
}

// =============================================================================
// Deletion & Duplication
// =============================================================================

void Editor::deleteSelected() {
    if (m_audio) m_audio->playSynth(SynthSoundType::Hit, 0.8f);

    if (m_selectionType == SelectionType::Body && m_selectedBody && m_world) {
        uint32_t id = m_selectedBody->id;
        m_world->removeBody(id);
        deselect();
        m_notificationText = "Deleted Body #" + std::to_string(id);
        m_notificationColor = Color::Orange();
        m_notificationTimer = 2.5f;
    } else if (m_selectionType == SelectionType::RenderObject && m_world) {
        auto& objs = m_world->getRenderObjects();
        if (m_selectedRenderObjIdx >= 0 && m_selectedRenderObjIdx < static_cast<int>(objs.size())) {
            objs.erase(objs.begin() + m_selectedRenderObjIdx);
            deselect();
            m_notificationText = "Deleted Render Object";
            m_notificationColor = Color::Orange();
            m_notificationTimer = 2.5f;
        }
    } else if (m_selectionType == SelectionType::ParticleEmitter && m_particleSystem) {
        m_particleSystem->removeEmitter(m_selectedEmitterId);
        deselect();
        m_notificationText = "Deleted Particle Emitter";
        m_notificationColor = Color::Orange();
        m_notificationTimer = 2.5f;
    } else if (m_selectionType == SelectionType::Joint && m_world) {
        m_world->removeDistanceJoint(m_selectedJointId);
        deselect();
        m_notificationText = "Deleted Distance Joint";
        m_notificationColor = Color::Orange();
        m_notificationTimer = 2.5f;
    }
}

void Editor::duplicateSelected() {
    if (m_selectionType == SelectionType::Body && m_selectedBody && m_world) {
        if (m_selectedBody->type == BodyType::Static) {
            auto* sb = static_cast<StaticBody*>(m_selectedBody);
            StaticBody copy = *sb;
            copy.x_pos += 30.0f;
            copy.y_pos += 30.0f;
            StaticBody* ptr = m_world->addStaticBody(copy);
            selectBody(ptr);
        } else {
            auto* kb = static_cast<KinematicBody*>(m_selectedBody);
            KinematicBody copy = *kb;
            copy.x_pos += 30.0f;
            copy.y_pos += 30.0f;
            KinematicBody* ptr = m_world->addKinematicBody(copy);
            selectBody(ptr);
        }
        if (m_audio) m_audio->playSynth(SynthSoundType::Coin, 0.7f);
        m_notificationText = "Duplicated Body";
        m_notificationColor = Color::Cyan();
        m_notificationTimer = 2.5f;
    }
}

// =============================================================================
// Scene Save & Reload
// =============================================================================

bool Editor::saveScene() {
    if (!m_world) return false;
    bool success = SceneSerializer::saveToFile(*m_world, m_sceneFilePath);
    if (success) {
        if (m_audio) m_audio->playSynth(SynthSoundType::Coin, 0.8f);
        m_notificationText = "Saved scene configuration to " + m_sceneFilePath;
        m_notificationColor = Color::Green();
    } else {
        if (m_audio) m_audio->playSynth(SynthSoundType::Hit, 0.9f);
        m_notificationText = "Error: Failed to save to " + m_sceneFilePath;
        m_notificationColor = Color::Red();
    }
    m_notificationTimer = 3.5f;
    return success;
}

bool Editor::reloadScene() {
    if (!m_world) return false;
    std::string err;
    bool success = SceneSerializer::loadFromFile(*m_world, m_sceneFilePath, &err);
    if (success) {
        deselect();
        if (m_audio) m_audio->playSynth(SynthSoundType::Select, 0.8f);
        m_notificationText = "Reloaded scene from " + m_sceneFilePath;
        m_notificationColor = Color::CornflowerBlue();
    } else {
        if (m_audio) m_audio->playSynth(SynthSoundType::Hit, 0.9f);
        m_notificationText = "Error: Failed to load: " + err;
        m_notificationColor = Color::Red();
    }
    m_notificationTimer = 3.5f;
    return success;
}

// =============================================================================
// Event Handling
// =============================================================================

bool Editor::handleEvent(const SDL_Event& event, const Renderer& renderer) {
    if (!m_enabled) return false;

    Vec2 screenSize = renderer.getLogicalSize();
    m_toolbarRect = Rect{0.0f, 0.0f, screenSize.x, 46.0f};

    // Forward raw events into UIContext caches
    if (event.type == SDL_EVENT_MOUSE_MOTION) {
        m_cachedMouseScreen = Vec2{event.motion.x, event.motion.y};
        Vec2 worldMouse = m_camera ? m_camera->screenToWorld(m_cachedMouseScreen) : renderer.screenToWorld(m_cachedMouseScreen);

        if (m_dragState == DragState::MoveEntity) {
            Vec2 delta = worldMouse - m_dragStartMouseWorld;
            if (m_selectionType == SelectionType::Body && m_selectedBody) {
                m_selectedBody->setPosition(m_initialEntityPos + delta);
            } else if (m_selectionType == SelectionType::RenderObject && m_world) {
                auto& objs = m_world->getRenderObjects();
                if (m_selectedRenderObjIdx >= 0 && m_selectedRenderObjIdx < static_cast<int>(objs.size())) {
                    objs[m_selectedRenderObjIdx].position = m_initialEntityPos + delta;
                }
            } else if (m_selectionType == SelectionType::ParticleEmitter && m_particleSystem) {
                ParticleEmitter* e = m_particleSystem->findEmitter(m_selectedEmitterId);
                if (e) e->position = m_initialEntityPos + delta;
            }
            return true;
        } else if (m_dragState == DragState::ScaleHandle) {
            Vec2 delta = worldMouse - m_dragStartMouseWorld;
            if (m_selectionType == SelectionType::Body && m_selectedBody) {
                float rx = m_initialEntityRad.x;
                float ry = m_initialEntityRad.y;

                if (m_activeHandle == 0 || m_activeHandle == 3 || m_activeHandle == 7) rx = std::max(4.0f, m_initialEntityRad.x - delta.x);
                if (m_activeHandle == 1 || m_activeHandle == 2 || m_activeHandle == 5) rx = std::max(4.0f, m_initialEntityRad.x + delta.x);
                if (m_activeHandle == 0 || m_activeHandle == 1 || m_activeHandle == 4) ry = std::max(4.0f, m_initialEntityRad.y - delta.y);
                if (m_activeHandle == 2 || m_activeHandle == 3 || m_activeHandle == 6) ry = std::max(4.0f, m_initialEntityRad.y + delta.y);

                if (m_selectedBody->shapeType == BodyShapeType::Circle) {
                    float avg = (rx + ry) * 0.5f;
                    m_selectedBody->setRadius(avg, avg);
                } else {
                    m_selectedBody->setRadius(rx, ry);
                }
            }
            return true;
        } else if (m_dragState == DragState::PanCamera && m_camera) {
            Vec2 delta = (m_cachedMouseScreen - m_dragStartMouseScreen) / m_camera->zoom;
            m_camera->position = m_dragStartCamPos - delta;
            return true;
        }

        m_hoveredBody = pickBodyAt(worldMouse);

    } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        m_cachedMouseScreen = Vec2{event.button.x, event.button.y};
        Vec2 worldMouse = m_camera ? m_camera->screenToWorld(m_cachedMouseScreen) : renderer.screenToWorld(m_cachedMouseScreen);

        if (event.button.button == SDL_BUTTON_LEFT) {
            m_cachedLeftDown = true;
            m_cachedLeftPressed = true;

            // If click is on toolbar, inspector, or audio panel, let GUI widgets process
            bool onToolbar = m_toolbarRect.contains(m_cachedMouseScreen.x, m_cachedMouseScreen.y);
            bool onInspector = (m_selectionType != SelectionType::None && m_inspectorRect.contains(m_cachedMouseScreen.x, m_cachedMouseScreen.y));
            bool onAudio = (m_showAudioPanel && m_audioPanelRect.contains(m_cachedMouseScreen.x, m_cachedMouseScreen.y));

            if (onToolbar || onInspector || onAudio) {
                return true;
            }

            // Joint creation mode: click body A then body B
            if (m_jointCreationMode) {
                Body* hit = pickBodyAt(worldMouse);
                if (hit) {
                    if (m_jointFirstBodyId == 0) {
                        m_jointFirstBodyId = hit->id;
                        m_notificationText = "Selected Body #" + std::to_string(hit->id) + ". Now click second body.";
                        m_notificationColor = Color::Cyan();
                        m_notificationTimer = 4.0f;
                    } else if (hit->id != m_jointFirstBodyId) {
                        createDistanceJoint(m_jointFirstBodyId, hit->id);
                        m_jointCreationMode = false;
                        m_jointFirstBodyId = 0;
                    }
                } else {
                    m_jointCreationMode = false;
                    m_jointFirstBodyId = 0;
                    m_notificationText = "Joint creation cancelled.";
                    m_notificationTimer = 2.0f;
                }
                return true;
            }

            // Test 8 handles on selected entity
            if (m_selectionType == SelectionType::Body && m_selectedBody && m_camera) {
                float handleSizeWorld = 14.0f / m_camera->zoom;
                int handle = pickHandleAt(worldMouse, m_selectedBody->getBoundingBox(), handleSizeWorld);
                if (handle >= 0) {
                    m_dragState = DragState::ScaleHandle;
                    m_activeHandle = handle;
                    m_dragStartMouseWorld = worldMouse;
                    m_initialEntityPos = m_selectedBody->getPosition();
                    m_initialEntityRad = m_selectedBody->getRadius();
                    return true;
                }
            }

            // Pick bodies first
            Body* hitBody = pickBodyAt(worldMouse);
            if (hitBody) {
                selectBody(hitBody);
                m_dragState = DragState::MoveEntity;
                m_dragStartMouseWorld = worldMouse;
                m_initialEntityPos = hitBody->getPosition();
                return true;
            }

            // Pick particle emitters
            ParticleEmitter* hitEmitter = pickEmitterAt(worldMouse);
            if (hitEmitter) {
                selectEmitter(hitEmitter->id);
                m_dragState = DragState::MoveEntity;
                m_dragStartMouseWorld = worldMouse;
                m_initialEntityPos = hitEmitter->position;
                return true;
            }

            // Pick render objects (and text boxes)
            int hitRo = pickRenderObjectAt(worldMouse);
            if (hitRo >= 0) {
                selectRenderObject(hitRo);
                m_dragState = DragState::MoveEntity;
                m_dragStartMouseWorld = worldMouse;
                m_initialEntityPos = m_world->getRenderObjects()[hitRo].position;
                return true;
            }

            // Pick distance joints
            DistanceJoint* hitJoint = pickJointAt(worldMouse);
            if (hitJoint) {
                selectJoint(hitJoint->id);
                return true;
            }

            // Clicked empty world space: deselect
            deselect();

        } else if (event.button.button == SDL_BUTTON_RIGHT) {
            if (m_camera) {
                m_dragState = DragState::PanCamera;
                m_dragStartMouseScreen = m_cachedMouseScreen;
                m_dragStartCamPos = m_camera->position;
                return true;
            }
        }

    } else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
        if (event.button.button == SDL_BUTTON_LEFT) {
            m_cachedLeftDown = false;
            m_cachedLeftReleased = true;
            m_dragState = DragState::None;
            m_activeHandle = -1;
        }
    } else if (event.type == SDL_EVENT_TEXT_INPUT) {
        m_cachedTypedText += event.text.text;
        return true;
    } else if (event.type == SDL_EVENT_KEY_DOWN) {
        m_cachedKeyPressed = event.key.key;
        SDL_Keymod mod = SDL_GetModState();
        bool ctrl = (mod & SDL_KMOD_CTRL) || (mod & SDL_KMOD_GUI);

        // If a text input box is currently focused in the inspector, forward key and consume
        if (m_ui.isKeyboardCaptured()) {
            return true;
        }

        if (ctrl && event.key.key == SDLK_S) {
            saveScene();
            return true;
        } else if (event.key.key == SDLK_DELETE || event.key.key == SDLK_BACKSPACE) {
            deleteSelected();
            return true;
        } else if (event.key.key == SDLK_ESCAPE) {
            deselect();
            return true;
        } else if (ctrl && event.key.key == SDLK_D) {
            duplicateSelected();
            return true;
        }
    } else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
        if (m_camera) {
            if (event.wheel.y > 0) {
                m_camera->zoom = std::min(m_camera->zoom * 1.15f, 6.0f);
            } else if (event.wheel.y < 0) {
                m_camera->zoom = std::max(m_camera->zoom * 0.85f, 0.2f);
            }
            return true;
        }
    }

    return false;
}

// =============================================================================
// Rendering Pipeline (World Gizmos, Toolbar, Inspector, Audio Panel, Toasts)
// =============================================================================

void Editor::render(Renderer& renderer) {
    if (!m_enabled) return;

    Vec2 screenSize = renderer.getLogicalSize();

    // 1. World Space Gizmos (Renders with active camera transform)
    renderWorldGizmos(renderer);

    // 2. Screen Space Overlays (Camera reset)
    renderer.resetCamera();

    // Feed cached inputs into UIContext
    m_ui.beginFrame(m_cachedMouseScreen, m_cachedLeftDown, m_cachedLeftPressed,
                    m_cachedLeftReleased, m_cachedTypedText, m_cachedKeyPressed);
    m_cachedLeftPressed = false;
    m_cachedLeftReleased = false;
    m_cachedTypedText.clear();
    m_cachedKeyPressed = SDLK_UNKNOWN;

    renderToolbar(renderer, screenSize);
    renderInspector(renderer, screenSize);
    if (m_showAudioPanel) {
        renderAudioPanel(renderer, screenSize);
    }

    // Status bar at bottom
    Rect statusBar{0.0f, screenSize.y - 24.0f, screenSize.x, 24.0f};
    renderer.setDrawColor(Color(14, 18, 26, 245));
    renderer.fillRect(statusBar);
    renderer.setDrawColor(Color(45, 55, 75));
    renderer.drawLine(0.0f, statusBar.y, screenSize.x, statusBar.y);
    renderer.setDrawColor(Color(140, 155, 175));
    renderer.drawDebugText("L-Click: Select/Drag | R-Click: Pan | Wheel: Zoom | S: Save | Del: Delete | E: Play/Edit", 12.0f, statusBar.y + 6.0f, 1.0f);

    // Notification toast floating at center-top
    if (m_notificationTimer > 0.0f) {
        float alpha = std::clamp(m_notificationTimer / 0.5f, 0.0f, 1.0f);
        float toastW = 520.0f;
        float toastH = 32.0f;
        Rect toastRect{(screenSize.x - toastW) * 0.5f, 54.0f, toastW, toastH};

        renderer.setDrawColor(Color(20, 26, 36, static_cast<uint8_t>(235.0f * alpha)));
        renderer.fillRoundedRect(toastRect, 5.0f);
        renderer.setDrawColor(m_notificationColor.withAlpha(static_cast<uint8_t>(255.0f * alpha)));
        renderer.drawRoundedRect(toastRect, 5.0f);
        renderer.drawDebugText(m_notificationText, toastRect.x + 14.0f, toastRect.y + 10.0f, 1.0f);
    }

    m_ui.endFrame();
}

void Editor::renderWorldGizmos(Renderer& renderer) {
    float zoom = m_camera ? m_camera->zoom : 1.0f;
    float handleSizeWorld = 10.0f / zoom;

    // Hover outline
    if (m_hoveredBody && m_hoveredBody != m_selectedBody) {
        Rect hBox = m_hoveredBody->getBoundingBox().expanded(3.0f / zoom);
        renderer.setDrawColor(Color(0, 200, 255, 100));
        renderer.drawRect(hBox);
    }

    // Selected Entity Gizmo
    Rect bbox;
    bool hasSelection = false;

    if (m_selectionType == SelectionType::Body && m_selectedBody) {
        bbox = m_selectedBody->getBoundingBox();
        hasSelection = true;
    } else if (m_selectionType == SelectionType::RenderObject && m_world) {
        auto& objs = m_world->getRenderObjects();
        if (m_selectedRenderObjIdx >= 0 && m_selectedRenderObjIdx < static_cast<int>(objs.size())) {
            const auto& ro = objs[m_selectedRenderObjIdx];
            if (ro.type == RenderObjectType::Text) {
                bbox = Rect{ro.position.x, ro.position.y, static_cast<float>(ro.text.length() * 8) * ro.textScale, 10.0f * ro.textScale};
            } else {
                bbox = Rect{ro.position.x - ro.radius, ro.position.y - ro.radius, ro.radius * 2.0f, ro.radius * 2.0f};
            }
            hasSelection = true;
        }
    } else if (m_selectionType == SelectionType::ParticleEmitter && m_particleSystem) {
        ParticleEmitter* e = m_particleSystem->findEmitter(m_selectedEmitterId);
        if (e) {
            bbox = e->getBoundingBox();
            hasSelection = true;

            // Draw emitter direction arrow
            Vec2 tip = e->position + e->direction * 36.0f;
            renderer.setDrawColor(Color::Yellow());
            renderer.drawLine(e->position, tip);
        }
    }

    if (hasSelection) {
        // Selection bounding box
        renderer.setDrawColor(Color::Cyan());
        renderer.drawRect(bbox);

        // Center crosshair
        Vec2 center = bbox.center();
        float ch = 8.0f / zoom;
        renderer.setDrawColor(Color::Yellow());
        renderer.drawLine(center.x - ch, center.y, center.x + ch, center.y);
        renderer.drawLine(center.x, center.y - ch, center.x, center.y + ch);

        // 8 Control Handles
        Vec2 handles[8] = {
            Vec2{bbox.x, bbox.y},
            Vec2{bbox.x + bbox.w, bbox.y},
            Vec2{bbox.x + bbox.w, bbox.y + bbox.h},
            Vec2{bbox.x, bbox.y + bbox.h},
            Vec2{bbox.x + bbox.w * 0.5f, bbox.y},
            Vec2{bbox.x + bbox.w, bbox.y + bbox.h * 0.5f},
            Vec2{bbox.x + bbox.w * 0.5f, bbox.y + bbox.h},
            Vec2{bbox.x, bbox.y + bbox.h * 0.5f}
        };

        for (int i = 0; i < 8; ++i) {
            Rect hRect{handles[i].x - handleSizeWorld * 0.5f, handles[i].y - handleSizeWorld * 0.5f, handleSizeWorld, handleSizeWorld};
            renderer.setDrawColor(Color::White());
            renderer.fillRect(hRect);
            renderer.setDrawColor(Color(30, 40, 55));
            renderer.drawRect(hRect);
        }
    }
}

void Editor::renderToolbar(Renderer& renderer, const Vec2& screenSize) {
    renderer.setDrawColor(Color(18, 24, 34, 250));
    renderer.fillRect(m_toolbarRect);
    renderer.setDrawColor(Color(45, 58, 78));
    renderer.drawLine(0.0f, m_toolbarRect.h, screenSize.x, m_toolbarRect.h);

    Vec2 spawnPos = m_camera ? m_camera->position : Vec2{0.0f, 0.0f};

    float curX = 12.0f;
    float btnY = 8.0f;
    float btnH = 30.0f;

    // 1. + Body Dropdown/Button
    if (m_ui.button(renderer, 101, Rect{curX, btnY, 90.0f, btnH}, "+ Body")) {
        m_showCreationMenu = (m_creationSubmenu == 1) ? !m_showCreationMenu : true;
        m_creationSubmenu = 1;
    }
    curX += 96.0f;

    // 2. + Visual Object Button
    if (m_ui.button(renderer, 102, Rect{curX, btnY, 96.0f, btnH}, "+ Visual")) {
        m_showCreationMenu = (m_creationSubmenu == 2) ? !m_showCreationMenu : true;
        m_creationSubmenu = 2;
    }
    curX += 102.0f;

    // 3. + Particle Emitter Button
    if (m_ui.button(renderer, 103, Rect{curX, btnY, 104.0f, btnH}, "+ Particle")) {
        m_showCreationMenu = (m_creationSubmenu == 3) ? !m_showCreationMenu : true;
        m_creationSubmenu = 3;
    }
    curX += 110.0f;

    // 4. + Text Box Button
    if (m_ui.button(renderer, 104, Rect{curX, btnY, 84.0f, btnH}, "+ Text")) {
        createTextBox(spawnPos, "World Text");
    }
    curX += 90.0f;

    // 5. + Distance Joint Button
    if (m_ui.button(renderer, 105, Rect{curX, btnY, 84.0f, btnH}, "+ Joint", m_jointCreationMode)) {
        m_jointCreationMode = !m_jointCreationMode;
        m_jointFirstBodyId = 0;
        if (m_jointCreationMode) {
            m_notificationText = "Joint Mode: Click first body to connect";
            m_notificationColor = Color::Cyan();
            m_notificationTimer = 3.0f;
        }
    }
    curX += 96.0f;

    // Separator
    m_ui.separator(renderer, curX, btnY + 4.0f, 0.0f);
    renderer.setDrawColor(Color(55, 68, 90));
    renderer.drawLine(curX, btnY + 2.0f, curX, btnY + btnH - 2.0f);
    curX += 12.0f;

    // 6. Save JSON
    if (m_ui.button(renderer, 106, Rect{curX, btnY, 78.0f, btnH}, "Save (S)")) {
        saveScene();
    }
    curX += 84.0f;

    // 7. Audio Settings Toggle
    if (m_ui.button(renderer, 107, Rect{curX, btnY, 68.0f, btnH}, "Audio", m_showAudioPanel)) {
        m_showAudioPanel = !m_showAudioPanel;
    }
    curX += 74.0f;

    // 8. Delete Selected
    if (m_selectionType != SelectionType::None) {
        if (m_ui.button(renderer, 108, Rect{curX, btnY, 74.0f, btnH}, "Delete")) {
            deleteSelected();
        }
        curX += 80.0f;
    }

    // 9. Reset Camera
    if (m_ui.button(renderer, 109, Rect{curX, btnY, 84.0f, btnH}, "Reset Cam")) {
        if (m_camera) {
            m_camera->position = Vec2{0.0f, 0.0f};
            m_camera->zoom = 1.0f;
        }
    }

    // Edit mode badge on far right
    renderer.setDrawColor(Color::Yellow());
    renderer.drawDebugText("EDIT MODE [PAUSED]", screenSize.x - 170.0f, btnY + 9.0f, 1.0f);

    // Render Sub-creation dropdown popovers
    if (m_showCreationMenu) {
        if (m_creationSubmenu == 1) { // Body shapes
            Rect popRect{12.0f, 48.0f, 150.0f, 150.0f};
            renderer.setDrawColor(Color(24, 30, 42, 250));
            renderer.fillRoundedRect(popRect, 4.0f);
            renderer.setDrawColor(Color(55, 70, 95));
            renderer.drawRoundedRect(popRect, 4.0f);

            if (m_ui.button(renderer, 120, Rect{16.0f, 52.0f, 142.0f, 22.0f}, "+ Rigid Circle")) {
                createRigidBody(spawnPos, BodyShapeType::Circle);
                m_showCreationMenu = false;
            }
            if (m_ui.button(renderer, 121, Rect{16.0f, 76.0f, 142.0f, 22.0f}, "+ Rigid Rect")) {
                createRigidBody(spawnPos, BodyShapeType::Rectangle);
                m_showCreationMenu = false;
            }
            if (m_ui.button(renderer, 122, Rect{16.0f, 100.0f, 142.0f, 22.0f}, "+ Static Rect")) {
                createStaticBody(spawnPos, BodyShapeType::Rectangle);
                m_showCreationMenu = false;
            }
            if (m_ui.button(renderer, 123, Rect{16.0f, 124.0f, 142.0f, 22.0f}, "+ Static Rounded")) {
                createStaticBody(spawnPos, BodyShapeType::RoundedRectangle);
                m_showCreationMenu = false;
            }
            if (m_ui.button(renderer, 124, Rect{16.0f, 148.0f, 142.0f, 22.0f}, "+ Rigid Star")) {
                createRigidBody(spawnPos, BodyShapeType::Star);
                m_showCreationMenu = false;
            }
        } else if (m_creationSubmenu == 2) { // Visual shapes
            Rect popRect{108.0f, 48.0f, 140.0f, 126.0f};
            renderer.setDrawColor(Color(24, 30, 42, 250));
            renderer.fillRoundedRect(popRect, 4.0f);
            renderer.setDrawColor(Color(55, 70, 95));
            renderer.drawRoundedRect(popRect, 4.0f);

            if (m_ui.button(renderer, 130, Rect{112.0f, 52.0f, 132.0f, 22.0f}, "+ Ring Visual")) {
                createRenderObject(spawnPos, RenderObjectType::Ring);
                m_showCreationMenu = false;
            }
            if (m_ui.button(renderer, 131, Rect{112.0f, 76.0f, 132.0f, 22.0f}, "+ Glow Aura")) {
                createRenderObject(spawnPos, RenderObjectType::Glow);
                m_showCreationMenu = false;
            }
            if (m_ui.button(renderer, 132, Rect{112.0f, 100.0f, 132.0f, 22.0f}, "+ Filled Rect")) {
                createRenderObject(spawnPos, RenderObjectType::FilledRect);
                m_showCreationMenu = false;
            }
            if (m_ui.button(renderer, 133, Rect{112.0f, 124.0f, 132.0f, 22.0f}, "+ Circle Visual")) {
                createRenderObject(spawnPos, RenderObjectType::Circle);
                m_showCreationMenu = false;
            }
        } else if (m_creationSubmenu == 3) { // Particle presets
            Rect popRect{210.0f, 48.0f, 150.0f, 126.0f};
            renderer.setDrawColor(Color(24, 30, 42, 250));
            renderer.fillRoundedRect(popRect, 4.0f);
            renderer.setDrawColor(Color(55, 70, 95));
            renderer.drawRoundedRect(popRect, 4.0f);

            if (m_ui.button(renderer, 140, Rect{214.0f, 52.0f, 142.0f, 22.0f}, "+ Sparks Emitter")) {
                createParticleEmitter(spawnPos, EmitterPreset::Sparks);
                m_showCreationMenu = false;
            }
            if (m_ui.button(renderer, 141, Rect{214.0f, 76.0f, 142.0f, 22.0f}, "+ Explosion Burst")) {
                createParticleEmitter(spawnPos, EmitterPreset::Explosion);
                m_showCreationMenu = false;
            }
            if (m_ui.button(renderer, 142, Rect{214.0f, 100.0f, 142.0f, 22.0f}, "+ Smoke Column")) {
                createParticleEmitter(spawnPos, EmitterPreset::Smoke);
                m_showCreationMenu = false;
            }
            if (m_ui.button(renderer, 143, Rect{214.0f, 124.0f, 142.0f, 22.0f}, "+ Fire / Thruster")) {
                createParticleEmitter(spawnPos, EmitterPreset::Fire);
                m_showCreationMenu = false;
            }
        }
    }
}

void Editor::renderInspector(Renderer& renderer, const Vec2& screenSize) {
    if (m_selectionType == SelectionType::None) return;

    float panelW = 310.0f;
    float panelH = 520.0f;
    float panelX = screenSize.x - panelW - 14.0f;
    float panelY = 56.0f;
    m_inspectorRect = Rect{panelX, panelY, panelW, panelH};

    // Inspector base panel
    std::string title = "INSPECTOR";
    if (m_selectionType == SelectionType::Body && m_selectedBody) {
        title = (m_selectedBody->type == BodyType::Static ? "STATIC BODY #" : "RIGID BODY #") + std::to_string(m_selectedBody->id);
    } else if (m_selectionType == SelectionType::RenderObject) {
        title = "RENDER OBJECT";
    } else if (m_selectionType == SelectionType::ParticleEmitter) {
        title = "PARTICLE EMITTER";
    } else if (m_selectionType == SelectionType::Joint) {
        title = "DISTANCE JOINT";
    }

    m_ui.panel(renderer, m_inspectorRect, title);

    float curX = panelX + 12.0f;
    float curY = panelY + 36.0f;
    float contentW = panelW - 24.0f;

    // =========================================================================
    // 1. BODY INSPECTOR
    // =========================================================================
    if (m_selectionType == SelectionType::Body && m_selectedBody) {
        // Tab strip: [Transform] [Physics] [Visual] [Script]
        float tabW = contentW / 4.0f;
        if (m_ui.tabButton(renderer, 201, Rect{curX, curY, tabW, 26.0f}, "Trans", m_activeInspectorTab == 0)) m_activeInspectorTab = 0;
        if (m_ui.tabButton(renderer, 202, Rect{curX + tabW, curY, tabW, 26.0f}, "Phys", m_activeInspectorTab == 1)) m_activeInspectorTab = 1;
        if (m_ui.tabButton(renderer, 203, Rect{curX + tabW * 2.0f, curY, tabW, 26.0f}, "Vis", m_activeInspectorTab == 2)) m_activeInspectorTab = 2;
        if (m_ui.tabButton(renderer, 204, Rect{curX + tabW * 3.0f, curY, tabW, 26.0f}, "Script", m_activeInspectorTab == 3)) m_activeInspectorTab = 3;

        curY += 34.0f;

        if (m_activeInspectorTab == 0) { // Transform
            m_ui.dragFloat(renderer, 210, Rect{curX, curY, contentW, 24.0f}, "Pos X", m_selectedBody->x_pos, 1.0f);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 211, Rect{curX, curY, contentW, 24.0f}, "Pos Y", m_selectedBody->y_pos, 1.0f);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 212, Rect{curX, curY, contentW, 24.0f}, "Radius X", m_selectedBody->x_rad, 0.5f, 2.0f, 1000.0f);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 213, Rect{curX, curY, contentW, 24.0f}, "Radius Y", m_selectedBody->y_rad, 0.5f, 2.0f, 1000.0f);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 214, Rect{curX, curY, contentW, 24.0f}, "Rotation", m_selectedBody->rotation, 1.0f, -360.0f, 360.0f, "%.1f deg");
            curY += 28.0f;
        } else if (m_activeInspectorTab == 1) { // Physics
            if (m_selectedBody->type == BodyType::Kinematic) {
                auto* kb = static_cast<KinematicBody*>(m_selectedBody);
                m_ui.dragFloat(renderer, 220, Rect{curX, curY, contentW, 24.0f}, "Mass", kb->mass, 0.2f, 0.1f, 1000.0f);
                curY += 28.0f;
                m_ui.dragFloat(renderer, 221, Rect{curX, curY, contentW, 24.0f}, "Rigidity", kb->rigidity, 0.05f, 0.0f, 1.0f);
                curY += 28.0f;
                m_ui.dragFloat(renderer, 222, Rect{curX, curY, contentW, 24.0f}, "Density", kb->density, 0.1f, 0.1f, 20.0f);
                curY += 28.0f;
                m_ui.dragFloat(renderer, 223, Rect{curX, curY, contentW, 24.0f}, "Vel X", kb->x_vel, 2.0f);
                curY += 28.0f;
                m_ui.dragFloat(renderer, 224, Rect{curX, curY, contentW, 24.0f}, "Vel Y", kb->y_vel, 2.0f);
                curY += 28.0f;
                m_ui.checkbox(renderer, 225, Rect{curX, curY, contentW, 24.0f}, "Colliding", kb->colliding);
                curY += 28.0f;
                m_ui.checkbox(renderer, 226, Rect{curX, curY, contentW, 24.0f}, "Fixed Anchor", kb->isFixed);
                curY += 28.0f;
            } else {
                auto* sb = static_cast<StaticBody*>(m_selectedBody);
                m_ui.dragFloat(renderer, 230, Rect{curX, curY, contentW, 24.0f}, "Friction", sb->friction, 0.05f, 0.0f, 1.0f);
                curY += 28.0f;
            }
        } else if (m_activeInspectorTab == 2) { // Visual
            m_ui.label(renderer, Rect{curX, curY, contentW, 20.0f}, "Color Preset:", Color(160, 175, 195));
            curY += 22.0f;
            m_ui.colorSwatchGrid(renderer, 300, Rect{curX, curY, contentW, 46.0f}, m_selectedBody->color, s_palette);
            curY += 54.0f;

            m_ui.dragFloat(renderer, 240, Rect{curX, curY, contentW, 24.0f}, "Outline Thick", m_selectedBody->outlineThickness, 0.2f, 0.0f, 20.0f);
            curY += 28.0f;

            if (m_selectedBody->type == BodyType::Kinematic) {
                auto* kb = static_cast<KinematicBody*>(m_selectedBody);
                m_ui.dragFloat(renderer, 241, Rect{curX, curY, contentW, 24.0f}, "Trail Seconds", kb->trailLifetime, 0.5f, 0.0f, 60.0f);
                curY += 28.0f;
            }
        } else if (m_activeInspectorTab == 3) { // Script Attachment
            m_ui.label(renderer, Rect{curX, curY, contentW, 20.0f}, "Attached C++ Script:", Color(160, 175, 195));
            curY += 24.0f;

            std::string currentScript = m_selectedBody->scriptName.empty() ? "(None)" : m_selectedBody->scriptName;
            m_ui.label(renderer, Rect{curX, curY, contentW, 22.0f}, "Current: " + currentScript, Color::Cyan());
            curY += 26.0f;

            auto registered = ScriptRegistry::getRegisteredNames();
            std::vector<std::string> scriptOptions = {"(None)"};
            for (const auto& s : registered) scriptOptions.push_back(s);

            int selectedIdx = 0;
            for (size_t i = 0; i < scriptOptions.size(); ++i) {
                if (scriptOptions[i] == m_selectedBody->scriptName) {
                    selectedIdx = static_cast<int>(i);
                    break;
                }
            }

            if (m_ui.dropdown(renderer, 260, Rect{curX, curY, contentW, 26.0f}, "Select Script", scriptOptions, selectedIdx, m_dropdownOpen)) {
                if (selectedIdx == 0) {
                    m_selectedBody->detachScript();
                    m_notificationText = "Detached script from Body";
                    m_notificationColor = Color::Orange();
                    m_notificationTimer = 2.0f;
                } else {
                    m_selectedBody->attachScript(scriptOptions[selectedIdx]);
                    m_notificationText = "Attached '" + scriptOptions[selectedIdx] + "' to Body";
                    m_notificationColor = Color::Green();
                    m_notificationTimer = 3.0f;
                }
            }
            curY += 34.0f;

            m_ui.label(renderer, Rect{curX, curY, contentW, 60.0f},
                       "Scripts compile with the engine and run lifecycle hooks (onStart, onUpdate, onCollision).",
                       Color(120, 135, 155));
            curY += 66.0f;
        }

        // Action Buttons at bottom
        float botY = panelY + panelH - 36.0f;
        if (m_ui.button(renderer, 280, Rect{curX, botY, 136.0f, 26.0f}, "Duplicate")) {
            duplicateSelected();
        }
        if (m_ui.button(renderer, 281, Rect{curX + 144.0f, botY, 142.0f, 26.0f}, "Delete Body")) {
            deleteSelected();
        }

    // =========================================================================
    // 2. RENDER OBJECT & TEXT BOX INSPECTOR
    // =========================================================================
    } else if (m_selectionType == SelectionType::RenderObject && m_world) {
        auto& objs = m_world->getRenderObjects();
        if (m_selectedRenderObjIdx >= 0 && m_selectedRenderObjIdx < static_cast<int>(objs.size())) {
            auto& ro = objs[m_selectedRenderObjIdx];

            m_ui.dragFloat(renderer, 310, Rect{curX, curY, contentW, 24.0f}, "Pos X", ro.position.x, 1.0f);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 311, Rect{curX, curY, contentW, 24.0f}, "Pos Y", ro.position.y, 1.0f);
            curY += 28.0f;

            if (ro.type == RenderObjectType::Text) {
                m_ui.label(renderer, Rect{curX, curY, contentW, 20.0f}, "Editable Text:", Color(160, 175, 195));
                curY += 22.0f;
                m_ui.textInput(renderer, 320, Rect{curX, curY, contentW, 26.0f}, ro.text, "Enter text...");
                curY += 32.0f;

                m_ui.dragFloat(renderer, 321, Rect{curX, curY, contentW, 24.0f}, "Font Scale", ro.textScale, 0.1f, 0.5f, 10.0f);
                curY += 28.0f;
            } else {
                m_ui.dragFloat(renderer, 330, Rect{curX, curY, contentW, 24.0f}, "Radius", ro.radius, 0.5f, 1.0f, 1000.0f);
                curY += 28.0f;
                m_ui.dragFloat(renderer, 331, Rect{curX, curY, contentW, 24.0f}, "Thickness", ro.thickness, 0.2f, 0.5f, 50.0f);
                curY += 28.0f;
                m_ui.dragFloat(renderer, 332, Rect{curX, curY, contentW, 24.0f}, "Pulse Speed", ro.pulseSpeed, 0.1f, 0.0f, 20.0f);
                curY += 28.0f;
                m_ui.checkbox(renderer, 333, Rect{curX, curY, contentW, 24.0f}, "Expanding Ring", ro.expanding);
                curY += 28.0f;
            }

            m_ui.label(renderer, Rect{curX, curY, contentW, 20.0f}, "Color Palette:", Color(160, 175, 195));
            curY += 22.0f;
            m_ui.colorSwatchGrid(renderer, 340, Rect{curX, curY, contentW, 46.0f}, ro.color, s_palette);
            curY += 54.0f;

            float botY = panelY + panelH - 36.0f;
            if (m_ui.button(renderer, 350, Rect{curX, botY, contentW, 26.0f}, "Delete Visual Object")) {
                deleteSelected();
            }
        }

    // =========================================================================
    // 3. PARTICLE EMITTER INSPECTOR
    // =========================================================================
    } else if (m_selectionType == SelectionType::ParticleEmitter && m_particleSystem) {
        ParticleEmitter* e = m_particleSystem->findEmitter(m_selectedEmitterId);
        if (e) {
            m_ui.dragFloat(renderer, 410, Rect{curX, curY, contentW, 24.0f}, "Pos X", e->position.x, 1.0f);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 411, Rect{curX, curY, contentW, 24.0f}, "Pos Y", e->position.y, 1.0f);
            curY += 28.0f;

            m_ui.checkbox(renderer, 420, Rect{curX, curY, contentW, 24.0f}, "Continuous Stream", e->continuous);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 421, Rect{curX, curY, contentW, 24.0f}, "Spawn Rate", e->spawnRate, 1.0f, 1.0f, 500.0f);
            curY += 28.0f;
            m_ui.dragInt(renderer, 422, Rect{curX, curY, contentW, 24.0f}, "Burst Count", e->burstCount, 1, 1, 200);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 423, Rect{curX, curY, contentW, 24.0f}, "Speed Min", e->minSpeed, 2.0f, 0.0f, 1000.0f);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 424, Rect{curX, curY, contentW, 24.0f}, "Speed Max", e->maxSpeed, 2.0f, 0.0f, 1000.0f);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 425, Rect{curX, curY, contentW, 24.0f}, "Spread Angle", e->spreadAngle, 1.0f, 0.0f, 360.0f, "%.0f deg");
            curY += 28.0f;

            // Trigger Burst Test Button
            if (m_ui.button(renderer, 430, Rect{curX, curY, contentW, 26.0f}, "Trigger Burst Test")) {
                m_particleSystem->triggerBurst(e->id);
                if (m_audio) m_audio->playSpatialSynth(SynthSoundType::Explosion, e->position, 0.8f);
            }
            curY += 34.0f;

            float botY = panelY + panelH - 36.0f;
            if (m_ui.button(renderer, 440, Rect{curX, botY, contentW, 26.0f}, "Delete Emitter")) {
                deleteSelected();
            }
        }

    // =========================================================================
    // 4. DISTANCE JOINT INSPECTOR
    // =========================================================================
    } else if (m_selectionType == SelectionType::Joint && m_world) {
        DistanceJoint* dj = m_world->findDistanceJoint(m_selectedJointId);
        if (dj) {
            m_ui.label(renderer, Rect{curX, curY, contentW, 20.0f}, "Connected Bodies:", Color(160, 175, 195));
            curY += 22.0f;
            m_ui.label(renderer, Rect{curX, curY, contentW, 20.0f}, "Body A: #" + std::to_string(dj->bodyAId) + " | Body B: #" + std::to_string(dj->bodyBId), Color::Cyan());
            curY += 26.0f;

            m_ui.dragFloat(renderer, 510, Rect{curX, curY, contentW, 24.0f}, "Length", dj->length, 1.0f, 5.0f, 2000.0f);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 511, Rect{curX, curY, contentW, 24.0f}, "Stiffness", dj->stiffness, 0.05f, 0.0f, 1.0f);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 512, Rect{curX, curY, contentW, 24.0f}, "Damping", dj->damping, 0.05f, 0.0f, 10.0f);
            curY += 28.0f;
            m_ui.dragFloat(renderer, 513, Rect{curX, curY, contentW, 24.0f}, "Thickness", dj->thickness, 0.2f, 1.0f, 20.0f);
            curY += 28.0f;
            m_ui.checkbox(renderer, 514, Rect{curX, curY, contentW, 24.0f}, "Visible", dj->visible);
            curY += 28.0f;

            float botY = panelY + panelH - 36.0f;
            if (m_ui.button(renderer, 520, Rect{curX, botY, contentW, 26.0f}, "Delete Joint")) {
                deleteSelected();
            }
        }
    }
}

void Editor::renderAudioPanel(Renderer& renderer, const Vec2& screenSize) {
    if (!m_audio) return;

    float pW = 280.0f;
    float pH = 230.0f;
    float pX = screenSize.x - pW - 330.0f;
    float pY = 56.0f;
    m_audioPanelRect = Rect{pX, pY, pW, pH};

    m_ui.panel(renderer, m_audioPanelRect, "AUDIO ENGINE");

    float curX = pX + 12.0f;
    float curY = pY + 36.0f;
    float contentW = pW - 24.0f;

    float masterVol = m_audio->getMasterVolume();
    if (m_ui.dragFloat(renderer, 601, Rect{curX, curY, contentW, 24.0f}, "Master Vol", masterVol, 0.02f, 0.0f, 1.0f, "%.2f")) {
        m_audio->setMasterVolume(masterVol);
    }
    curY += 28.0f;

    float sfxVol = m_audio->getSoundVolume();
    if (m_ui.dragFloat(renderer, 602, Rect{curX, curY, contentW, 24.0f}, "SFX Vol", sfxVol, 0.02f, 0.0f, 1.0f, "%.2f")) {
        m_audio->setSoundVolume(sfxVol);
    }
    curY += 28.0f;

    float musVol = m_audio->getMusicVolume();
    if (m_ui.dragFloat(renderer, 603, Rect{curX, curY, contentW, 24.0f}, "Music Vol", musVol, 0.02f, 0.0f, 1.0f, "%.2f")) {
        m_audio->setMusicVolume(musVol);
    }
    curY += 32.0f;

    m_ui.label(renderer, Rect{curX, curY, contentW, 18.0f}, "SFX Synthesizer Test:", Color(160, 175, 195));
    curY += 22.0f;

    float btnW = (contentW - 8.0f) / 3.0f;
    if (m_ui.button(renderer, 610, Rect{curX, curY, btnW, 24.0f}, "Click")) {
        m_audio->playSynth(SynthSoundType::Click, 1.0f);
    }
    if (m_ui.button(renderer, 611, Rect{curX + btnW + 4.0f, curY, btnW, 24.0f}, "Jump")) {
        m_audio->playSynth(SynthSoundType::Jump, 1.0f);
    }
    if (m_ui.button(renderer, 612, Rect{curX + (btnW + 4.0f) * 2.0f, curY, btnW, 24.0f}, "Boom")) {
        m_audio->playSynth(SynthSoundType::Explosion, 1.0f);
    }
    curY += 28.0f;

    if (m_ui.button(renderer, 613, Rect{curX, curY, btnW, 24.0f}, "Coin")) {
        m_audio->playSynth(SynthSoundType::Coin, 1.0f);
    }
    if (m_ui.button(renderer, 614, Rect{curX + btnW + 4.0f, curY, btnW, 24.0f}, "Laser")) {
        m_audio->playSynth(SynthSoundType::Laser, 1.0f);
    }
    if (m_ui.button(renderer, 615, Rect{curX + (btnW + 4.0f) * 2.0f, curY, btnW, 24.0f}, "Bounce")) {
        m_audio->playSynth(SynthSoundType::Bounce, 1.0f);
    }
}

} // namespace Boxer
