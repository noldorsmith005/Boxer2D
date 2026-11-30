#include "script.hpp"
#include "../physics/physics_engine.hpp"
#include <cmath>
#include <iostream>

namespace Boxer {

std::unordered_map<std::string, ScriptFactory>& ScriptRegistry::getRegistry() {
    static std::unordered_map<std::string, ScriptFactory> registry;
    return registry;
}

void ScriptRegistry::registerScript(const std::string& name, ScriptFactory factory) {
    getRegistry()[name] = std::move(factory);
}

std::unique_ptr<Script> ScriptRegistry::create(const std::string& name) {
    auto& reg = getRegistry();
    auto it = reg.find(name);
    if (it != reg.end() && it->second) {
        return it->second();
    }
    return nullptr;
}

std::vector<std::string> ScriptRegistry::getRegisteredNames() {
    initBuiltinScripts();
    std::vector<std::string> names;
    for (const auto& pair : getRegistry()) {
        names.push_back(pair.first);
    }
    std::sort(names.begin(), names.end());
    return names;
}

// =============================================================================
// Built-in Scripts
// =============================================================================

class RotatorScript : public Script {
public:
    float speed = 90.0f; // degrees per second

    void onUpdate(Body* body, World* world, float dt) override {
        if (!body) return;
        body->rotation += speed * dt;
        if (body->rotation >= 360.0f) body->rotation -= 360.0f;
        if (body->rotation < 0.0f) body->rotation += 360.0f;
    }

    [[nodiscard]] const char* getName() const override { return "Rotator"; }
};

class OscillatorScript : public Script {
public:
    float amplitude = 120.0f;
    float frequency = 1.5f;
    float timeAccum = 0.0f;
    float startX = 0.0f;
    float startY = 0.0f;
    bool initialized = false;

    void onStart(Body* body, World* world) override {
        if (!body) return;
        startX = body->x_pos;
        startY = body->y_pos;
        initialized = true;
    }

    void onUpdate(Body* body, World* world, float dt) override {
        if (!body) return;
        if (!initialized) onStart(body, world);
        timeAccum += dt;
        body->x_pos = startX + std::sin(timeAccum * frequency) * amplitude;
    }

    [[nodiscard]] const char* getName() const override { return "Oscillator"; }
};

class PlayerControllerScript : public Script {
public:
    float moveSpeed = 350.0f;
    float jumpForce = 450.0f;
    bool canJump = false;

    void onCollision(Body* body, Body* other, const Vec2& normal, float penetration) override {
        // If colliding with a surface below, enable jump
        if (normal.y < -0.5f) {
            canJump = true;
        }
    }

    void onUpdate(Body* body, World* world, float dt) override {
        if (!body || body->type != BodyType::Kinematic) return;
        auto* kb = static_cast<KinematicBody*>(body);

        const bool* keys = SDL_GetKeyboardState(nullptr);
        if (!keys) return;

        // Horizontal movement
        float moveX = 0.0f;
        if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT]) moveX -= 1.0f;
        if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) moveX += 1.0f;

        if (moveX != 0.0f) {
            kb->x_vel = moveX * moveSpeed;
        }

        // Jump
        if ((keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_SPACE]) && canJump) {
            kb->y_vel = -jumpForce;
            canJump = false;
        }
    }

    [[nodiscard]] const char* getName() const override { return "PlayerController"; }
};

class BouncerScript : public Script {
public:
    float bounceBoost = 1.15f;

    void onCollision(Body* body, Body* other, const Vec2& normal, float penetration) override {
        if (!body || body->type != BodyType::Kinematic) return;
        auto* kb = static_cast<KinematicBody*>(body);
        kb->x_vel *= bounceBoost;
        kb->y_vel *= bounceBoost;
    }

    [[nodiscard]] const char* getName() const override { return "Bouncer"; }
};

class PulsingGlowScript : public Script {
public:
    float pulseSpeed = 3.0f;
    float timeAccum = 0.0f;
    Color baseColor = Color::White();
    bool initialized = false;

    void onStart(Body* body, World* world) override {
        if (!body) return;
        baseColor = body->color;
        initialized = true;
    }

    void onUpdate(Body* body, World* world, float dt) override {
        if (!body) return;
        if (!initialized) onStart(body, world);
        timeAccum += dt;
        float s = 0.65f + 0.35f * std::sin(timeAccum * pulseSpeed);
        body->color = Color(
            static_cast<uint8_t>(baseColor.r * s),
            static_cast<uint8_t>(baseColor.g * s),
            static_cast<uint8_t>(baseColor.b * s),
            baseColor.a
        );
    }

    [[nodiscard]] const char* getName() const override { return "PulsingGlow"; }
};

void ScriptRegistry::initBuiltinScripts() {
    static bool initialized = false;
    if (initialized) return;
    initialized = true;

    registerScript("Rotator", []() { return std::make_unique<RotatorScript>(); });
    registerScript("Oscillator", []() { return std::make_unique<OscillatorScript>(); });
    registerScript("PlayerController", []() { return std::make_unique<PlayerControllerScript>(); });
    registerScript("Bouncer", []() { return std::make_unique<BouncerScript>(); });
    registerScript("PulsingGlow", []() { return std::make_unique<PulsingGlowScript>(); });
}

} // namespace Boxer
