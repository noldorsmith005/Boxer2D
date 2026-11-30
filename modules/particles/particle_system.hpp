#pragma once

#include "../math/vec2.hpp"
#include "../math/color.hpp"
#include "../math/rect.hpp"
#include <vector>
#include <cstdint>
#include <string>

namespace Boxer {

class Renderer;
class World;

enum class EmitterPreset {
    Custom,
    Explosion,   // 360-degree high velocity burst
    Sparks,      // Directed spark streaks
    Smoke,       // Slowly drifting expanding translucent puffs
    Fire,        // Vertical flame plume with thermal dispersion
    MagicStars   // Twinkling, rotating colorful stars
};

struct Particle {
    Vec2 pos = {0.0f, 0.0f};
    Vec2 vel = {0.0f, 0.0f};
    Color color = Color::White();
    Color startColor = Color::White();
    Color endColor = Color::Transparent();
    float size = 4.0f;
    float startSize = 4.0f;
    float endSize = 0.0f;
    float life = 1.0f;
    float maxLife = 1.0f;
    float rotation = 0.0f;
    float rotSpeed = 0.0f;
    bool isSpark = false;
};

struct ParticleEmitter {
    uint32_t id = 0;
    uint32_t targetBodyId = 0; // 0 = static world space, > 0 = anchored to body
    Vec2 position = {0.0f, 0.0f};
    Vec2 direction = {0.0f, -1.0f};
    float spreadAngle = 45.0f; // Cone spread in degrees
    EmitterPreset preset = EmitterPreset::Sparks;

    bool continuous = true;
    bool active = true;
    float spawnRate = 40.0f;   // Particles per second
    float spawnTimer = 0.0f;
    int burstCount = 25;

    float minSpeed = 60.0f;
    float maxSpeed = 160.0f;
    float minLifetime = 0.4f;
    float maxLifetime = 0.9f;
    float startSize = 4.0f;
    float endSize = 1.0f;
    Color startColor = Color(255, 200, 50);
    Color endColor = Color(255, 50, 20, 0);
    Vec2 gravity = {0.0f, 150.0f};

    void applyPreset(EmitterPreset p);
    [[nodiscard]] Rect getBoundingBox() const {
        return Rect{position.x - 14.0f, position.y - 14.0f, 28.0f, 28.0f};
    }
};

class ParticleSystem {
public:
    ParticleSystem() = default;

    void update(float dt, const World* world = nullptr);
    void render(Renderer& renderer) const;

    ParticleEmitter* addEmitter(const ParticleEmitter& emitter);
    void removeEmitter(uint32_t id);
    ParticleEmitter* findEmitter(uint32_t id);
    void clear();

    void triggerBurst(uint32_t emitterId);
    void spawnInstantBurst(const Vec2& pos, EmitterPreset preset, int count = 25);

    [[nodiscard]] const std::vector<ParticleEmitter>& getEmitters() const { return m_emitters; }
    [[nodiscard]] std::vector<ParticleEmitter>& getEmitters() { return m_emitters; }
    [[nodiscard]] size_t getActiveParticleCount() const { return m_particles.size(); }

private:
    void spawnParticle(const ParticleEmitter& emitter, const Vec2& origin);

    std::vector<ParticleEmitter> m_emitters;
    std::vector<Particle> m_particles;
    uint32_t m_nextId = 1;
};

} // namespace Boxer
