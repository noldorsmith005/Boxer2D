#include "particle_system.hpp"
#include "../renderer/renderer.hpp"
#include "../physics/physics_engine.hpp"
#include <cmath>
#include <random>
#include <algorithm>

namespace Boxer {

static thread_local std::mt19937 s_rng(1337);

static float randFloat(float minVal, float maxVal) {
    std::uniform_real_distribution<float> dist(minVal, maxVal);
    return dist(s_rng);
}

void ParticleEmitter::applyPreset(EmitterPreset p) {
    preset = p;
    switch (p) {
        case EmitterPreset::Explosion:
            continuous = false;
            burstCount = 40;
            spreadAngle = 360.0f;
            minSpeed = 120.0f;
            maxSpeed = 280.0f;
            minLifetime = 0.4f;
            maxLifetime = 0.9f;
            startSize = 6.0f;
            endSize = 1.0f;
            startColor = Color(255, 210, 60);
            endColor = Color(220, 40, 10, 0);
            gravity = Vec2{0.0f, 100.0f};
            break;

        case EmitterPreset::Sparks:
            continuous = true;
            spawnRate = 45.0f;
            burstCount = 20;
            spreadAngle = 45.0f;
            minSpeed = 140.0f;
            maxSpeed = 280.0f;
            minLifetime = 0.25f;
            maxLifetime = 0.6f;
            startSize = 3.5f;
            endSize = 0.5f;
            startColor = Color(255, 240, 120);
            endColor = Color(255, 100, 20, 0);
            gravity = Vec2{0.0f, 250.0f};
            break;

        case EmitterPreset::Smoke:
            continuous = true;
            spawnRate = 20.0f;
            burstCount = 15;
            spreadAngle = 30.0f;
            direction = Vec2{0.0f, -1.0f};
            minSpeed = 25.0f;
            maxSpeed = 60.0f;
            minLifetime = 1.0f;
            maxLifetime = 2.0f;
            startSize = 4.0f;
            endSize = 18.0f;
            startColor = Color(160, 170, 185, 140);
            endColor = Color(90, 100, 115, 0);
            gravity = Vec2{0.0f, -15.0f}; // Buoyant upward drift
            break;

        case EmitterPreset::Fire:
            continuous = true;
            spawnRate = 60.0f;
            burstCount = 25;
            spreadAngle = 25.0f;
            direction = Vec2{0.0f, -1.0f};
            minSpeed = 60.0f;
            maxSpeed = 150.0f;
            minLifetime = 0.35f;
            maxLifetime = 0.75f;
            startSize = 7.0f;
            endSize = 1.5f;
            startColor = Color(255, 220, 70, 230);
            endColor = Color(220, 45, 10, 0);
            gravity = Vec2{0.0f, -40.0f};
            break;

        case EmitterPreset::MagicStars:
            continuous = true;
            spawnRate = 25.0f;
            burstCount = 20;
            spreadAngle = 360.0f;
            minSpeed = 30.0f;
            maxSpeed = 80.0f;
            minLifetime = 0.6f;
            maxLifetime = 1.4f;
            startSize = 5.0f;
            endSize = 1.0f;
            startColor = Color(80, 220, 255, 240);
            endColor = Color(220, 80, 255, 0);
            gravity = Vec2{0.0f, 0.0f};
            break;

        case EmitterPreset::Custom:
            break;
    }
}

void ParticleSystem::spawnParticle(const ParticleEmitter& emitter, const Vec2& origin) {
    Particle p;
    p.pos = origin;

    // Angle calculation from direction and spreadAngle
    float baseAngle = std::atan2(emitter.direction.y, emitter.direction.x);
    float spreadRad = (emitter.spreadAngle * 0.5f) * (3.14159265f / 180.0f);
    float angle = baseAngle + randFloat(-spreadRad, spreadRad);

    float speed = randFloat(emitter.minSpeed, emitter.maxSpeed);
    p.vel = Vec2{std::cos(angle) * speed, std::sin(angle) * speed};

    p.life = randFloat(emitter.minLifetime, emitter.maxLifetime);
    p.maxLife = p.life;
    p.startSize = emitter.startSize;
    p.endSize = emitter.endSize;
    p.size = p.startSize;
    p.startColor = emitter.startColor;
    p.endColor = emitter.endColor;
    p.color = p.startColor;
    p.rotation = randFloat(0.0f, 360.0f);
    p.rotSpeed = randFloat(-180.0f, 180.0f);
    p.isSpark = (emitter.preset == EmitterPreset::Sparks);

    m_particles.push_back(p);
}

ParticleEmitter* ParticleSystem::addEmitter(const ParticleEmitter& emitter) {
    ParticleEmitter copy = emitter;
    copy.id = m_nextId++;
    m_emitters.push_back(copy);
    return &m_emitters.back();
}

void ParticleSystem::removeEmitter(uint32_t id) {
    m_emitters.erase(
        std::remove_if(m_emitters.begin(), m_emitters.end(), [id](const ParticleEmitter& e) {
            return e.id == id;
        }),
        m_emitters.end()
    );
}

ParticleEmitter* ParticleSystem::findEmitter(uint32_t id) {
    for (auto& e : m_emitters) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

void ParticleSystem::clear() {
    m_emitters.clear();
    m_particles.clear();
}

void ParticleSystem::triggerBurst(uint32_t emitterId) {
    ParticleEmitter* e = findEmitter(emitterId);
    if (!e) return;

    for (int i = 0; i < e->burstCount; ++i) {
        spawnParticle(*e, e->position);
    }
}

void ParticleSystem::spawnInstantBurst(const Vec2& pos, EmitterPreset preset, int count) {
    ParticleEmitter temp;
    temp.position = pos;
    temp.applyPreset(preset);
    temp.burstCount = count;
    for (int i = 0; i < count; ++i) {
        spawnParticle(temp, pos);
    }
}

void ParticleSystem::update(float dt, const World* world) {
    // 1. Update Emitters and spawn particles
    for (auto& emitter : m_emitters) {
        if (!emitter.active) continue;

        Vec2 spawnPos = emitter.position;
        if (emitter.targetBodyId > 0 && world) {
            Body* b = world->findBody(emitter.targetBodyId);
            if (b) {
                spawnPos = b->getPosition();
            }
        }

        if (emitter.continuous && emitter.spawnRate > 0.0f) {
            emitter.spawnTimer += dt;
            float interval = 1.0f / emitter.spawnRate;
            while (emitter.spawnTimer >= interval) {
                emitter.spawnTimer -= interval;
                spawnParticle(emitter, spawnPos);
            }
        }
    }

    // 2. Update active particles
    size_t activeCount = 0;
    for (size_t i = 0; i < m_particles.size(); ++i) {
        auto& p = m_particles[i];
        p.life -= dt;
        if (p.life <= 0.0f) continue;

        float progress = std::clamp(1.0f - (p.life / p.maxLife), 0.0f, 1.0f);

        // Apply gravity and velocity
        p.vel += Vec2{0.0f, 100.0f} * dt;
        p.pos += p.vel * dt;
        p.rotation += p.rotSpeed * dt;

        // Interpolate size and color
        p.size = p.startSize + (p.endSize - p.startSize) * progress;
        p.color = p.startColor.lerp(p.endColor, progress);

        m_particles[activeCount++] = p;
    }
    m_particles.resize(activeCount);
}

void ParticleSystem::render(Renderer& renderer) const {
    for (const auto& p : m_particles) {
        renderer.setDrawColor(p.color);

        if (p.isSpark) {
            Vec2 tail = p.pos - p.vel * 0.02f;
            renderer.drawLine(p.pos, tail);
        } else {
            float r = std::max(0.5f, p.size);
            renderer.fillCircle(p.pos, r);
        }
    }
}

} // namespace Boxer
