#include <boxer.hpp>
#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <sstream>
#include <iomanip>

using namespace Boxer;

// Blueprint configuration for planets queued for launch
struct PlanetConfig {
    const char* name;
    float x, y;
    float vx, vy;
    float radius;
    float mass;
    Color color;
    Color outlineColor;
    float trailLifetime;
    bool hasRings;
};

// 5 Planets: Astra, Krypton, Ignis, Zephyr, Chronos
static const std::vector<PlanetConfig>& getPlanetConfigs() {
    static const std::vector<PlanetConfig> planets = {
        {"Astra",   -480.0f, -180.0f,  21.3f, -56.7f, 13.0f,  9500.0f, Color(70, 210, 225),  Color(150, 245, 255), 14.0f, false},
        {"Krypton",  500.0f,  200.0f, -26.0f,  65.0f, 14.5f, 10800.0f, Color(75, 220, 130),  Color(165, 255, 195), 16.0f, false},
        {"Ignis",   -520.0f, -220.0f,  29.5f, -69.7f, 13.5f,  9200.0f, Color(245, 110, 50),  Color(255, 180, 90),  18.0f, false},
        {"Zephyr",   540.0f,  240.0f, -32.2f,  72.3f, 15.5f, 11500.0f, Color(175, 95, 245),  Color(225, 185, 255), 20.0f, true},
        {"Chronos", -560.0f, -260.0f,  34.3f, -73.8f, 14.5f, 10200.0f, Color(240, 195, 75),  Color(255, 235, 145), 22.0f, false}
    };
    return planets;
}

// Planetary Simulation State
struct PlanetarySimulationState {
    uint32_t solId = 0;
    size_t nextPlanetIndex = 0;
    bool allPlanetsSpawned = false;
} simState;

// Spawns the next queued planet on demand into solar orbit
bool spawnNextPlanet(World& world, Engine* engine = nullptr) {
    const auto& configs = getPlanetConfigs();
    if (simState.nextPlanetIndex >= configs.size()) {
        simState.allPlanetsSpawned = true;
        return false;
    }

    const auto& p = configs[simState.nextPlanetIndex];
    auto planet = KinematicBody(p.x, p.y, p.radius)
        .withColor(p.color, p.outlineColor, 2.0f)
        .withPhysics(p.mass, 0.6f)
        .withGravity(p.mass)
        .withTrail(p.trailLifetime)
        .withVelocity(p.vx, p.vy);

    BodyAttachments attachments;
    attachments.withTrail(p.color.withAlpha(190));
    if (p.hasRings) {
        attachments.withRing(p.radius + 4.0f, p.radius + 8.5f, p.color.withAlpha(115))
                   .withRing(p.radius + 9.5f, p.radius + 13.0f, p.color.withAlpha(70));
    }
    world.addKinematicBody(planet, attachments);

    if (engine) {
        engine->getAudio().playSynth(SynthSoundType::Laser, 0.6f);
        engine->getParticleSystem().spawnInstantBurst(Vec2{p.x, p.y}, EmitterPreset::MagicStars, 15);
    }

    float orbitR = std::hypot(p.x, p.y);
    std::cout << "[Planets Simulation] Manually launched " << p.name
              << " (" << (p.x < 0.0f ? "Top-Left" : "Bottom-Right")
              << ", R=" << static_cast<int>(orbitR) << " px, Mass: "
              << static_cast<int>(p.mass) << ") into solar orbit!" << std::endl;

    simState.nextPlanetIndex++;
    if (simState.nextPlanetIndex >= configs.size()) {
        simState.allPlanetsSpawned = true;
    }

    return true;
}

// Setup the planetary model simulation scene
void setupPlanetsScene(World& world, Engine* engine = nullptr) {
    world.clear();

    // Reset launch queue state
    simState.nextPlanetIndex = 0;
    simState.allPlanetsSpawned = false;

    // 1. World Constants for Mutual Gravitational Simulation
    world.gravity = Vec2{0.0f, 0.0f};           // No downward gravity in space
    world.drag = 0.0f;                          // Zero atmospheric drag in space
    world.gravitationalConstant = 288.0f;       // Gravitational constant G
    world.bounds = Rect{-640.0f, -360.0f, 1280.0f, 720.0f};
    world.boundsEnabled = false;                // Open space
    world.boundsRestitution = 0.9f;
    world.floorFriction = 0.0f;
    world.subSteps = 32;                        // Symplectic substeps for high orbital precision
    world.timeScale = 1.0f;

    // 2. Reference Orbital Guide Rings (Render Objects)
    float targetRadii[] = {100.0f, 160.0f, 220.0f, 280.0f, 340.0f};
    for (float r : targetRadii) {
        world.addRenderCircle(Vec2{0.0f, 0.0f}, r, Color(70, 95, 130, 22), false);
    }

    // 3. Central Star (Sol) - Primary Gravitational Anchor with Radiant Corona Glows
    KinematicBody* solPtr = world.addKinematicBody(
        KinematicBody(0.0f, 0.0f, 20.0f)
            .withColor(Color(255, 205, 45), Color(255, 245, 180, 230), 2.0f)
            .withPhysics(20000.0f, 0.5f)
            .withGravity(20000.0f)
            .fixed(),
        BodyAttachments()
            .withGlow(23.0f, 33.0f, Color(255, 180, 20, 35), 2.5f)
            .withGlow(33.0f, 44.0f, Color(255, 220, 50, 20), 2.5f)
    );
    simState.solId = solPtr->id;

    // 5. Simulation-Specific Celestial Collision Handler (Star Ingestion & Planetary Shatter)
    world.onKinematicCollision = [&world, solId = solPtr->id, engine](const CollisionPair& pair) -> bool {
        KinematicBody* bA = pair.bodyA;
        KinematicBody* bB = pair.bodyB;
        if (!bA || !bB) return false;

        // 5a. Star Ingestion (Sol swallows colliding bodies and gains their mass)
        if (bA->id == solId || bB->id == solId) {
            KinematicBody* star = (bA->id == solId) ? bA : bB;
            KinematicBody* victim = (bA->id == solId) ? bB : bA;

            float victimMass = victim->mass;
            float victimGravity = (victim->gravity > 0.0f) ? victim->gravity : victimMass;

            star->mass += victimMass;
            star->gravity += victimGravity;
            star->x_rad = star->y_rad = std::min(65.0f, std::cbrt(star->x_rad * star->x_rad * star->x_rad + victim->x_rad * victim->x_rad * victim->x_rad));

            // Dynamically expand Sol's corona glow rings to match its increased radius
            for (auto& obj : world.getRenderObjects()) {
                if (obj.targetBodyId == solId && obj.type == RenderObjectType::Glow) {
                    float thickness = obj.outerRadius - obj.innerRadius;
                    if (obj.innerRadius < 30.0f) {
                        obj.innerRadius = star->x_rad + 3.0f;
                        obj.outerRadius = obj.innerRadius + thickness;
                    } else {
                        obj.innerRadius = star->x_rad + 13.0f;
                        obj.outerRadius = obj.innerRadius + thickness;
                    }
                }
            }

            std::cout << "[Planets Simulation] Sol swallowed body (ID: " << victim->id
                      << ", Mass: " << static_cast<int>(victimMass)
                      << ")! New Sol Mass: " << static_cast<int>(star->mass)
                      << ", Radius: " << std::fixed << std::setprecision(1) << star->x_rad << std::endl;

            world.addShockwave(victim->getPosition(), star->x_rad + 25.0f, Color(255, 215, 65, 240), 0.75f, 3.5f);
            if (engine) {
                engine->getAudio().playSpatialSynth(SynthSoundType::Coin, victim->getPosition(), 0.75f);
                engine->getParticleSystem().spawnInstantBurst(victim->getPosition(), EmitterPreset::MagicStars, 25);
            }
            world.removeBody(victim->id);
            return true;
        }

        // 5b. Planetary Shatter (Colliding non-star bodies shatter into fragments)
        // Bodies below the mass threshold do not shatter further to avoid infinite fragment cascades
        const float minShatterMass = 2000.0f;
        if (bA->mass < minShatterMass || bB->mass < minShatterMass) {
            return false; // Handled by physics engine with normal physical bounce
        }

        float totalMass = bA->mass + bB->mass;
        float totalGravity = bA->gravity + bB->gravity;
        Vec2 pA = bA->getPosition();
        Vec2 pB = bB->getPosition();
        Vec2 vA = bA->getVelocity();
        Vec2 vB = bB->getVelocity();
        Vec2 centerPos = (pA * bA->mass + pB * bB->mass) / totalMass;
        Vec2 centerVel = (vA * bA->mass + vB * bB->mass) / totalMass;

        Color blendColor(
            static_cast<uint8_t>((bA->color.r + bB->color.r) / 2),
            static_cast<uint8_t>((bA->color.g + bB->color.g) / 2),
            static_cast<uint8_t>((bA->color.b + bB->color.b) / 2),
            255
        );

        world.addShockwave(centerPos, std::max(bA->x_rad, bB->x_rad) * 4.0f + 25.0f, blendColor, 0.85f, 3.0f);
        if (engine) {
            engine->getAudio().playSpatialSynth(SynthSoundType::Explosion, centerPos, 0.85f);
            engine->getParticleSystem().spawnInstantBurst(centerPos, EmitterPreset::Sparks, 35);
        }

        int numFrags = (totalMass < 0.4f) ? 2 : 3;
        std::vector<float> weights(numFrags);
        float sumW = 0.0f;
        for (int k = 0; k < numFrags; ++k) {
            weights[k] = 1.0f + 0.3f * std::sin(static_cast<float>(k * 2.3f + totalMass));
            sumW += weights[k];
        }
        for (int k = 0; k < numFrags; ++k) weights[k] /= sumW;

        float relSpeed = (vA - vB).length();
        float blastSpeedBase = std::clamp(relSpeed * 0.45f + 25.0f, 20.0f, 85.0f);
        float baseAngle = std::atan2(pB.y - pA.y, pB.x - pA.x) + 1.5707963f;

        std::vector<Vec2> rawImpulses(numFrags);
        Vec2 netImpulse{0.0f, 0.0f};
        for (int k = 0; k < numFrags; ++k) {
            float fragMass = totalMass * weights[k];
            float angle = baseAngle + (2.0f * 3.14159265358979323846f * k / static_cast<float>(numFrags));
            Vec2 blastDir{std::cos(angle), std::sin(angle)};
            float fragSpeed = blastSpeedBase * (0.85f + 0.3f * weights[k]);
            rawImpulses[k] = blastDir * (fragMass * fragSpeed);
            netImpulse += rawImpulses[k];
        }
        Vec2 impulseCorrection = netImpulse / static_cast<float>(numFrags);
        float combinedRadiusArea = std::sqrt(bA->x_rad * bA->x_rad + bB->x_rad * bB->x_rad);

        uint32_t deadA = bA->id;
        uint32_t deadB = bB->id;
        world.removeBody(deadA);
        world.removeBody(deadB);

        for (int k = 0; k < numFrags; ++k) {
            float fragMass = totalMass * weights[k];
            float fragGravity = totalGravity * weights[k];
            Vec2 fragBlastVel = (rawImpulses[k] - impulseCorrection) / fragMass;
            Vec2 fragFinalVel = centerVel + fragBlastVel;
            float fragRad = std::max(1.8f, combinedRadiusArea * std::sqrt(weights[k]));
            Vec2 offsetDir = fragBlastVel.lengthSquared() > 0.001f ? fragBlastVel.normalized() : Vec2{std::cos(k * 1.5f), std::sin(k * 1.5f)};
            Vec2 fragPos = centerPos + offsetDir * (fragRad + 4.0f);

            uint8_t r = static_cast<uint8_t>(std::clamp(static_cast<int>(blendColor.r) + ((k % 2 == 0) ? 25 : -25), 0, 255));
            uint8_t g = static_cast<uint8_t>(std::clamp(static_cast<int>(blendColor.g) + ((k % 3 == 0) ? 25 : -25), 0, 255));
            uint8_t b = static_cast<uint8_t>(std::clamp(static_cast<int>(blendColor.b) + ((k % 2 != 0) ? 25 : -25), 0, 255));
            Color fragCol(r, g, b, 255);

            world.addKinematicBody(
                KinematicBody(fragPos.x, fragPos.y, fragRad)
                    .withColor(fragCol, Color::White().withAlpha(160), 1.0f)
                    .withPhysics(fragMass, 0.5f)
                    .withGravity(fragGravity)
                    .withTrail(11.0f)
                    .withVelocity(fragFinalVel),
                fragCol.withAlpha(160)
            );
        }

        return true;
    };
}

int main(int argc, char* argv[]) {
    // 1. Initialize Boxer Engine Library
    Engine engine;
    if (!engine.init(argc, argv, "Boxer 2D - N-Body Planetary Simulation", 1280, 720, "planets.json")) {
        std::cerr << "Failed to initialize Boxer Engine!" << std::endl;
        return 1;
    }

    // 2. Create the World and populate celestial bodies & render objects
    World world;
    setupPlanetsScene(world, &engine);

    // 3. Set the context
    engine.world = world;

    // 4. Custom Event Handler (Manual Launch available via Key [P], [L], or [Return])
    engine.onEvent = [&engine](const SDL_Event& event) {
        if (event.type == SDL_EVENT_KEY_DOWN) {
            if (event.key.key == SDLK_P || event.key.key == SDLK_L || event.key.key == SDLK_RETURN) {
                if (engine.getWorld() && !simState.allPlanetsSpawned) {
                    spawnNextPlanet(*engine.getWorld(), &engine);
                }
            }
        }
    };

    // 5. Custom HUD Render Callback
    engine.onRender = [&engine](Renderer& renderer) {
        if (engine.isEditMode() || !engine.getWorld()) return;

        World* world = engine.getWorld();
        auto& bodies = world->getKinematicBodies();
        const auto& planets = getPlanetConfigs();

        KinematicBody* sol = nullptr;
        for (const auto& b : bodies) {
            if (b->id == simState.solId) {
                sol = b.get();
                break;
            }
        }

        // Title banner
        renderer.setDrawColor(Color(255, 255, 255, 220));
        renderer.drawDebugText("BOXER 2D - N-BODY PLANETARY SIMULATION", -620.0f, -340.0f, 1.05f);

        // Status HUD
        std::ostringstream hudStr;
        hudStr << "Status: " << (engine.isPaused() ? "[PAUSED - Press Space]" : "RUNNING")
               << " | Active Bodies: " << bodies.size()
               << " | Sol Mass: " << std::fixed << std::setprecision(0) << (sol ? sol->mass : 20000.0f)
               << " | Sol Ingestion & Shatter: ACTIVE";

        if (engine.isPaused()) {
            renderer.setDrawColor(Color(255, 205, 50, 240));
        } else {
            renderer.setDrawColor(Color(140, 190, 240, 190));
        }
        renderer.drawDebugText(hudStr.str(), -620.0f, -320.0f, 0.88f);

        // Spawning Status Line (Manual Launch Queue)
        std::ostringstream spawnStr;
        if (!simState.allPlanetsSpawned && simState.nextPlanetIndex < planets.size()) {
            const auto& nextP = planets[simState.nextPlanetIndex];
            spawnStr << "Ready to Launch: " << nextP.name << " ("
                     << (nextP.x < 0.0f ? "Top-Left" : "Bottom-Right") << " Inbound, Mass: "
                     << std::fixed << std::setprecision(0) << nextP.mass << ")"
                     << " [" << (simState.nextPlanetIndex + 1) << "/" << planets.size() << "]"
                     << " | Press [P] or [Enter] to launch";
            renderer.setDrawColor(Color(245, 210, 80, 210));
        } else {
            spawnStr << "All " << planets.size()
                     << " Planetary Worlds In Orbit! All bodies exerting mutual N-body gravity.";
            renderer.setDrawColor(Color(90, 230, 140, 210));
        }
        renderer.drawDebugText(spawnStr.str(), -620.0f, -302.0f, 0.82f);

        // Controls help
        std::string keyHelp = engine.isDemoMode()
            ? "[Demo Mode] [Space] Pause/Play | [R] Reset | [P] / [Enter] Launch Next"
            : "[P] / [Enter] Launch Next Planet";
        renderer.setDrawColor(Color(160, 175, 195, 150));
        renderer.drawDebugText(keyHelp, -620.0f, -284.0f, 0.78f);
    };

    // 6. Reset Hook (resets scene when [R] is pressed in demo mode)
    engine.onReset = [&engine]() {
        if (engine.getWorld()) {
            setupPlanetsScene(*engine.getWorld(), &engine);
        }
    };

    // 7. Run engine loop
    engine.run();
    return 0;
}
