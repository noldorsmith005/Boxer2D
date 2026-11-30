#include <boxer.hpp>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <cmath>
#include <vector>
#include <algorithm>
#include <string>

using namespace Boxer;

static constexpr float PI = 3.14159265358979323846f;
static constexpr float DEG_TO_RAD = PI / 180.0f;
static constexpr float RAD_TO_DEG = 180.0f / PI;

// Double Pendulum Geometric and Physical Parameters
struct PendulumConfig {
    Vec2 anchorPos = Vec2{0.0f, -120.0f};
    float l1 = 150.0f;       // Length of upper rod
    float l2 = 130.0f;       // Length of lower rod
    float m1 = 4.0f;         // Mass of upper bob
    float m2 = 2.5f;         // Mass of lower bob
    float r1 = 16.0f;        // Radius of upper bob
    float r2 = 14.0f;        // Radius of lower bob
};

static const PendulumConfig g_config;

// Preset initial release configurations
struct PresetDef {
    const char* name;
    float deg1;
    float deg2;
    const char* description;
};

static const std::vector<PresetDef> g_presets = {
    {"High-Energy Inverted", 175.0f, 175.0f, "Mesmerizing chaotic tumbling loops near apex"},
    {"Right-Angle Classic",  90.0f,  90.0f,  "Textbook horizontal release demonstrating non-linear chaos"},
    {"Loop-the-Loop Flip",  140.0f,   0.0f,  "Rapid acrobatic energy exchanges and whip-like rotations"},
    {"Small-Angle Harmonic",  20.0f,  15.0f,  "Quasi-periodic beats and coupled linear harmonic motion"}
};

// Runtime simulation telemetry and state
struct SimulationState {
    uint32_t anchorStaticId = 0;
    uint32_t bob1Id = 0;
    uint32_t bob2Id = 0;
    uint32_t joint1Id = 0;
    uint32_t joint2Id = 0;

    // Chaos Twin Pendulum state
    bool chaosMode = false;
    uint32_t twinBob1Id = 0;
    uint32_t twinBob2Id = 0;
    uint32_t twinJoint1Id = 0;
    uint32_t twinJoint2Id = 0;

    // Presets & Parameters
    int currentPreset = 0;   // 0-indexed into g_presets
    int gravityIndex = 0;    // 0: Earth, 1: Moon, 2: Zero-G, 3: Heavy
    bool dampingActive = false;
    bool showHUD = true;
    bool trailsEnabled = true;

    // Interactive Dragging
    uint32_t hoveredBodyId = 0;
    uint32_t grabbedBodyId = 0;
    bool isDragging = false;
    Vec2 dragMousePos{0.0f, 0.0f};
    Vec2 lockedInnerPos{0.0f, 0.0f};
    Vec2 lockedB2Offset{0.0f, 0.0f};
    float lockedRelativeAngle = 0.0f;
    float currentL1 = 150.0f;
    float currentL2 = 130.0f;

    // Telemetry
    float theta1 = 0.0f;     // in degrees
    float theta2 = 0.0f;     // in degrees
    float omega1 = 0.0f;     // in deg/s
    float omega2 = 0.0f;     // in deg/s
    float kineticEnergy = 0.0f;
    float potentialEnergy = 0.0f;
    float totalEnergy = 0.0f;
    float initialEnergy = 0.0f;
    float chaosDivergence = 0.0f; // Distance between Bob2 and TwinBob2 in pixels
} simState;

static const std::vector<std::pair<std::string, float>> g_gravityModes = {
    {"Earth (600 px/s^2)", 600.0f},
    {"Moon (200 px/s^2)",  200.0f},
    {"Zero-G (0 px/s^2)",    0.0f},
    {"Heavy (1200 px/s^2)", 1200.0f}
};

// Forward declaration
void setPendulumRelease(World& world, float deg1, float deg2, float l1Override = -1.0f, float l2Override = -1.0f);
void spawnTwinPendulum(World& world);
void removeTwinPendulum(World& world);

// Setup the double pendulum scene
void setupDoublePendulumScene(World& world) {
    world.clear();

    // 1. World Constants
    world.gravity = Vec2{0.0f, g_gravityModes[simState.gravityIndex].second};
    world.drag = simState.dampingActive ? 0.012f : 0.0f;
    world.bounds = Rect{-640.0f, -360.0f, 1280.0f, 720.0f};
    world.boundsEnabled = false; // Open space for unrestricted pendulum swing
    world.boundsRestitution = 0.8f;
    world.floorFriction = 0.2f;
    world.subSteps = 32;         // High precision symplectic substepping
    world.constraintIterations = 4;
    world.timeScale = 1.0f;

    // 2. Static Mounting Bracket (Decorative Anchor Housing)
    StaticBody* bracket = world.addStaticBody(
        StaticBody(g_config.anchorPos.x, g_config.anchorPos.y - 15.0f, 35.0f, 12.0f)
            .withShape(BodyShapeType::RoundedRectangle)
            .withColor(Color(45, 55, 75), Color(100, 140, 190, 220), 2.0f)
    );
    simState.anchorStaticId = bracket->id;

    // 3. Calculate initial positions for current preset
    const auto& preset = g_presets[simState.currentPreset];
    float rad1 = preset.deg1 * DEG_TO_RAD;
    float rad2 = preset.deg2 * DEG_TO_RAD;

    Vec2 p1 = g_config.anchorPos + Vec2{g_config.l1 * std::sin(rad1), g_config.l1 * std::cos(rad1)};
    Vec2 p2 = p1 + Vec2{g_config.l2 * std::sin(rad2), g_config.l2 * std::cos(rad2)};

    // 4. Upper Kinematic Bob (Bob 1)
    KinematicBody* b1 = world.addKinematicBody(
        KinematicBody(p1.x, p1.y, g_config.r1)
            .withColor(Color(45, 205, 240), Color(160, 240, 255, 230), 2.0f)
            .withPhysics(g_config.m1, 0.9f)
            .withColliding(false) // Phase freely without self-collision
    );
    simState.bob1Id = b1->id;

    // 5. Lower Kinematic Bob (Bob 2) - Equipped with vivid motion trail
    KinematicBody* b2 = world.addKinematicBody(
        KinematicBody(p2.x, p2.y, g_config.r2)
            .withColor(Color(255, 95, 65), Color(255, 185, 170, 230), 2.0f)
            .withPhysics(g_config.m2, 0.9f)
            .withTrail(simState.trailsEnabled ? 14.0f : 0.0f, 0.8f)
            .withColliding(false),
        BodyAttachments().withTrail(Color(255, 110, 80, 210))
    );
    simState.bob2Id = b2->id;

    // 6. Distance Joints (Rods)
    // Upper Rod: Anchor -> Bob 1
    DistanceJoint* j1 = world.addDistanceJoint(
        DistanceJoint()
            .withAnchors(g_config.anchorPos, Vec2{0.0f, 0.0f})
            .withLength(g_config.l1)
            .withStiffness(1.0f)
            .withColor(Color(200, 215, 235, 240), 4.0f)
    );
    j1->bodyAId = 0; // World anchor
    j1->bodyBId = b1->id;
    simState.joint1Id = j1->id;

    // Lower Rod: Bob 1 -> Bob 2
    DistanceJoint* j2 = world.addDistanceJoint(
        DistanceJoint()
            .withAnchors(Vec2{0.0f, 0.0f}, Vec2{0.0f, 0.0f})
            .withLength(g_config.l2)
            .withStiffness(1.0f)
            .withColor(Color(220, 225, 240, 240), 3.5f)
    );
    j2->bodyAId = b1->id;
    j2->bodyBId = b2->id;
    simState.joint2Id = j2->id;

    // Calculate baseline initial potential energy
    float gy = world.gravity.y;
    simState.initialEnergy = - (g_config.m1 * gy * (p1.y - g_config.anchorPos.y) +
                               g_config.m2 * gy * (p2.y - g_config.anchorPos.y));

    // If Chaos mode was active, respawn twin pendulum
    if (simState.chaosMode) {
        spawnTwinPendulum(world);
    }

    // Apply any external overrides from JSON if present
    std::string err;
    if (SceneSerializer::applyJsonToWorld(world, "double_pendulum.json", &err)) {
        std::cout << "[Double Pendulum] Loaded scene overrides from double_pendulum.json" << std::endl;
    }

    // Initialize release angles to current preset
    const auto& initPreset = g_presets[simState.currentPreset];
    setPendulumRelease(world, initPreset.deg1, initPreset.deg2);
}

// Spawns a comparison "Twin" double pendulum with a tiny angular offset (0.001 rad = 0.057 deg)
void spawnTwinPendulum(World& world) {
    removeTwinPendulum(world);

    // Read current Primary Bob angles and rod lengths
    KinematicBody* b1 = world.findKinematicBody(simState.bob1Id);
    KinematicBody* b2 = world.findKinematicBody(simState.bob2Id);
    DistanceJoint* j1 = world.findDistanceJoint(simState.joint1Id);
    DistanceJoint* j2 = world.findDistanceJoint(simState.joint2Id);
    if (!b1 || !b2) return;

    float l1 = j1 ? j1->length : simState.currentL1;
    float l2 = j2 ? j2->length : simState.currentL2;

    float rad1 = simState.theta1 * DEG_TO_RAD;
    // Infinitesimal perturbation of 0.001 rad to demonstrate the Butterfly Effect
    float rad2 = (simState.theta2 * DEG_TO_RAD) + 0.001f;

    Vec2 p1 = g_config.anchorPos + Vec2{l1 * std::sin(rad1), l1 * std::cos(rad1)};
    Vec2 p2 = p1 + Vec2{l2 * std::sin(rad2), l2 * std::cos(rad2)};

    // Twin Upper Bob (Electric Violet)
    KinematicBody* tb1 = world.addKinematicBody(
        KinematicBody(p1.x, p1.y, g_config.r1 - 2.0f)
            .withColor(Color(185, 90, 255), Color(225, 175, 255, 230), 1.5f)
            .withPhysics(g_config.m1, 0.9f)
            .withColliding(false)
    );
    simState.twinBob1Id = tb1->id;

    // Twin Lower Bob (Neon Magenta) with distinct trail
    KinematicBody* tb2 = world.addKinematicBody(
        KinematicBody(p2.x, p2.y, g_config.r2 - 2.0f)
            .withColor(Color(255, 60, 190), Color(255, 170, 230, 230), 1.5f)
            .withPhysics(g_config.m2, 0.9f)
            .withTrail(simState.trailsEnabled ? 14.0f : 0.0f, 0.8f)
            .withColliding(false),
        BodyAttachments().withTrail(Color(255, 75, 200, 200))
    );
    simState.twinBob2Id = tb2->id;

    // Twin Rod 1
    DistanceJoint* tj1 = world.addDistanceJoint(
        DistanceJoint()
            .withAnchors(g_config.anchorPos, Vec2{0.0f, 0.0f})
            .withLength(l1)
            .withStiffness(1.0f)
            .withColor(Color(200, 150, 255, 210), 3.0f)
    );
    tj1->bodyAId = 0;
    tj1->bodyBId = tb1->id;
    simState.twinJoint1Id = tj1->id;

    // Twin Rod 2
    DistanceJoint* tj2 = world.addDistanceJoint(
        DistanceJoint()
            .withAnchors(Vec2{0.0f, 0.0f}, Vec2{0.0f, 0.0f})
            .withLength(l2)
            .withStiffness(1.0f)
            .withColor(Color(240, 140, 230, 210), 2.5f)
    );
    tj2->bodyAId = tb1->id;
    tj2->bodyBId = tb2->id;
    simState.twinJoint2Id = tj2->id;

    std::cout << "[Double Pendulum] Chaos Twin Pendulum spawned with 0.001 rad perturbation!" << std::endl;
}

// Removes the Chaos Twin pendulum bodies and joints from the world
void removeTwinPendulum(World& world) {
    if (simState.twinBob1Id != 0) {
        world.removeBody(simState.twinBob1Id);
        simState.twinBob1Id = 0;
    }
    if (simState.twinBob2Id != 0) {
        world.removeBody(simState.twinBob2Id);
        simState.twinBob2Id = 0;
    }
    if (simState.twinJoint1Id != 0) {
        world.removeDistanceJoint(simState.twinJoint1Id);
        simState.twinJoint1Id = 0;
    }
    if (simState.twinJoint2Id != 0) {
        world.removeDistanceJoint(simState.twinJoint2Id);
        simState.twinJoint2Id = 0;
    }
    simState.chaosDivergence = 0.0f;
}

// Repositions the pendulum to given angles and resets velocities, optionally overriding lengths
void setPendulumRelease(World& world, float deg1, float deg2, float l1Override, float l2Override) {
    KinematicBody* b1 = world.findKinematicBody(simState.bob1Id);
    KinematicBody* b2 = world.findKinematicBody(simState.bob2Id);
    DistanceJoint* j1 = world.findDistanceJoint(simState.joint1Id);
    DistanceJoint* j2 = world.findDistanceJoint(simState.joint2Id);
    if (!b1 || !b2) return;

    float l1 = (l1Override > 0.0f) ? l1Override : (j1 ? j1->length : g_config.l1);
    float l2 = (l2Override > 0.0f) ? l2Override : (j2 ? j2->length : g_config.l2);

    if (j1) j1->length = l1;
    if (j2) j2->length = l2;
    simState.currentL1 = l1;
    simState.currentL2 = l2;

    float rad1 = deg1 * DEG_TO_RAD;
    float rad2 = deg2 * DEG_TO_RAD;

    Vec2 p1 = g_config.anchorPos + Vec2{l1 * std::sin(rad1), l1 * std::cos(rad1)};
    Vec2 p2 = p1 + Vec2{l2 * std::sin(rad2), l2 * std::cos(rad2)};

    b1->setPosition(p1);
    b1->setVelocity(0.0f, 0.0f);

    b2->setPosition(p2);
    b2->setVelocity(0.0f, 0.0f);
    b2->trailHistory.clear();

    float gy = world.gravity.y;
    simState.initialEnergy = - (g_config.m1 * gy * (p1.y - g_config.anchorPos.y) +
                               g_config.m2 * gy * (p2.y - g_config.anchorPos.y));

    if (simState.chaosMode) {
        spawnTwinPendulum(world);
    }
}

int main(int argc, char* argv[]) {
    // 1. Initialize Boxer Engine
    Engine engine;
    if (!engine.init(argc, argv, "Boxer 2D - Double Pendulum Chaos Simulation", 1280, 720, "double_pendulum.json")) {
        std::cerr << "Failed to initialize Boxer Engine!" << std::endl;
        return 1;
    }

    // 2. Setup World and Scene
    World world;
    setupDoublePendulumScene(world);
    engine.world = world;

    // 3. Custom Event Handler (Mouse dragging & Keyboard shortcuts)
    engine.onEvent = [&engine](const SDL_Event& event) {
        World* w = engine.getWorld();
        if (!w) return;

        // Mouse Drag-and-Drop Interaction
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            if (event.button.button == SDL_BUTTON_LEFT && !engine.isEditMode()) {
                Vec2 worldMouse = engine.getRenderer().screenToWorld(Vec2{event.button.x, event.button.y});

                KinematicBody* b1 = w->findKinematicBody(simState.bob1Id);
                KinematicBody* b2 = w->findKinematicBody(simState.bob2Id);

                if (b2 && (b2->getPosition() - worldMouse).length() <= b2->x_rad + 18.0f) {
                    simState.grabbedBodyId = b2->id;
                    simState.isDragging = true;
                    simState.dragMousePos = worldMouse;
                    if (b1) {
                        simState.lockedInnerPos = b1->getPosition();
                        b1->isFixed = true;
                        b1->setVelocity(0.0f, 0.0f);
                    }
                    b2->setVelocity(0.0f, 0.0f);
                    b2->trailHistory.clear();
                } else if (b1 && (b1->getPosition() - worldMouse).length() <= b1->x_rad + 18.0f) {
                    simState.grabbedBodyId = b1->id;
                    simState.isDragging = true;
                    simState.dragMousePos = worldMouse;
                    b1->setVelocity(0.0f, 0.0f);
                    if (b2) {
                        simState.lockedRelativeAngle = (simState.theta2 - simState.theta1) * DEG_TO_RAD;
                        b2->setVelocity(0.0f, 0.0f);
                        b2->trailHistory.clear();
                    }
                }
            }
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            if (event.button.button == SDL_BUTTON_LEFT) {
                if (simState.isDragging) {
                    KinematicBody* b1 = w->findKinematicBody(simState.bob1Id);
                    KinematicBody* b2 = w->findKinematicBody(simState.bob2Id);
                    DistanceJoint* j1 = w->findDistanceJoint(simState.joint1Id);
                    DistanceJoint* j2 = w->findDistanceJoint(simState.joint2Id);
                    if (b1) {
                        b1->isFixed = false;
                        b1->setVelocity(0.0f, 0.0f);
                    }
                    if (b2) {
                        b2->setVelocity(0.0f, 0.0f);
                        b2->trailHistory.clear();
                    }
                    if (simState.chaosMode && simState.twinBob1Id != 0) {
                        KinematicBody* tb1 = w->findKinematicBody(simState.twinBob1Id);
                        if (tb1) tb1->isFixed = false;
                    }
                    if (j1) simState.currentL1 = j1->length;
                    if (j2) simState.currentL2 = j2->length;
                    if (b1 && b2) {
                        float gy = w->gravity.y;
                        simState.initialEnergy = - (g_config.m1 * gy * (b1->getPosition().y - g_config.anchorPos.y) +
                                                   g_config.m2 * gy * (b2->getPosition().y - g_config.anchorPos.y));
                    }
                    if (simState.chaosMode) {
                        spawnTwinPendulum(*w);
                    }
                }
                simState.isDragging = false;
                simState.grabbedBodyId = 0;
            }
        } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
            Vec2 worldMouse = engine.getRenderer().screenToWorld(Vec2{event.motion.x, event.motion.y});
            simState.dragMousePos = worldMouse;

            // Update hover state
            KinematicBody* b1 = w->findKinematicBody(simState.bob1Id);
            KinematicBody* b2 = w->findKinematicBody(simState.bob2Id);
            simState.hoveredBodyId = 0;
            if (b2 && (b2->getPosition() - worldMouse).length() <= b2->x_rad + 18.0f) {
                simState.hoveredBodyId = b2->id;
            } else if (b1 && (b1->getPosition() - worldMouse).length() <= b1->x_rad + 18.0f) {
                simState.hoveredBodyId = b1->id;
            }
        } else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
            // Mouse wheel adjustments for rod lengths (fine height adjustment)
            if (event.wheel.y != 0.0f) {
                float deltaLen = event.wheel.y * 12.0f;
                uint32_t activeId = simState.isDragging ? simState.grabbedBodyId : simState.hoveredBodyId;

                // If active on Bob 1: adjust L1
                if (activeId == simState.bob1Id) {
                    DistanceJoint* j1 = w->findDistanceJoint(simState.joint1Id);
                    KinematicBody* b1 = w->findKinematicBody(simState.bob1Id);
                    KinematicBody* b2 = w->findKinematicBody(simState.bob2Id);
                    if (j1 && b1) {
                        float newLen = std::clamp(j1->length + deltaLen, 30.0f, 550.0f);
                        j1->length = newLen;
                        simState.currentL1 = newLen;

                        Vec2 d1 = b1->getPosition() - g_config.anchorPos;
                        float curDist1 = d1.length();
                        Vec2 oldP1 = b1->getPosition();
                        Vec2 newP1 = oldP1;
                        if (curDist1 > 0.001f) {
                            newP1 = g_config.anchorPos + (d1 / curDist1) * newLen;
                            b1->setPosition(newP1);
                            b1->setVelocity(0.0f, 0.0f);
                        }
                        if (b2) {
                            b2->setPosition(b2->getPosition() + (newP1 - oldP1));
                            b2->setVelocity(0.0f, 0.0f);
                            b2->trailHistory.clear();
                        }
                        if (simState.chaosMode) {
                            spawnTwinPendulum(*w);
                        }
                    }
                } else {
                    // Default or Bob 2 active: adjust L2
                    DistanceJoint* j2 = w->findDistanceJoint(simState.joint2Id);
                    KinematicBody* b1 = w->findKinematicBody(simState.bob1Id);
                    KinematicBody* b2 = w->findKinematicBody(simState.bob2Id);
                    if (j2 && b1 && b2) {
                        float newLen = std::clamp(j2->length + deltaLen, b1->x_rad + b2->x_rad + 4.0f, 550.0f);
                        j2->length = newLen;
                        simState.currentL2 = newLen;

                        Vec2 d2 = b2->getPosition() - b1->getPosition();
                        float curDist2 = d2.length();
                        if (curDist2 > 0.001f) {
                            b2->setPosition(b1->getPosition() + (d2 / curDist2) * newLen);
                            b2->setVelocity(0.0f, 0.0f);
                            b2->trailHistory.clear();
                        }
                        if (simState.chaosMode) {
                            spawnTwinPendulum(*w);
                        }
                    }
                }
            }
        }

        // Keyboard Controls
        if (event.type == SDL_EVENT_KEY_DOWN) {
            SDL_Keycode key = event.key.key;

            if (key == SDLK_SPACE) {
                engine.togglePause();
                engine.getAudio().playSynth(SynthSoundType::Click, 0.3f);
            } else if (key == SDLK_R) {
                const auto& preset = g_presets[simState.currentPreset];
                setPendulumRelease(*w, preset.deg1, preset.deg2);
                engine.getAudio().playSynth(SynthSoundType::Select, 0.4f);
            } else if (key == SDLK_L) {
                // Reset rod lengths to default
                setPendulumRelease(*w, simState.theta1, simState.theta2, g_config.l1, g_config.l2);
                engine.getAudio().playSynth(SynthSoundType::Click, 0.3f);
                std::cout << "[Double Pendulum] Reset rod lengths to default (L1: " << g_config.l1 << "px, L2: " << g_config.l2 << "px)" << std::endl;
            } else if (key == SDLK_1) {
                simState.currentPreset = 0;
                setPendulumRelease(*w, g_presets[0].deg1, g_presets[0].deg2);
                engine.getAudio().playSynth(SynthSoundType::Click, 0.35f);
            } else if (key == SDLK_2) {
                simState.currentPreset = 1;
                setPendulumRelease(*w, g_presets[1].deg1, g_presets[1].deg2);
                engine.getAudio().playSynth(SynthSoundType::Click, 0.35f);
            } else if (key == SDLK_3) {
                simState.currentPreset = 2;
                setPendulumRelease(*w, g_presets[2].deg1, g_presets[2].deg2);
                engine.getAudio().playSynth(SynthSoundType::Click, 0.35f);
            } else if (key == SDLK_4) {
                simState.currentPreset = 3;
                setPendulumRelease(*w, g_presets[3].deg1, g_presets[3].deg2);
                engine.getAudio().playSynth(SynthSoundType::Click, 0.35f);
            } else if (key == SDLK_C) {
                simState.chaosMode = !simState.chaosMode;
                if (simState.chaosMode) {
                    spawnTwinPendulum(*w);
                    engine.getAudio().playSynth(SynthSoundType::Laser, 0.5f);
                    KinematicBody* b2 = w->findKinematicBody(simState.bob2Id);
                    if (b2) engine.getParticleSystem().spawnInstantBurst(b2->getPosition(), EmitterPreset::MagicStars, 20);
                } else {
                    removeTwinPendulum(*w);
                    engine.getAudio().playSynth(SynthSoundType::Click, 0.4f);
                }
            } else if (key == SDLK_G) {
                simState.gravityIndex = (simState.gravityIndex + 1) % g_gravityModes.size();
                w->gravity.y = g_gravityModes[simState.gravityIndex].second;
                engine.getAudio().playSynth(SynthSoundType::Select, 0.35f);
                std::cout << "[Double Pendulum] Gravity set to: " << g_gravityModes[simState.gravityIndex].first << std::endl;
            } else if (key == SDLK_D) {
                simState.dampingActive = !simState.dampingActive;
                w->drag = simState.dampingActive ? 0.012f : 0.0f;
                engine.getAudio().playSynth(SynthSoundType::Select, 0.35f);
                std::cout << "[Double Pendulum] Damping " << (simState.dampingActive ? "ENABLED" : "DISABLED") << std::endl;
            } else if (key == SDLK_T) {
                simState.trailsEnabled = !simState.trailsEnabled;
                KinematicBody* b2 = w->findKinematicBody(simState.bob2Id);
                if (b2) {
                    b2->trailLifetime = simState.trailsEnabled ? 14.0f : 0.0f;
                    if (!simState.trailsEnabled) b2->trailHistory.clear();
                }
                KinematicBody* tb2 = w->findKinematicBody(simState.twinBob2Id);
                if (tb2) {
                    tb2->trailLifetime = simState.trailsEnabled ? 14.0f : 0.0f;
                    if (!simState.trailsEnabled) tb2->trailHistory.clear();
                }
            } else if (key == SDLK_H || key == SDLK_TAB) {
                simState.showHUD = !simState.showHUD;
            } else if (key == SDLK_EQUALS || key == SDLK_UP) {
                w->timeScale = std::min(2.5f, w->timeScale + 0.25f);
            } else if (key == SDLK_MINUS || key == SDLK_DOWN) {
                w->timeScale = std::max(0.25f, w->timeScale - 0.25f);
            }
        }
    };

    // 4. Custom Update Hook (Interactive Dragging & Real-Time Physics Telemetry)
    engine.onUpdate = [&engine](float dt) {
        World* w = engine.getWorld();
        if (!w) return;

        KinematicBody* b1 = w->findKinematicBody(simState.bob1Id);
        KinematicBody* b2 = w->findKinematicBody(simState.bob2Id);
        if (!b1 || !b2) return;

        // Apply mouse dragging constraint
        if (simState.isDragging && simState.grabbedBodyId != 0) {
            if (simState.grabbedBodyId == simState.bob2Id) {
                // Dragging the outer bobble: inner bobble stays completely in position!
                b1->setPosition(simState.lockedInnerPos);
                b1->setVelocity(0.0f, 0.0f);
                b1->isFixed = true;

                Vec2 diff = simState.dragMousePos - simState.lockedInnerPos;
                float dist = diff.length();
                float minDist = b1->x_rad + b2->x_rad + 4.0f;
                float maxDist = 550.0f;
                float clampedDist = std::clamp(dist, minDist, maxDist);
                Vec2 targetP2 = (dist > 0.001f) ? (simState.lockedInnerPos + (diff / dist) * clampedDist) : (simState.lockedInnerPos + Vec2{0.0f, clampedDist});
                b2->setPosition(targetP2);
                b2->setVelocity(0.0f, 0.0f);
                b2->trailHistory.clear();

                // Dynamically adjust outer rod rest length (height adjustable!)
                DistanceJoint* j2 = w->findDistanceJoint(simState.joint2Id);
                if (j2) {
                    j2->length = clampedDist;
                    simState.currentL2 = clampedDist;
                }

                // If chaos twin is active, update twin to match with 0.001 rad perturbation
                if (simState.chaosMode && simState.twinBob1Id != 0 && simState.twinBob2Id != 0) {
                    KinematicBody* tb1 = w->findKinematicBody(simState.twinBob1Id);
                    KinematicBody* tb2 = w->findKinematicBody(simState.twinBob2Id);
                    DistanceJoint* tj2 = w->findDistanceJoint(simState.twinJoint2Id);
                    if (tj2) tj2->length = clampedDist;
                    if (tb1 && tb2) {
                        tb1->setPosition(simState.lockedInnerPos);
                        tb1->setVelocity(0.0f, 0.0f);
                        tb1->isFixed = true;
                        float angle = std::atan2(diff.x, diff.y) + 0.001f;
                        tb2->setPosition(simState.lockedInnerPos + Vec2{clampedDist * std::sin(angle), clampedDist * std::cos(angle)});
                        tb2->setVelocity(0.0f, 0.0f);
                        tb2->trailHistory.clear();
                    }
                }
            } else if (simState.grabbedBodyId == simState.bob1Id) {
                // Dragging the inner bobble: inner rod length is dynamically height adjustable!
                Vec2 diff1 = simState.dragMousePos - g_config.anchorPos;
                float dist1 = diff1.length();
                float minDist1 = 30.0f;
                float maxDist1 = 550.0f;
                float clampedDist1 = std::clamp(dist1, minDist1, maxDist1);
                Vec2 newP1 = (dist1 > 0.001f) ? (g_config.anchorPos + (diff1 / dist1) * clampedDist1) : (g_config.anchorPos + Vec2{0.0f, clampedDist1});
                b1->setPosition(newP1);
                b1->setVelocity(0.0f, 0.0f);
                b1->isFixed = true;

                // Dynamically adjust inner rod rest length (height adjustable!)
                DistanceJoint* j1 = w->findDistanceJoint(simState.joint1Id);
                if (j1) {
                    j1->length = clampedDist1;
                    simState.currentL1 = clampedDist1;
                }

                // Outer bob rotates with inner bob to maintain relative angle and outer length
                float currentTheta1 = std::atan2(newP1.x - g_config.anchorPos.x, newP1.y - g_config.anchorPos.y);
                float newTheta2 = currentTheta1 + simState.lockedRelativeAngle;
                Vec2 newP2 = newP1 + Vec2{simState.currentL2 * std::sin(newTheta2), simState.currentL2 * std::cos(newTheta2)};
                b2->setPosition(newP2);
                b2->setVelocity(0.0f, 0.0f);
                b2->trailHistory.clear();

                if (simState.chaosMode && simState.twinBob1Id != 0 && simState.twinBob2Id != 0) {
                    KinematicBody* tb1 = w->findKinematicBody(simState.twinBob1Id);
                    KinematicBody* tb2 = w->findKinematicBody(simState.twinBob2Id);
                    DistanceJoint* tj1 = w->findDistanceJoint(simState.twinJoint1Id);
                    if (tj1) tj1->length = clampedDist1;
                    if (tb1 && tb2) {
                        tb1->setPosition(newP1);
                        tb1->setVelocity(0.0f, 0.0f);
                        tb1->isFixed = true;
                        float twinTheta2 = newTheta2 + 0.001f;
                        tb2->setPosition(newP1 + Vec2{simState.currentL2 * std::sin(twinTheta2), simState.currentL2 * std::cos(twinTheta2)});
                        tb2->setVelocity(0.0f, 0.0f);
                        tb2->trailHistory.clear();
                    }
                }
            }
        }

        // Calculate angles from downward vertical (0 deg = hanging straight down)
        Vec2 p1 = b1->getPosition();
        Vec2 p2 = b2->getPosition();
        Vec2 d1 = p1 - g_config.anchorPos;
        Vec2 d2 = p2 - p1;

        simState.theta1 = std::atan2(d1.x, d1.y) * RAD_TO_DEG;
        simState.theta2 = std::atan2(d2.x, d2.y) * RAD_TO_DEG;

        // Calculate angular velocities
        Vec2 v1 = b1->getVelocity();
        Vec2 v2 = b2->getVelocity();

        Vec2 t1 = Vec2{d1.y, -d1.x}.normalized();
        Vec2 t2 = Vec2{d2.y, -d2.x}.normalized();

        float len1 = (simState.currentL1 > 1.0f) ? simState.currentL1 : g_config.l1;
        float len2 = (simState.currentL2 > 1.0f) ? simState.currentL2 : g_config.l2;
        simState.omega1 = (v1.dot(t1) / len1) * RAD_TO_DEG;
        simState.omega2 = ((v2 - v1).dot(t2) / len2) * RAD_TO_DEG;

        // Calculate Mechanical Energies
        float gy = w->gravity.y;
        simState.kineticEnergy = 0.5f * (b1->mass * v1.lengthSquared() + b2->mass * v2.lengthSquared());
        simState.potentialEnergy = -(b1->mass * gy * (p1.y - g_config.anchorPos.y) +
                                     b2->mass * gy * (p2.y - g_config.anchorPos.y));
        simState.totalEnergy = simState.kineticEnergy + simState.potentialEnergy;

        // Calculate Chaos Divergence if twin is active
        if (simState.chaosMode && simState.twinBob2Id != 0) {
            KinematicBody* tb2 = w->findKinematicBody(simState.twinBob2Id);
            if (tb2) {
                simState.chaosDivergence = (b2->getPosition() - tb2->getPosition()).length();
            }
        }
    };

    // 5. Custom HUD & Visual Overlay Callback
    engine.onRender = [&engine](Renderer& renderer) {
        if (engine.isEditMode() || !engine.getWorld()) return;
        World* w = engine.getWorld();

        // 5a. Visual Pivot Mount & Bearings Decoration
        renderer.setDrawColor(Color(255, 205, 50, 240)); // Brass pivot center
        renderer.drawCircle(g_config.anchorPos, 8.0f, 36);
        renderer.setDrawColor(Color(45, 55, 75));
        renderer.fillCircle(g_config.anchorPos, 4.0f, 24);

        // 5b. Interactive Hover / Grab Rings
        if (simState.hoveredBodyId != 0 || simState.isDragging) {
            uint32_t activeId = simState.isDragging ? simState.grabbedBodyId : simState.hoveredBodyId;
            KinematicBody* target = w->findKinematicBody(activeId);
            if (target) {
                renderer.setDrawColor(Color(255, 255, 255, 190));
                renderer.drawRing(target->getPosition(), target->x_rad + 4.0f, target->x_rad + 7.0f, 36);
            }
        }

        if (!simState.showHUD) return;

        // 5c. HUD Diagnostics & Telemetry
        renderer.setDrawColor(Color(255, 255, 255, 230));
        renderer.drawDebugText("BOXER 2D - DOUBLE PENDULUM CHAOTIC SIMULATION", -620.0f, -340.0f, 1.05f);

        // State line
        std::ostringstream statusStr;
        statusStr << "Status: " << (engine.isPaused() ? "[PAUSED - Press Space]" : "RUNNING")
                  << " | Preset: [" << (simState.currentPreset + 1) << "] "
                  << g_presets[simState.currentPreset].name
                  << " | Speed: " << std::fixed << std::setprecision(2) << w->timeScale << "x";
        renderer.setDrawColor(engine.isPaused() ? Color(255, 205, 50, 240) : Color(140, 210, 255, 210));
        renderer.drawDebugText(statusStr.str(), -620.0f, -320.0f, 0.88f);

        // Angular telemetry & Rod lengths
        std::ostringstream angleStr;
        angleStr << "Theta 1: " << std::fixed << std::setprecision(1) << simState.theta1 << " deg ("
                 << std::setprecision(0) << simState.omega1 << " deg/s, L1: "
                 << std::setprecision(0) << simState.currentL1 << "px)"
                 << " | Theta 2: " << std::setprecision(1) << simState.theta2 << " deg ("
                 << std::setprecision(0) << simState.omega2 << " deg/s, L2: "
                 << std::setprecision(0) << simState.currentL2 << "px)";
        renderer.setDrawColor(Color(200, 220, 240, 200));
        renderer.drawDebugText(angleStr.str(), -620.0f, -302.0f, 0.82f);

        // Energy conservation telemetry
        float energyDriftPct = (std::abs(simState.initialEnergy) > 0.001f)
            ? (std::abs(simState.totalEnergy - simState.initialEnergy) / std::abs(simState.initialEnergy) * 100.0f)
            : 0.0f;

        std::ostringstream energyStr;
        energyStr << "Kinetic: " << std::fixed << std::setprecision(0) << simState.kineticEnergy
                  << " J | Potential: " << simState.potentialEnergy
                  << " J | Total E: " << simState.totalEnergy
                  << " J (Conserved: " << std::setprecision(2) << (100.0f - std::min(100.0f, energyDriftPct)) << "%)";
        renderer.setDrawColor(Color(100, 240, 160, 210));
        renderer.drawDebugText(energyStr.str(), -620.0f, -284.0f, 0.82f);

        // Chaos Twin Divergence telemetry
        std::ostringstream chaosStr;
        if (simState.chaosMode) {
            chaosStr << "Chaos Twin (Lyapunov): ACTIVE (offset 0.001 rad)"
                     << " | Tip Separation: " << std::fixed << std::setprecision(1)
                     << simState.chaosDivergence << " px";
            renderer.setDrawColor(Color(255, 90, 210, 230));
        } else {
            chaosStr << "Chaos Twin Mode: OFF [Press C to spawn twin with 0.001 rad offset]";
            renderer.setDrawColor(Color(160, 175, 195, 160));
        }
        renderer.drawDebugText(chaosStr.str(), -620.0f, -266.0f, 0.82f);

        // Environment line
        std::ostringstream envStr;
        envStr << "Gravity: " << g_gravityModes[simState.gravityIndex].first
               << " | Damping: " << (simState.dampingActive ? "AIR RESISTANCE (decaying)" : "NONE (perpetual)")
               << " | Trails: " << (simState.trailsEnabled ? "ON" : "OFF");
        renderer.setDrawColor(Color(170, 185, 205, 160));
        renderer.drawDebugText(envStr.str(), -620.0f, -248.0f, 0.78f);

        // Controls legend at bottom
        std::string controls = "[Drag Bobs] Position & Height (Inner fixed when pulling outer) | [Scroll] Rod Length | [L] Default Lengths | [Space] Pause | [R] Reset | [1-4] Presets | [C] Chaos | [G] Gravity";
        renderer.setDrawColor(Color(145, 160, 180, 160));
        renderer.drawDebugText(controls, -620.0f, 330.0f, 0.78f);
    };

    // 6. Reset Hook (Triggered by [R] in demo mode)
    engine.onReset = [&engine]() {
        if (engine.getWorld()) {
            setupDoublePendulumScene(*engine.getWorld());
        }
    };

    // 7. Run Main Engine Loop
    engine.run();
    return 0;
}
