#include <boxer.hpp>
#include <iostream>
#include <vector>
#include <deque>
#include <array>
#include <string>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <random>
#include <fstream>
#include <memory>
#include <cstdint>

using namespace Boxer;

// =============================================================================
// GEOMETRY DASH CONSTANTS & CALIBRATED JUMP PHYSICS
// =============================================================================

static constexpr int WINDOW_WIDTH = 1280;
static constexpr int WINDOW_HEIGHT = 720;

static constexpr float GRID_SIZE = 50.0f;
static constexpr float GROUND_Y = 560.0f;
static constexpr float PLAYER_SIZE = 40.0f;

// Calibrated physics designed so the block comfortably and cleanly clears 3 triangles:
// - Air time = 2 * (840 / 2500) = 0.672 s
// - Max jump height = 840^2 / (2 * 2500) = 141.1 px (~2.8 blocks; clears 2-block height easily)
// - Flat ground jump distance = 420 * 0.672 = 282.2 px (effortlessly clears 3 spikes spanning ~124px)
// - Rotation rate = 535.7 deg/s (exactly 360 degrees per flat ground jump)
static constexpr float BASE_SPEED = 420.0f;
static constexpr float CUBE_GRAVITY = 2500.0f;
static constexpr float CUBE_JUMP_FORCE = -840.0f;
static constexpr float CUBE_ROT_SPEED = 535.7f;

enum class GameState : uint8_t {
    Playing,
    Paused,
    GameOver,
    LevelComplete
};

// =============================================================================
// PROCEDURAL AUDIO GENERATOR (STEREO MADNESS LOOP)
// =============================================================================

#pragma pack(push, 1)
struct WAVHeader {
    char riff[4] = {'R', 'I', 'F', 'F'};
    uint32_t fileSize = 0;
    char wave[4] = {'W', 'A', 'V', 'E'};
    char fmt[4] = {'f', 'm', 't', ' '};
    uint32_t fmtLen = 16;
    uint16_t formatTag = 1; // PCM
    uint16_t channels = 2;  // Stereo
    uint32_t sampleRate = 48000;
    uint32_t byteRate = 48000 * 2 * 2;
    uint16_t blockAlign = 4;
    uint16_t bitsPerSample = 16;
    char data[4] = {'d', 'a', 't', 'a'};
    uint32_t dataSize = 0;
};
#pragma pack(pop)

static void generateTrackWAV(const std::string& filepath) {
    std::ifstream check(filepath, std::ios::binary);
    if (check.good()) {
        check.close();
        return; // File already generated
    }

    std::cout << "[GeoDash Audio] Synthesizing music track -> " << filepath << "..." << std::endl;

    constexpr int sampleRate = 48000;
    float bpm = 130.0f;
    float beatSec = 60.0f / bpm;
    constexpr int totalBeats = 64;
    float totalSec = totalBeats * beatSec;
    size_t totalFrames = static_cast<size_t>(totalSec * sampleRate);

    std::vector<float> leftBuffer(totalFrames, 0.0f);
    std::vector<float> rightBuffer(totalFrames, 0.0f);

    constexpr float pi2 = 6.283185307179586f;
    float baseNotes[4] = {220.00f, 174.61f, 130.81f, 196.00f};

    std::mt19937 rng(1337);
    std::uniform_real_distribution<float> noiseDist(-1.0f, 1.0f);

    // 1. Kick Drum
    for (int beat = 0; beat < totalBeats; ++beat) {
        float startTime = beat * beatSec;
        size_t startFrame = static_cast<size_t>(startTime * sampleRate);
        float kickDuration = 0.22f;
        size_t kickFrames = static_cast<size_t>(kickDuration * sampleRate);

        for (size_t i = 0; i < kickFrames && (startFrame + i) < totalFrames; ++i) {
            float t = static_cast<float>(i) / sampleRate;
            float p = t / kickDuration;
            float freq = 160.0f * std::exp(-t * 24.0f) + 45.0f;
            float env = std::pow(1.0f - p, 2.5f);
            float sample = std::sin(t * freq * pi2) * env * 0.95f;
            if (t < 0.005f) {
                sample += noiseDist(rng) * 0.25f * (1.0f - t / 0.005f);
            }
            leftBuffer[startFrame + i] += sample;
            rightBuffer[startFrame + i] += sample;
        }
    }

    // 2. Snare
    for (int beat = 0; beat < totalBeats; ++beat) {
        if ((beat % 4 == 1) || (beat % 4 == 3)) {
            float startTime = beat * beatSec;
            size_t startFrame = static_cast<size_t>(startTime * sampleRate);
            float snareDuration = 0.24f;
            size_t snareFrames = static_cast<size_t>(snareDuration * sampleRate);

            float snareFilter = 0.0f;
            for (size_t i = 0; i < snareFrames && (startFrame + i) < totalFrames; ++i) {
                float t = static_cast<float>(i) / sampleRate;
                float env = std::exp(-t * 18.0f);
                float noise = noiseDist(rng);
                snareFilter += (noise - snareFilter) * 0.45f;
                float tone = std::sin(t * 190.0f * pi2) * std::exp(-t * 30.0f) * 0.4f;
                float sample = (snareFilter * 0.65f + tone) * env * 0.70f;
                leftBuffer[startFrame + i] += sample;
                rightBuffer[startFrame + i] += sample;
            }
        }
    }

    // 3. Hi-Hats
    for (int step = 0; step < totalBeats * 4; ++step) {
        float startTime = step * (beatSec * 0.25f);
        size_t startFrame = static_cast<size_t>(startTime * sampleRate);
        bool isOpen = (step % 4 == 2);
        float hatDuration = isOpen ? 0.08f : 0.035f;
        size_t hatFrames = static_cast<size_t>(hatDuration * sampleRate);
        float volume = isOpen ? 0.35f : (step % 2 == 0 ? 0.22f : 0.15f);

        float hatFilter = 0.0f;
        for (size_t i = 0; i < hatFrames && (startFrame + i) < totalFrames; ++i) {
            float t = static_cast<float>(i) / sampleRate;
            float env = std::exp(-t * (isOpen ? 45.0f : 120.0f));
            float noise = noiseDist(rng);
            hatFilter = noise - hatFilter * 0.7f;
            float sample = hatFilter * env * volume;
            leftBuffer[startFrame + i] += sample * 0.85f;
            rightBuffer[startFrame + i] += sample * 1.15f;
        }
    }

    // 4. Synth Bass
    for (int step = 0; step < totalBeats * 4; ++step) {
        int bar = (step / 16) % 4;
        float baseFreq = baseNotes[bar];
        int subStep = step % 16;
        if (subStep == 0 || subStep == 2 || subStep == 3 || subStep == 6 ||
            subStep == 8 || subStep == 10 || subStep == 11 || subStep == 14) {
            float pitchMult = (subStep == 3 || subStep == 11) ? 2.0f : 1.0f;
            if (subStep == 14) pitchMult = 1.5f;
            float freq = baseFreq * pitchMult * 0.5f;

            float startTime = step * (beatSec * 0.25f);
            size_t startFrame = static_cast<size_t>(startTime * sampleRate);
            float bassDuration = beatSec * 0.26f;
            size_t bassFrames = static_cast<size_t>(bassDuration * sampleRate);

            for (size_t i = 0; i < bassFrames && (startFrame + i) < totalFrames; ++i) {
                float t = static_cast<float>(i) / sampleRate;
                float env = std::exp(-t * 8.0f);
                float phase = t * freq * pi2;
                float sample = (std::sin(phase) + 0.5f * std::sin(phase * 2.0f) + 0.25f * std::sin(phase * 3.0f)) * 0.35f * env;
                leftBuffer[startFrame + i] += sample;
                rightBuffer[startFrame + i] += sample;
            }
        }
    }

    std::ofstream out(filepath, std::ios::binary);
    if (!out.is_open()) return;

    WAVHeader header;
    header.dataSize = static_cast<uint32_t>(totalFrames * 2 * sizeof(int16_t));
    header.fileSize = sizeof(WAVHeader) - 8 + header.dataSize;
    out.write(reinterpret_cast<const char*>(&header), sizeof(WAVHeader));

    std::vector<int16_t> pcmData(totalFrames * 2);
    for (size_t i = 0; i < totalFrames; ++i) {
        float l = std::clamp(leftBuffer[i] * 0.80f, -1.0f, 1.0f);
        float r = std::clamp(rightBuffer[i] * 0.80f, -1.0f, 1.0f);
        pcmData[i * 2 + 0] = static_cast<int16_t>(l * 32767.0f);
        pcmData[i * 2 + 1] = static_cast<int16_t>(r * 32767.0f);
    }
    out.write(reinterpret_cast<const char*>(pcmData.data()), pcmData.size() * sizeof(int16_t));
    out.close();
}

// =============================================================================
// COLOR HELPERS
// =============================================================================

inline Color lighter(const Color& c, float factor) {
    return Color(
        static_cast<uint8_t>(std::clamp(c.r + (255 - c.r) * factor, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(c.g + (255 - c.g) * factor, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(c.b + (255 - c.b) * factor, 0.0f, 255.0f)),
        c.a
    );
}

inline Color darker(const Color& c, float factor) {
    return Color(
        static_cast<uint8_t>(std::clamp(c.r * (1.0f - factor), 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(c.g * (1.0f - factor), 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(c.b * (1.0f - factor), 0.0f, 255.0f)),
        c.a
    );
}

// =============================================================================
// LEVEL & GAME ENTITIES (NORMAL SQUARES & TRIANGLES ONLY)
// =============================================================================

struct BlockDef {
    Rect rect;
    Color borderColor = Color(0, 220, 255);
    Color fillColor = Color(18, 26, 42);
};

struct SpikeDef {
    Vec2 pos;
    float width = 40.0f;
    float height = 40.0f;
};

struct BackgroundPillar {
    float x;
    float w;
    float h;
    Color color;
};

struct ShatterPiece {
    Vec2 pos;
    Vec2 vel;
    float rotation;
    float rotSpeed;
    float size;
    Color color;
    float life;
    float maxLife;
};

struct TrailParticle {
    Vec2 pos;
    Vec2 vel;
    float life = 0.0f;
    float maxLife = 0.28f;
    float size = 4.0f;
    Color color = Color(0, 240, 255);
};

struct LevelData {
    std::string name = "STEREO MADNESS";
    std::string themeMusicFile = "stereo_madness.wav";
    Color skyTop = Color(10, 26, 52);
    Color skyBottom = Color(16, 55, 95);
    Color groundColor = Color(0, 190, 240);
    Color accentColor = Color(0, 240, 255);
    float length = 5400.0f;

    std::vector<BlockDef> blocks;
    std::vector<SpikeDef> spikes;
    std::vector<BackgroundPillar> bgPillars;
    float bestPercentage = 0.0f;
};

// =============================================================================
// PLAYER CONTROLLER (CLEAN SQUARE WITH LINE & PARTICLE TRACE)
// =============================================================================

struct Player {
    Vec2 pos = {120.0f, GROUND_Y - PLAYER_SIZE * 0.5f};
    Vec2 vel = {BASE_SPEED, 0.0f};
    float rotation = 0.0f;
    bool isGrounded = true;
    bool jumpHeld = false;
    bool jumpBuffered = false;
    float bufferTimer = 0.0f;
    float squashTimer = 0.0f;

    // Line and particle motion trace
    std::deque<Vec2> trailPoints;
    std::vector<TrailParticle> particles;
    float particleTimer = 0.0f;

    void reset(float startX = 120.0f) {
        pos = Vec2{startX, GROUND_Y - PLAYER_SIZE * 0.5f};
        vel = Vec2{BASE_SPEED, 0.0f};
        rotation = 0.0f;
        isGrounded = true;
        jumpHeld = false;
        jumpBuffered = false;
        bufferTimer = 0.0f;
        squashTimer = 0.0f;
        particleTimer = 0.0f;
        trailPoints.clear();
        particles.clear();
    }

    [[nodiscard]] Rect getBounds() const {
        return Rect{pos.x - PLAYER_SIZE * 0.5f, pos.y - PLAYER_SIZE * 0.5f, PLAYER_SIZE, PLAYER_SIZE};
    }
};

// =============================================================================
// MAIN GAME CONTROLLER & MANAGER
// =============================================================================

class GeoDashGame {
public:
    GameState state = GameState::Playing;
    Player player;
    LevelData level;

    int totalAttempts = 1;
    int totalJumps = 0;
    float gameTime = 0.0f;
    float beatTimer = 0.0f;
    float musicBeatPulse = 0.0f;

    float screenShakeTimer = 0.0f;
    float screenShakeMagnitude = 0.0f;
    std::vector<ShatterPiece> deathPieces;
    float respawnTimer = 0.0f;

    Vec2 mousePos = {0.0f, 0.0f};
    Engine* engine = nullptr;

    void init(Engine* eng);
    void buildLevel();
    void triggerCrash();
    void respawn();
    void togglePause();
    void update(float dt);
    void render(Renderer& renderer);
    void handleKeyDown(SDL_Keycode key);
    void handleKeyUp(SDL_Keycode key);
    void handleMouseDown(uint8_t button, float mx, float my);
    void handleMouseUp(uint8_t button, float mx, float my);

private:
    void updatePlayerPhysics(float dt);
    void checkCollisions(float subDt);
    void updateEffects(float dt);
    void renderWorld(Renderer& renderer);
    void renderHUD(Renderer& renderer);
    void renderPauseOverlay(Renderer& renderer);
    void renderLevelComplete(Renderer& renderer);

    void drawButton(Renderer& renderer, const Rect& r, const std::string& label, bool hovered, const Color& accentColor = Color(0, 240, 255));
    void drawBlock(Renderer& renderer, const BlockDef& b);
    void drawSpike(Renderer& renderer, const SpikeDef& s);
    void drawPlayerSquare(Renderer& renderer, const Vec2& centerPos, float rotDeg, float scale = 1.0f);
};

static GeoDashGame g_game;

// =============================================================================
// LEVEL BUILDER (CALIBRATED JUMP DISTANCES FOR 3-TRIANGLE CHALLENGES)
// =============================================================================

void GeoDashGame::buildLevel() {
    level = LevelData{};
    level.name = "STEREO MADNESS";
    level.themeMusicFile = "stereo_madness.wav";
    level.skyTop = Color(10, 26, 52);
    level.skyBottom = Color(16, 55, 95);
    level.groundColor = Color(0, 190, 240);
    level.accentColor = Color(0, 240, 255);
    level.length = 5400.0f;

    // Background parallax pillars
    for (float px = 300.0f; px < level.length; px += 280.0f) {
        float ph = 180.0f + 120.0f * std::sin(px * 0.015f);
        level.bgPillars.push_back({px, 80.0f, ph, Color(14, 38, 70, 130)});
    }

    // -------------------------------------------------------------------------
    // SECTION 1: WARM-UP SINGLE SPIKES
    // Jump distance = 282px. Single spike width = 40px. Very comfortable.
    // -------------------------------------------------------------------------
    level.spikes.push_back({Vec2{700.0f, GROUND_Y}});
    level.spikes.push_back({Vec2{1100.0f, GROUND_Y}});

    // -------------------------------------------------------------------------
    // SECTION 2: 1-BLOCK ELEVATED PLATFORM & GROUND SPIKE
    // Jump up onto block at x=1400..1650 (height 50). Leap off over ground spike.
    // -------------------------------------------------------------------------
    level.blocks.push_back({Rect{1400.0f, GROUND_Y - 50.0f, 250.0f, 50.0f}});
    level.spikes.push_back({Vec2{1800.0f, GROUND_Y}});

    // -------------------------------------------------------------------------
    // SECTION 3: DOUBLE SPIKE
    // Width = 82px. Cleared with generous margin.
    // -------------------------------------------------------------------------
    level.spikes.push_back({Vec2{2100.0f, GROUND_Y}});
    level.spikes.push_back({Vec2{2142.0f, GROUND_Y}});

    // -------------------------------------------------------------------------
    // SECTION 4: STAIRWAY BLOCKS
    // Block 1 (h=50, x=2450..2650) -> Block 2 (h=100, x=2800..3000) -> Block 3 (h=50, x=3150..3350)
    // Gap = 150px between blocks. Peak height = 141px, cleanly lands on 2-block step.
    // -------------------------------------------------------------------------
    level.blocks.push_back({Rect{2450.0f, GROUND_Y - 50.0f, 200.0f, 50.0f}});
    level.blocks.push_back({Rect{2800.0f, GROUND_Y - 100.0f, 200.0f, 100.0f}});
    level.blocks.push_back({Rect{3150.0f, GROUND_Y - 50.0f, 200.0f, 50.0f}});
    level.spikes.push_back({Vec2{3500.0f, GROUND_Y}});

    // -------------------------------------------------------------------------
    // SECTION 5: PLATFORM WITH AN ELEVATED SPIKE
    // Long platform at height 50: x=3750..4250 (width 500).
    // Player jumps up, runs along top, and jumps over a spike situated ON TOP.
    // -------------------------------------------------------------------------
    level.blocks.push_back({Rect{3750.0f, GROUND_Y - 50.0f, 500.0f, 50.0f}});
    level.spikes.push_back({Vec2{4000.0f, GROUND_Y - 50.0f}});

    // -------------------------------------------------------------------------
    // SECTION 6: TRANSITION SPIKE
    // -------------------------------------------------------------------------
    level.spikes.push_back({Vec2{4450.0f, GROUND_Y}});

    // -------------------------------------------------------------------------
    // SECTION 7: THE 3-TRIANGLE CHALLENGE (TRIPLE SPIKE)
    // 3 spikes at x=4700, 4742, 4784 (total footprint = 124px).
    // Jump power and distance (282px) now cleanly and comfortably clears all 3!
    // -------------------------------------------------------------------------
    level.spikes.push_back({Vec2{4700.0f, GROUND_Y}});
    level.spikes.push_back({Vec2{4742.0f, GROUND_Y}});
    level.spikes.push_back({Vec2{4784.0f, GROUND_Y}});

    // -------------------------------------------------------------------------
    // SECTION 8: FINAL STEP-UP BLOCK TO THE FINISH LINE
    // Block at x=4980..5200 (width 220, height 50).
    // -------------------------------------------------------------------------
    level.blocks.push_back({Rect{4980.0f, GROUND_Y - 50.0f, 220.0f, 50.0f}});
}

// =============================================================================
// INITIALIZATION
// =============================================================================

void GeoDashGame::init(Engine* eng) {
    engine = eng;

    generateTrackWAV("stereo_madness.wav");
    buildLevel();
    player.reset();

    state = GameState::Playing;

    if (engine) {
        engine->getAudio().playMusic(level.themeMusicFile, true, 0.65f);
    }
}

void GeoDashGame::togglePause() {
    if (state == GameState::Playing) {
        state = GameState::Paused;
        if (engine) {
            engine->getAudio().pauseMusic();
            engine->getAudio().playSynth(SynthSoundType::Click, 0.4f);
        }
    } else if (state == GameState::Paused) {
        state = GameState::Playing;
        if (engine) {
            engine->getAudio().resumeMusic();
            engine->getAudio().playSynth(SynthSoundType::Click, 0.4f);
        }
    }
}

// =============================================================================
// CRASH & RESPAWN
// =============================================================================

void GeoDashGame::triggerCrash() {
    if (state == GameState::GameOver || state == GameState::LevelComplete) return;

    state = GameState::GameOver;
    respawnTimer = 0.45f;
    screenShakeTimer = 0.35f;
    screenShakeMagnitude = 18.0f;

    deathPieces.clear();
    Color pCol = Color(0, 240, 255);
    Color sCol = Color(255, 255, 255);

    std::mt19937 rng(static_cast<unsigned>(gameTime * 1000.0f));
    std::uniform_real_distribution<float> velDist(-360.0f, 360.0f);
    std::uniform_real_distribution<float> rotDist(-720.0f, 720.0f);
    std::uniform_real_distribution<float> sizeDist(6.0f, 13.0f);

    for (int i = 0; i < 24; ++i) {
        ShatterPiece sp;
        sp.pos = player.pos + Vec2{velDist(rng) * 0.04f, velDist(rng) * 0.04f};
        sp.vel = Vec2{player.vel.x * 0.30f + velDist(rng), velDist(rng) * 1.1f - 180.0f};
        sp.rotation = rotDist(rng);
        sp.rotSpeed = rotDist(rng);
        sp.size = sizeDist(rng);
        sp.color = (i % 2 == 0) ? pCol : sCol;
        sp.life = 0.0f;
        sp.maxLife = 0.60f + 0.25f * (i % 3);
        deathPieces.push_back(sp);
    }

    if (engine) {
        engine->getAudio().playSpatialSynth(SynthSoundType::Explosion, player.pos, 1.0f);
        engine->getParticleSystem().spawnInstantBurst(player.pos, EmitterPreset::Explosion, 35);
    }
}

void GeoDashGame::respawn() {
    state = GameState::Playing;
    totalAttempts++;
    player.reset();
    deathPieces.clear();

    if (engine) {
        engine->getAudio().playMusic(level.themeMusicFile, true, 0.65f);
    }
}

// =============================================================================
// PHYSICS & COLLISION
// =============================================================================

void GeoDashGame::updatePlayerPhysics(float dt) {
    if (state != GameState::Playing) return;

    if (player.jumpBuffered) {
        player.bufferTimer -= dt;
        if (player.bufferTimer <= 0.0f) {
            player.jumpBuffered = false;
        }
    }

    player.vel.x = BASE_SPEED;
    player.vel.y += CUBE_GRAVITY * dt;

    if (!player.isGrounded) {
        player.rotation += CUBE_ROT_SPEED * dt;
    } else {
        // Snap to nearest 90-degree angle when grounded
        float rem = std::fmod(player.rotation, 90.0f);
        if (rem < 0.0f) rem += 90.0f;
        if (rem > 45.0f) {
            player.rotation += (90.0f - rem) * std::min(1.0f, dt * 30.0f);
        } else {
            player.rotation -= rem * std::min(1.0f, dt * 30.0f);
        }
    }

    // Trigger jump when grounded
    if ((player.jumpHeld || player.jumpBuffered) && player.isGrounded) {
        player.vel.y = CUBE_JUMP_FORCE;
        player.isGrounded = false;
        player.jumpBuffered = false;
        player.squashTimer = 0.15f;
        totalJumps++;
        if (engine) {
            engine->getAudio().playSynth(SynthSoundType::Jump, 0.60f);
            engine->getParticleSystem().spawnInstantBurst(player.pos, EmitterPreset::Sparks, 8);
        }
    }

    if (player.squashTimer > 0.0f) {
        player.squashTimer -= dt;
    }

    // Record line trace point (path line)
    player.trailPoints.push_back(player.pos);
    if (player.trailPoints.size() > 24) {
        player.trailPoints.pop_front();
    }

    // Spawn trail particles behind the square
    player.particleTimer += dt;
    if (player.particleTimer >= 0.018f) {
        player.particleTimer = 0.0f;
        TrailParticle tp;
        tp.pos = player.pos - Vec2{PLAYER_SIZE * 0.45f, 0.0f} + Vec2{0.0f, static_cast<float>((std::rand() % 16) - 8)};
        tp.vel = Vec2{-(std::rand() % 60 + 40) * 1.0f, ((std::rand() % 40) - 20) * 1.0f};
        tp.life = 0.0f;
        tp.maxLife = 0.22f + (std::rand() % 10) * 0.01f;
        tp.size = 3.5f + (std::rand() % 3);
        tp.color = (std::rand() % 2 == 0) ? Color(0, 240, 255) : Color(200, 255, 255);
        player.particles.push_back(tp);
    }

    // Update trail particles
    for (auto& p : player.particles) {
        p.life += dt;
        p.pos += p.vel * dt;
    }
    player.particles.erase(
        std::remove_if(player.particles.begin(), player.particles.end(),
                       [](const TrailParticle& p) { return p.life >= p.maxLife; }),
        player.particles.end()
    );
}

void GeoDashGame::checkCollisions(float subDt) {
    if (state != GameState::Playing) return;

    Rect pBox = player.getBounds();
    float halfSize = PLAYER_SIZE * 0.5f;
    bool groundedThisSubstep = false;

    // 1. Ground Collision
    if (player.pos.y + halfSize >= GROUND_Y) {
        if (player.vel.y >= 0.0f) {
            player.pos.y = GROUND_Y - halfSize;
            player.vel.y = 0.0f;
            groundedThisSubstep = true;
        }
    }

    // 2. Solid Blocks Collision
    for (const auto& b : level.blocks) {
        Rect bRect = b.rect;
        if (pBox.intersects(bRect)) {
            float pBottom = pBox.bottom();
            float pRight = pBox.right();
            float pLeft = pBox.x;

            // Landing on top surface
            if (player.vel.y >= 0.0f && (pBottom - bRect.y) <= std::max(12.0f, player.vel.y * subDt + 3.0f) && player.pos.y < bRect.y) {
                player.pos.y = bRect.y - halfSize;
                player.vel.y = 0.0f;
                groundedThisSubstep = true;
            } else {
                float overlapX = std::min(pRight, bRect.right()) - std::max(pLeft, bRect.x);
                float overlapY = std::min(pBottom, bRect.bottom()) - std::max(pBox.y, bRect.y);

                if (overlapY < overlapX) {
                    if (player.pos.y < bRect.center().y) {
                        if (player.vel.y >= 0.0f) {
                            player.pos.y = bRect.y - halfSize;
                            player.vel.y = 0.0f;
                            groundedThisSubstep = true;
                        }
                    } else {
                        // Underneath head bonk
                        triggerCrash();
                        return;
                    }
                } else {
                    // Front side wall collision
                    if (player.pos.x < bRect.center().x) {
                        triggerCrash();
                        return;
                    }
                }
            }
        }
    }

    player.isGrounded = groundedThisSubstep;

    // 3. Spikes Collision (triangular-aware hitbox matching visual shape)
    for (const auto& s : level.spikes) {
        // Lower wide box
        Rect baseBox{s.pos.x - s.width * 0.35f, s.pos.y - s.height * 0.45f, s.width * 0.70f, s.height * 0.45f};
        // Upper narrow tip box (prevents clipping empty air along diagonals)
        Rect tipBox{s.pos.x - s.width * 0.18f, s.pos.y - s.height * 0.85f, s.width * 0.36f, s.height * 0.40f};

        if (pBox.intersects(baseBox) || pBox.intersects(tipBox)) {
            triggerCrash();
            return;
        }
    }

    // 4. Finish Line
    if (player.pos.x >= level.length) {
        state = GameState::LevelComplete;
        level.bestPercentage = 100.0f;
        if (engine) {
            engine->getAudio().playSynth(SynthSoundType::Coin, 1.0f);
            engine->getParticleSystem().spawnInstantBurst(player.pos, EmitterPreset::MagicStars, 50);
        }
    }
}

void GeoDashGame::updateEffects(float dt) {
    if (screenShakeTimer > 0.0f) {
        screenShakeTimer -= dt;
    }

    for (auto& sp : deathPieces) {
        sp.life += dt;
        sp.pos += sp.vel * dt;
        sp.vel.y += 1800.0f * dt;
        sp.rotation += sp.rotSpeed * dt;
    }

    if (state == GameState::GameOver) {
        respawnTimer -= dt;
        if (respawnTimer <= 0.0f) {
            respawn();
        }
    }

    float bpm = 130.0f;
    float beatSec = 60.0f / bpm;
    beatTimer += dt;
    if (beatTimer >= beatSec) {
        beatTimer -= beatSec;
        musicBeatPulse = 1.0f;
    }
    musicBeatPulse = std::max(0.0f, musicBeatPulse - dt * 4.0f);
}

void GeoDashGame::update(float dt) {
    gameTime += dt;

    if (state == GameState::Playing) {
        const bool* keys = SDL_GetKeyboardState(nullptr);
        bool spaceHeld = false;
        if (keys) {
            spaceHeld = keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_RETURN];
        }
        float mx, my;
        SDL_MouseButtonFlags mouseFlags = SDL_GetMouseState(&mx, &my);
        bool mouseHeld = (mouseFlags & SDL_BUTTON_LMASK) != 0;

        // Exclude mouse hold if hovering over the pause button
        Rect pauseBtn{WINDOW_WIDTH - 150.0f, 16.0f, 130.0f, 38.0f};
        if (pauseBtn.contains(Vec2{mx, my})) {
            mouseHeld = false;
        }

        player.jumpHeld = (spaceHeld || mouseHeld);

        constexpr int subSteps = 4;
        float subDt = dt / static_cast<float>(subSteps);
        for (int i = 0; i < subSteps; ++i) {
            updatePlayerPhysics(subDt);
            player.pos.x += player.vel.x * subDt;
            player.pos.y += player.vel.y * subDt;
            checkCollisions(subDt);
            if (state != GameState::Playing) break;
        }

        float pct = std::clamp((player.pos.x / level.length) * 100.0f, 0.0f, 100.0f);
        if (pct > level.bestPercentage) {
            level.bestPercentage = pct;
        }

        if (engine) {
            Camera2D& cam = engine->getCamera();
            cam.position.x = player.pos.x + 280.0f;
            cam.position.y = 360.0f;
            cam.offset = Vec2{640.0f, 360.0f};
            cam.zoom = 1.0f;
        }
    }

    updateEffects(dt);
}

// =============================================================================
// INPUT HANDLING
// =============================================================================

void GeoDashGame::handleKeyDown(SDL_Keycode key) {
    if (key == SDLK_ESCAPE || key == SDLK_P) {
        togglePause();
        return;
    }

    if (key == SDLK_R) {
        respawn();
        return;
    }

    // Jump Keys
    if (key == SDLK_SPACE || key == SDLK_UP || key == SDLK_W || key == SDLK_RETURN) {
        if (state == GameState::Paused) {
            togglePause();
            return;
        }
        if (state == GameState::GameOver || state == GameState::LevelComplete) {
            respawn();
            return;
        }

        player.jumpHeld = true;
        player.jumpBuffered = true;
        player.bufferTimer = 0.15f;
    }
}

void GeoDashGame::handleKeyUp(SDL_Keycode key) {
    if (key == SDLK_SPACE || key == SDLK_UP || key == SDLK_W || key == SDLK_RETURN) {
        player.jumpHeld = false;
    }
}

void GeoDashGame::handleMouseDown(uint8_t button, float mx, float my) {
    if (button != SDL_BUTTON_LEFT) return;

    Rect pauseBtn{WINDOW_WIDTH - 150.0f, 16.0f, 130.0f, 38.0f};
    if (pauseBtn.contains(Vec2{mx, my})) {
        togglePause();
        return;
    }

    if (state == GameState::Paused) {
        float cardW = 460.0f;
        float cardH = 220.0f;
        float cardX = (WINDOW_WIDTH - cardW) * 0.5f;
        float cardY = (WINDOW_HEIGHT - cardH) * 0.5f;

        Rect resumeBtn{cardX + 60.0f, cardY + 85.0f, 340.0f, 44.0f};
        Rect restartBtn{cardX + 60.0f, cardY + 145.0f, 340.0f, 44.0f};

        if (resumeBtn.contains(Vec2{mx, my})) {
            togglePause();
            return;
        }
        if (restartBtn.contains(Vec2{mx, my})) {
            respawn();
            return;
        }
        return;
    }

    if (state == GameState::GameOver || state == GameState::LevelComplete) {
        respawn();
        return;
    }

    if (state == GameState::Playing) {
        player.jumpHeld = true;
        player.jumpBuffered = true;
        player.bufferTimer = 0.15f;
    }
}

void GeoDashGame::handleMouseUp(uint8_t button, float mx, float my) {
    if (button == SDL_BUTTON_LEFT) {
        player.jumpHeld = false;
    }
}

// =============================================================================
// RENDERING: SQUARES, TRIANGLES, TRACE & HUD
// =============================================================================

void GeoDashGame::drawButton(Renderer& renderer, const Rect& r, const std::string& label, bool hovered, const Color& accentColor) {
    Color bg = hovered ? lighter(Color(25, 36, 56), 0.25f) : Color(18, 26, 42);
    Color border = hovered ? lighter(accentColor, 0.45f) : accentColor;
    renderer.setDrawColor(bg);
    renderer.fillRoundedRect(r, 6.0f);
    renderer.setDrawColor(border);
    renderer.drawRoundedRect(r, 6.0f);
    if (hovered) {
        renderer.drawRoundedRect(Rect{r.x - 1.0f, r.y - 1.0f, r.w + 2.0f, r.h + 2.0f}, 7.0f);
    }
    renderer.setDrawColor(hovered ? Color(255, 255, 255) : Color(220, 235, 255));
    float textScale = 1.05f;
    float textW = label.length() * 8.0f * textScale;
    float tx = r.x + (r.w - textW) * 0.5f;
    float ty = r.y + (r.h - 14.0f * textScale) * 0.5f;
    renderer.drawDebugText(label, tx, ty, textScale);
}

void GeoDashGame::drawBlock(Renderer& renderer, const BlockDef& b) {
    float x = b.rect.x;
    float y = b.rect.y;
    float w = b.rect.w;
    float h = b.rect.h;

    renderer.setDrawColor(b.fillColor);
    renderer.fillRect(x, y, w, h);

    renderer.setDrawColor(b.borderColor);
    renderer.drawRect(x, y, w, h);

    if (w >= 30.0f && h >= 30.0f) {
        renderer.setDrawColor(Color(b.borderColor.r, b.borderColor.g, b.borderColor.b, 50));
        renderer.drawRect(x + 4.0f, y + 4.0f, w - 8.0f, h - 8.0f);
    }
}

void GeoDashGame::drawSpike(Renderer& renderer, const SpikeDef& s) {
    float halfW = s.width * 0.5f;
    Vec2 p1{s.pos.x, s.pos.y - s.height};
    Vec2 p2{s.pos.x - halfW, s.pos.y};
    Vec2 p3{s.pos.x + halfW, s.pos.y};

    renderer.setDrawColor(Color(24, 28, 38));
    renderer.fillTriangle(p1, p2, p3);

    Color spikeBorder = level.accentColor;
    renderer.setDrawColor(spikeBorder);
    renderer.drawLine(p1, p2);
    renderer.drawLine(p2, p3);
    renderer.drawLine(p3, p1);

    Vec2 baseCenter = (p2 + p3) * 0.5f;
    renderer.setDrawColor(lighter(spikeBorder, 0.5f));
    renderer.drawLine(p1, baseCenter);
}

// Clean, simple square block
void GeoDashGame::drawPlayerSquare(Renderer& renderer, const Vec2& centerPos, float rotDeg, float scale) {
    float size = PLAYER_SIZE * scale;
    float half = size * 0.5f;

    float sx = 1.0f;
    float sy = 1.0f;
    if (player.squashTimer > 0.0f) {
        float factor = player.squashTimer / 0.15f;
        sx = 1.0f - factor * 0.15f;
        sy = 1.0f + factor * 0.15f;
    }

    float rad = rotDeg * (3.14159f / 180.0f);
    auto transformPt = [&](float lx, float ly) -> Vec2 {
        lx *= sx;
        ly *= sy;
        return centerPos + Vec2{lx, ly}.rotated(rad);
    };

    Vec2 c1 = transformPt(-half, -half);
    Vec2 c2 = transformPt(half, -half);
    Vec2 c3 = transformPt(half, half);
    Vec2 c4 = transformPt(-half, half);

    // Solid Square Fill
    renderer.setDrawColor(Color(0, 240, 255));
    renderer.fillTriangle(c1, c2, c3);
    renderer.fillTriangle(c1, c3, c4);

    // Clean Outer Square Border
    renderer.setDrawColor(Color(255, 255, 255));
    renderer.drawLine(c1, c2);
    renderer.drawLine(c2, c3);
    renderer.drawLine(c3, c4);
    renderer.drawLine(c4, c1);

    // Inner Clean Accent Border
    float inInset = 4.0f;
    Vec2 i1 = transformPt(-half + inInset, -half + inInset);
    Vec2 i2 = transformPt(half - inInset, -half + inInset);
    Vec2 i3 = transformPt(half - inInset, half - inInset);
    Vec2 i4 = transformPt(-half + inInset, half - inInset);
    renderer.setDrawColor(Color(0, 160, 220));
    renderer.drawLine(i1, i2);
    renderer.drawLine(i2, i3);
    renderer.drawLine(i3, i4);
    renderer.drawLine(i4, i1);
}

// =============================================================================
// RENDERING PIPELINE: WORLD & HUD
// =============================================================================

void GeoDashGame::renderWorld(Renderer& renderer) {
    Vec2 shake{0.0f, 0.0f};
    if (screenShakeTimer > 0.0f) {
        float phase = screenShakeTimer * 75.0f;
        float factor = screenShakeTimer / 0.35f;
        shake.x = std::sin(phase) * screenShakeMagnitude * factor;
        shake.y = std::cos(phase * 1.2f) * screenShakeMagnitude * factor;
    }

    Camera2D cam = renderer.getCamera();
    cam.position += shake;
    renderer.setCamera(cam);

    // Parallax background pillars
    for (const auto& pil : level.bgPillars) {
        float px = pil.x - (cam.position.x * 0.4f);
        renderer.setDrawColor(pil.color);
        renderer.fillRect(px, GROUND_Y - pil.h, pil.w, pil.h);
        renderer.setDrawColor(Color(pil.color.r + 30, pil.color.g + 30, pil.color.b + 30, 80));
        renderer.drawRect(px, GROUND_Y - pil.h, pil.w, pil.h);
    }

    // Level Blocks
    for (const auto& b : level.blocks) {
        drawBlock(renderer, b);
    }

    // Level Triangles (Spikes)
    for (const auto& s : level.spikes) {
        drawSpike(renderer, s);
    }

    // Finish Line
    float finishX = level.length;
    renderer.setDrawColor(Color(0, 240, 255, 120));
    renderer.fillRect(finishX, 80.0f, 18.0f, GROUND_Y - 80.0f);
    renderer.setDrawColor(Color(255, 255, 255));
    renderer.drawRect(finishX, 80.0f, 18.0f, GROUND_Y - 80.0f);
    for (int y = 90; y < GROUND_Y; y += 30) {
        renderer.setDrawColor(Color(255, 220, 40));
        renderer.fillRect(finishX + 3.0f, static_cast<float>(y), 12.0f, 12.0f);
    }

    // Ground Floor
    renderer.setDrawColor(Color(12, 16, 26));
    renderer.fillRect(cam.position.x - 700.0f, GROUND_Y, 1400.0f, 200.0f);

    renderer.setDrawColor(level.groundColor);
    renderer.fillRect(cam.position.x - 700.0f, GROUND_Y, 1400.0f, 4.0f);

    renderer.setDrawColor(Color(level.groundColor.r, level.groundColor.g, level.groundColor.b, 60));
    float groundOffset = std::fmod(cam.position.x, 40.0f);
    for (float gx = cam.position.x - 700.0f - groundOffset; gx < cam.position.x + 700.0f; gx += 40.0f) {
        renderer.drawLine(gx, GROUND_Y + 4.0f, gx + 20.0f, GROUND_Y + 160.0f);
    }

    // 1. Line Trace (smooth fading motion line behind the square)
    if (player.trailPoints.size() >= 2) {
        for (size_t i = 0; i + 1 < player.trailPoints.size(); ++i) {
            float progress = static_cast<float>(i) / player.trailPoints.size();
            uint8_t alpha = static_cast<uint8_t>(progress * 220.0f);

            renderer.setDrawColor(Color(0, 240, 255, alpha));
            renderer.drawLine(player.trailPoints[i], player.trailPoints[i + 1]);
            renderer.drawLine(player.trailPoints[i] + Vec2{0.0f, 1.0f}, player.trailPoints[i + 1] + Vec2{0.0f, 1.0f});
            renderer.drawLine(player.trailPoints[i] - Vec2{0.0f, 1.0f}, player.trailPoints[i + 1] - Vec2{0.0f, 1.0f});

            // Bright core ribbon
            renderer.setDrawColor(Color(255, 255, 255, static_cast<uint8_t>(alpha * 0.75f)));
            renderer.drawLine(player.trailPoints[i], player.trailPoints[i + 1]);
        }
    }

    // 2. Particle Trace (floating glowing sparks behind the square)
    for (const auto& p : player.particles) {
        float lifePct = p.life / p.maxLife;
        if (lifePct >= 1.0f) continue;
        uint8_t alpha = static_cast<uint8_t>((1.0f - lifePct) * 230.0f);
        float curSize = p.size * (1.0f - lifePct * 0.35f);

        renderer.setDrawColor(Color(p.color.r, p.color.g, p.color.b, alpha));
        renderer.fillRect(p.pos.x - curSize * 0.5f, p.pos.y - curSize * 0.5f, curSize, curSize);
    }

    // Player Square
    if (state == GameState::Playing || state == GameState::Paused) {
        drawPlayerSquare(renderer, player.pos, player.rotation);
    }

    // Shatter Pieces on Death
    if (state == GameState::GameOver) {
        for (const auto& sp : deathPieces) {
            float progress = sp.life / sp.maxLife;
            if (progress >= 1.0f) continue;
            uint8_t a = static_cast<uint8_t>(std::clamp((1.0f - progress) * 255.0f, 0.0f, 255.0f));
            renderer.setDrawColor(Color(sp.color.r, sp.color.g, sp.color.b, a));

            float r = sp.rotation * (3.14159f / 180.0f);
            float hs = sp.size * 0.5f;
            Vec2 p1 = sp.pos + Vec2{-hs, -hs}.rotated(r);
            Vec2 p2 = sp.pos + Vec2{hs, -hs}.rotated(r);
            Vec2 p3 = sp.pos + Vec2{0.0f, hs}.rotated(r);
            renderer.fillTriangle(p1, p2, p3);
        }
    }
}

void GeoDashGame::renderHUD(Renderer& renderer) {
    renderer.resetCamera();

    // Top Progress Bar
    float barW = 680.0f;
    float barH = 14.0f;
    float barX = (WINDOW_WIDTH - barW) * 0.5f;
    float barY = 24.0f;

    renderer.setDrawColor(Color(16, 22, 34, 220));
    renderer.fillRect(barX - 2.0f, barY - 2.0f, barW + 4.0f, barH + 4.0f);
    renderer.setDrawColor(Color(60, 80, 115, 200));
    renderer.drawRect(barX - 2.0f, barY - 2.0f, barW + 4.0f, barH + 4.0f);

    float progress = std::clamp(player.pos.x / level.length, 0.0f, 1.0f);
    float fillW = barW * progress;
    renderer.setDrawColor(Color(45, 240, 110));
    renderer.fillRect(barX, barY, fillW, barH);
    renderer.setDrawColor(Color(160, 255, 190));
    renderer.fillRect(barX, barY, fillW, 3.0f);

    float cursorX = barX + fillW;
    drawPlayerSquare(renderer, Vec2{cursorX, barY + barH * 0.5f}, 0.0f, 0.35f);

    int pct = static_cast<int>(progress * 100.0f);
    std::string pctStr = std::to_string(pct) + "%";
    renderer.setDrawColor(Color(255, 255, 255));
    renderer.drawDebugText(pctStr, barX + barW + 16.0f, barY - 2.0f, 1.15f);

    renderer.setDrawColor(Color(180, 220, 255));
    renderer.drawDebugText(level.name, 40.0f, 22.0f, 1.25f);
    renderer.setDrawColor(Color(255, 225, 90));
    renderer.drawDebugText("ATTEMPT " + std::to_string(totalAttempts), 40.0f, 48.0f, 0.95f);

    // Interactive Play / Pause Button in top right
    Rect pauseBtn{WINDOW_WIDTH - 150.0f, 16.0f, 130.0f, 38.0f};
    bool pauseHovered = pauseBtn.contains(mousePos);
    if (state == GameState::Playing) {
        drawButton(renderer, pauseBtn, "[P] PAUSE ||", pauseHovered, Color(0, 240, 255));
    } else {
        drawButton(renderer, pauseBtn, "[P] PLAY >", pauseHovered, Color(40, 255, 120));
    }
}

void GeoDashGame::renderPauseOverlay(Renderer& renderer) {
    renderer.resetCamera();

    renderer.setDrawColor(Color(10, 14, 24, 210));
    renderer.fillRect(0.0f, 0.0f, static_cast<float>(WINDOW_WIDTH), static_cast<float>(WINDOW_HEIGHT));

    float cardW = 460.0f;
    float cardH = 220.0f;
    float cardX = (WINDOW_WIDTH - cardW) * 0.5f;
    float cardY = (WINDOW_HEIGHT - cardH) * 0.5f;

    renderer.setDrawColor(Color(18, 26, 42, 250));
    renderer.fillRect(cardX, cardY, cardW, cardH);
    renderer.setDrawColor(Color(0, 240, 255));
    renderer.drawRect(cardX, cardY, cardW, cardH);

    renderer.setDrawColor(Color(0, 240, 255));
    renderer.drawDebugText("P A U S E D", cardX + 160.0f, cardY + 30.0f, 1.85f);

    Rect resumeBtn{cardX + 60.0f, cardY + 85.0f, 340.0f, 44.0f};
    Rect restartBtn{cardX + 60.0f, cardY + 145.0f, 340.0f, 44.0f};

    drawButton(renderer, resumeBtn, ">>> RESUME GAME [P] <<<", resumeBtn.contains(mousePos), Color(40, 255, 120));
    drawButton(renderer, restartBtn, "[R] RESTART LEVEL", restartBtn.contains(mousePos), Color(255, 200, 40));
}

void GeoDashGame::renderLevelComplete(Renderer& renderer) {
    renderer.resetCamera();

    renderer.setDrawColor(Color(8, 14, 24, 220));
    renderer.fillRect(0.0f, 0.0f, static_cast<float>(WINDOW_WIDTH), static_cast<float>(WINDOW_HEIGHT));

    float cardW = 560.0f;
    float cardH = 300.0f;
    float cardX = (WINDOW_WIDTH - cardW) * 0.5f;
    float cardY = (WINDOW_HEIGHT - cardH) * 0.5f;

    renderer.setDrawColor(Color(16, 26, 44, 250));
    renderer.fillRect(cardX, cardY, cardW, cardH);
    renderer.setDrawColor(Color(40, 255, 120));
    renderer.drawRect(cardX, cardY, cardW, cardH);
    renderer.setDrawColor(Color(255, 220, 40));
    renderer.drawRect(cardX + 3.0f, cardY + 3.0f, cardW - 6.0f, cardH - 6.0f);

    renderer.setDrawColor(Color(50, 255, 120));
    renderer.drawDebugText("L E V E L   C O M P L E T E !", cardX + 90.0f, cardY + 35.0f, 1.85f);

    renderer.setDrawColor(Color(200, 230, 255));
    renderer.drawDebugText("LEVEL: " + level.name, cardX + 90.0f, cardY + 95.0f, 1.20f);

    renderer.setDrawColor(Color(255, 225, 60));
    renderer.drawDebugText("TOTAL ATTEMPTS: " + std::to_string(totalAttempts), cardX + 90.0f, cardY + 130.0f, 1.15f);

    renderer.setDrawColor(Color(0, 240, 255));
    renderer.drawDebugText("TOTAL JUMPS: " + std::to_string(totalJumps), cardX + 90.0f, cardY + 165.0f, 1.15f);

    Rect replayBtn{cardX + 110.0f, cardY + 220.0f, 340.0f, 48.0f};
    drawButton(renderer, replayBtn, "PLAY AGAIN [R]", replayBtn.contains(mousePos), Color(40, 255, 120));
}

void GeoDashGame::render(Renderer& renderer) {
    Color topSky = level.skyTop;
    Color botSky = level.skyBottom;
    if (musicBeatPulse > 0.01f) {
        topSky = lighter(topSky, musicBeatPulse * 0.18f);
        botSky = lighter(botSky, musicBeatPulse * 0.18f);
    }
    renderer.clear(botSky);

    renderWorld(renderer);
    renderHUD(renderer);

    if (state == GameState::Paused) {
        renderPauseOverlay(renderer);
    } else if (state == GameState::LevelComplete) {
        renderLevelComplete(renderer);
    }
}

// =============================================================================
// MAIN ENTRY POINT & BOXER ENGINE INTEGRATION
// =============================================================================

int main(int argc, char* argv[]) {
    Engine engine;
    if (!engine.init(argc, argv, "Geometry Dash", WINDOW_WIDTH, WINDOW_HEIGHT, "geodash.json")) {
        std::cerr << "Failed to initialize Boxer Engine!" << std::endl;
        return 1;
    }

    // Force no editing mode, no demo mode, no engine-level pause
    engine.setEditMode(false);
    engine.setDemoMode(false);
    engine.setPaused(false);
    engine.setCustomCameraEnabled(true);

    g_game.init(&engine);

    engine.onEvent = [](const SDL_Event& event) {
        if (event.type == SDL_EVENT_KEY_DOWN) {
            g_game.handleKeyDown(event.key.key);
        } else if (event.type == SDL_EVENT_KEY_UP) {
            g_game.handleKeyUp(event.key.key);
        } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
            g_game.mousePos = Vec2{event.motion.x, event.motion.y};
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            g_game.mousePos = Vec2{event.button.x, event.button.y};
            g_game.handleMouseDown(event.button.button, event.button.x, event.button.y);
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            g_game.mousePos = Vec2{event.button.x, event.button.y};
            g_game.handleMouseUp(event.button.button, event.button.x, event.button.y);
        }
    };

    engine.onUpdate = [](float dt) {
        g_game.update(dt);
    };

    engine.onRender = [](Renderer& renderer) {
        g_game.render(renderer);
    };

    engine.onReset = []() {
        g_game.respawn();
    };

    engine.run();
    return 0;
}
