#include <boxer.hpp>
#include <iostream>
#include <vector>
#include <deque>
#include <random>
#include <chrono>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <string>
#include <cmath>

using namespace Boxer;

// =============================================================================
// TETRIS CONSTANTS & PIECE DEFINITIONS (SRS - SUPER ROTATION SYSTEM)
// =============================================================================

static constexpr int WINDOW_WIDTH = 800;
static constexpr int WINDOW_HEIGHT = 720;

static constexpr int BOARD_COLS = 10;
static constexpr int BOARD_ROWS = 24;      // 0..3: buffer rows, 4..23: 20 visible rows
static constexpr int VISIBLE_ROWS = 20;
static constexpr int FIRST_VISIBLE_ROW = 4;
static constexpr float CELL_SIZE = 28.0f;

// Playfield Matrix Position (Symmetrically centered with right panel on 800x720 canvas)
static constexpr float BOARD_X = 80.0f;
static constexpr float BOARD_Y = 80.0f;
static constexpr float BOARD_W = BOARD_COLS * CELL_SIZE;     // 280 px
static constexpr float BOARD_H = VISIBLE_ROWS * CELL_SIZE;  // 560 px

// Right Panel Position (Aligned with 80px outer margins)
static constexpr float RIGHT_X = 400.0f;
static constexpr float RIGHT_W = 320.0f;

enum class PieceType : uint8_t {
    None = 0,
    I = 1,
    J = 2,
    L = 3,
    O = 4,
    S = 5,
    T = 6,
    Z = 7
};

struct Coord {
    int x, y;
};

// 7 Tetrominoes, 4 Rotations, 4 Minos each
// Indexed by [PieceType][Rotation (0=Spawn, 1=R, 2=2, 3=L)][Mino (0..3)]
const Coord PIECE_CELLS[8][4][4] = {
    // None
    {{{0,0},{0,0},{0,0},{0,0}}, {{0,0},{0,0},{0,0},{0,0}}, {{0,0},{0,0},{0,0},{0,0}}, {{0,0},{0,0},{0,0},{0,0}}},
    // I (4x4 Bounding Box)
    {
        {{0,1},{1,1},{2,1},{3,1}}, // 0
        {{2,0},{2,1},{2,2},{2,3}}, // 1 (R)
        {{0,2},{1,2},{2,2},{3,2}}, // 2
        {{1,0},{1,1},{1,2},{1,3}}  // 3 (L)
    },
    // J (3x3 Bounding Box)
    {
        {{0,0},{0,1},{1,1},{2,1}}, // 0
        {{1,0},{2,0},{1,1},{1,2}}, // 1
        {{0,1},{1,1},{2,1},{2,2}}, // 2
        {{1,0},{1,1},{0,2},{1,2}}  // 3
    },
    // L (3x3 Bounding Box)
    {
        {{2,0},{0,1},{1,1},{2,1}}, // 0
        {{1,0},{1,1},{1,2},{2,2}}, // 1
        {{0,1},{1,1},{2,1},{0,2}}, // 2
        {{0,0},{1,0},{1,1},{1,2}}  // 3
    },
    // O (2x2 Bounding Box)
    {
        {{0,0},{1,0},{0,1},{1,1}}, // 0
        {{0,0},{1,0},{0,1},{1,1}}, // 1
        {{0,0},{1,0},{0,1},{1,1}}, // 2
        {{0,0},{1,0},{0,1},{1,1}}  // 3
    },
    // S (3x3 Bounding Box)
    {
        {{1,0},{2,0},{0,1},{1,1}}, // 0
        {{1,0},{1,1},{2,1},{2,2}}, // 1
        {{1,1},{2,1},{0,2},{1,2}}, // 2
        {{0,0},{0,1},{1,1},{1,2}}  // 3
    },
    // T (3x3 Bounding Box)
    {
        {{1,0},{0,1},{1,1},{2,1}}, // 0
        {{1,0},{1,1},{2,1},{1,2}}, // 1
        {{0,1},{1,1},{2,1},{1,2}}, // 2
        {{1,0},{0,1},{1,1},{1,2}}  // 3
    },
    // Z (3x3 Bounding Box)
    {
        {{0,0},{1,0},{1,1},{2,1}}, // 0
        {{2,0},{1,1},{2,1},{1,2}}, // 1
        {{0,1},{1,1},{1,2},{2,2}}, // 2
        {{1,0},{0,1},{1,1},{0,2}}  // 3
    }
};

// Standard SRS Wall Kick Offsets (dy positive is downward in grid coordinates)
struct KickOffset {
    int dx, dy;
};

// 8 Rotation Transitions:
// 0: 0->1,  1: 1->0,  2: 1->2,  3: 2->1,
// 4: 2->3,  5: 3->2,  6: 3->0,  7: 0->3
const KickOffset JLSTZ_KICKS[8][5] = {
    // 0 -> 1
    {{ 0,  0}, {-1,  0}, {-1, -1}, { 0,  2}, {-1,  2}},
    // 1 -> 0
    {{ 0,  0}, { 1,  0}, { 1,  1}, { 0, -2}, { 1, -2}},
    // 1 -> 2
    {{ 0,  0}, { 1,  0}, { 1,  1}, { 0, -2}, { 1, -2}},
    // 2 -> 1
    {{ 0,  0}, {-1,  0}, {-1, -1}, { 0,  2}, {-1,  2}},
    // 2 -> 3
    {{ 0,  0}, { 1,  0}, { 1, -1}, { 0,  2}, { 1,  2}},
    // 3 -> 2
    {{ 0,  0}, {-1,  0}, {-1,  1}, { 0, -2}, {-1, -2}},
    // 3 -> 0
    {{ 0,  0}, {-1,  0}, {-1,  1}, { 0, -2}, {-1, -2}},
    // 0 -> 3
    {{ 0,  0}, { 1,  0}, { 1, -1}, { 0,  2}, { 1,  2}}
};

const KickOffset I_KICKS[8][5] = {
    // 0 -> 1
    {{ 0,  0}, {-2,  0}, { 1,  0}, {-2,  1}, { 1, -2}},
    // 1 -> 0
    {{ 0,  0}, { 2,  0}, {-1,  0}, { 2, -1}, {-1,  2}},
    // 1 -> 2
    {{ 0,  0}, {-1,  0}, { 2,  0}, {-1, -2}, { 2,  1}},
    // 2 -> 1
    {{ 0,  0}, { 1,  0}, {-2,  0}, { 1,  2}, {-2, -1}},
    // 2 -> 3
    {{ 0,  0}, { 2,  0}, {-1,  0}, { 2, -1}, {-1,  2}},
    // 3 -> 2
    {{ 0,  0}, {-2,  0}, { 1,  0}, {-2,  1}, { 1, -2}},
    // 3 -> 0
    {{ 0,  0}, { 1,  0}, {-2,  0}, { 1,  2}, {-2, -1}},
    // 0 -> 3
    {{ 0,  0}, {-1,  0}, { 2,  0}, {-1, -2}, { 2,  1}}
};

inline int getTransitionIndex(int fromRot, int toRot) {
    if (fromRot == 0 && toRot == 1) return 0;
    if (fromRot == 1 && toRot == 0) return 1;
    if (fromRot == 1 && toRot == 2) return 2;
    if (fromRot == 2 && toRot == 1) return 3;
    if (fromRot == 2 && toRot == 3) return 4;
    if (fromRot == 3 && toRot == 2) return 5;
    if (fromRot == 3 && toRot == 0) return 6;
    if (fromRot == 0 && toRot == 3) return 7;
    return -1;
}

// Color Palette
inline Color getPieceColor(PieceType type) {
    switch (type) {
        case PieceType::I: return Color(0, 230, 255);    // Cyan
        case PieceType::J: return Color(45, 120, 255);   // Blue
        case PieceType::L: return Color(255, 140, 25);   // Orange
        case PieceType::O: return Color(255, 215, 35);   // Yellow
        case PieceType::S: return Color(50, 225, 90);    // Green
        case PieceType::T: return Color(185, 65, 255);   // Purple
        case PieceType::Z: return Color(255, 55, 75);    // Red
        default:           return Color(60, 70, 90);     // Neutral
    }
}

inline Color lighter(const Color& c, float factor) {
    return Color(
        static_cast<uint8_t>(std::min(255.0f, c.r + (255 - c.r) * factor)),
        static_cast<uint8_t>(std::min(255.0f, c.g + (255 - c.g) * factor)),
        static_cast<uint8_t>(std::min(255.0f, c.b + (255 - c.b) * factor)),
        c.a
    );
}

inline Color darker(const Color& c, float factor) {
    return Color(
        static_cast<uint8_t>(std::max(0.0f, c.r * (1.0f - factor))),
        static_cast<uint8_t>(std::max(0.0f, c.g * (1.0f - factor))),
        static_cast<uint8_t>(std::max(0.0f, c.b * (1.0f - factor))),
        c.a
    );
}

inline std::string formatScore(int64_t score) {
    std::string s = std::to_string(score);
    int insertPos = static_cast<int>(s.length()) - 3;
    while (insertPos > 0) {
        s.insert(insertPos, ",");
        insertPos -= 3;
    }
    return s;
}

// =============================================================================
// PARTICLES & VISUAL EFFECTS
// =============================================================================

struct SparkParticle {
    Vec2 pos;
    Vec2 vel;
    Color color;
    float size = 3.5f;
    float lifetime = 0.5f;
    float maxLifetime = 0.5f;
    float rotation = 0.0f;
    float rotSpeed = 0.0f;
};

struct AmbientStar {
    Vec2 pos;
    float speed;
    float radius;
    float brightness;
    float twinkleSpeed;
};

struct ToastNotification {
    std::string title;
    std::string subtitle;
    Color color;
    float lifetime = 2.5f;
    float maxLifetime = 2.5f;
    float scale = 1.0f;
    Vec2 pos{220.0f, 300.0f};
};

// =============================================================================
// GAME STATE & MECHANICS
// =============================================================================

enum class PlayState {
    Playing,
    LineClearing,
    GameOver,
    Paused
};

struct TetrisGame {
    // Board Grid (0 = empty, 1..7 = piece minos)
    PieceType grid[BOARD_ROWS][BOARD_COLS]{};

    // Active Falling Tetromino
    PieceType currentPiece = PieceType::None;
    int currentX = 0;
    int currentY = 0;
    int currentRot = 0;

    // Hold Piece
    PieceType holdPiece = PieceType::None;
    bool canHold = true;

    // 7-Bag Randomizer Next Queue
    std::deque<PieceType> pieceQueue;
    std::mt19937 rng{1337};

    // Lock Delay & Extended Move Tracking
    bool isGrounded = false;
    float lockTimer = 0.5f;
    int lockResets = 0;
    static constexpr int MAX_LOCK_RESETS = 15;

    // Gravity Timing
    float gravityTimer = 0.0f;

    // Line Clear Animation
    std::vector<int> clearedRows;
    float lineClearTimer = 0.0f;
    static constexpr float LINE_CLEAR_DURATION = 0.24f;

    // Scoring & Level Progress
    int64_t score = 0;
    int64_t highScore = 0;
    int level = 1;
    int linesCleared = 0;
    int comboCount = 0;
    bool backToBackActive = false;

    // Statistics Tracker
    int singles = 0;
    int doubles = 0;
    int triples = 0;
    int tetrises = 0;
    int backToBacks = 0;
    int maxCombo = 0;
    int totalPiecesPlaced = 0;
    float totalPlayTime = 0.0f;

    // Input Responsiveness (DAS / ARR)
    bool leftHeld = false;
    float leftTimer = 0.0f;
    bool rightHeld = false;
    float rightTimer = 0.0f;
    bool downHeld = false;
    float softDropTimer = 0.0f;

    static constexpr float DAS_DELAY = 0.13f;   // 130ms initial delay before auto-shift
    static constexpr float ARR_RATE = 0.030f;   // 30ms repeat rate
    static constexpr float SOFT_DROP_RATE = 0.035f;

    // Game Flow State
    PlayState state = PlayState::Playing;

    // Visual FX & Polish
    std::vector<SparkParticle> particles;
    std::vector<AmbientStar> stars;
    std::vector<ToastNotification> toasts;
    float screenShakeTimer = 0.0f;
    float screenShakeMagnitude = 0.0f;
    float animPulseTimer = 0.0f;
    Engine* engine = nullptr;

    void init(Engine* eng = nullptr) {
        engine = eng;
        rng.seed(static_cast<unsigned>(std::chrono::high_resolution_clock::now().time_since_epoch().count()));

        // Initialize Ambient Space Stars
        stars.clear();
        std::uniform_real_distribution<float> distX(0.0f, static_cast<float>(WINDOW_WIDTH));
        std::uniform_real_distribution<float> distY(0.0f, static_cast<float>(WINDOW_HEIGHT));
        std::uniform_real_distribution<float> distSpd(6.0f, 24.0f);
        std::uniform_real_distribution<float> distRad(0.8f, 2.2f);
        std::uniform_real_distribution<float> distBrt(0.2f, 0.9f);
        std::uniform_real_distribution<float> distTwn(1.5f, 5.0f);

        for (int i = 0; i < 55; ++i) {
            stars.push_back({
                Vec2{distX(rng), distY(rng)},
                distSpd(rng),
                distRad(rng),
                distBrt(rng),
                distTwn(rng)
            });
        }

        resetGame();
    }

    void resetGame() {
        // Clear Grid
        for (int r = 0; r < BOARD_ROWS; ++r) {
            for (int c = 0; c < BOARD_COLS; ++c) {
                grid[r][c] = PieceType::None;
            }
        }

        // Reset Progression
        score = 0;
        level = 1;
        linesCleared = 0;
        comboCount = 0;
        backToBackActive = false;

        // Reset Stats
        singles = 0;
        doubles = 0;
        triples = 0;
        tetrises = 0;
        backToBacks = 0;
        maxCombo = 0;
        totalPiecesPlaced = 0;
        totalPlayTime = 0.0f;

        // Reset Piece & Hold
        holdPiece = PieceType::None;
        canHold = true;
        pieceQueue.clear();
        refillBag();
        refillBag();

        clearedRows.clear();
        particles.clear();
        toasts.clear();
        screenShakeTimer = 0.0f;
        screenShakeMagnitude = 0.0f;

        leftHeld = false;
        rightHeld = false;
        downHeld = false;

        state = PlayState::Playing;

        spawnNextPiece();
    }

    void refillBag() {
        std::vector<PieceType> bag = {
            PieceType::I, PieceType::J, PieceType::L, PieceType::O,
            PieceType::S, PieceType::T, PieceType::Z
        };
        std::shuffle(bag.begin(), bag.end(), rng);
        for (auto p : bag) {
            pieceQueue.push_back(p);
        }
    }

    [[nodiscard]] float getGravityInterval() const {
        if (level == 1) return 0.80f;
        if (level == 2) return 0.70f;
        if (level == 3) return 0.60f;
        if (level == 4) return 0.50f;
        if (level == 5) return 0.40f;
        if (level == 6) return 0.32f;
        if (level == 7) return 0.24f;
        if (level == 8) return 0.17f;
        if (level == 9) return 0.11f;
        if (level == 10) return 0.08f;
        if (level >= 15) return 0.025f;
        return std::max(0.035f, 0.08f - (level - 10) * 0.01f);
    }

    bool isValidPosition(PieceType type, int px, int py, int rot) const {
        if (type == PieceType::None) return true;
        for (int i = 0; i < 4; ++i) {
            int cx = px + PIECE_CELLS[static_cast<int>(type)][rot][i].x;
            int cy = py + PIECE_CELLS[static_cast<int>(type)][rot][i].y;
            if (cx < 0 || cx >= BOARD_COLS || cy < 0 || cy >= BOARD_ROWS) {
                return false;
            }
            if (grid[cy][cx] != PieceType::None) {
                return false;
            }
        }
        return true;
    }

    void spawnNextPiece() {
        if (pieceQueue.size() < 7) {
            refillBag();
        }

        currentPiece = pieceQueue.front();
        pieceQueue.pop_front();
        currentRot = 0;

        currentX = (currentPiece == PieceType::O) ? 4 : 3;
        currentY = 3;

        isGrounded = false;
        lockTimer = 0.5f;
        lockResets = 0;
        gravityTimer = 0.0f;
        canHold = true;

        // Check for Game Over (Block Out)
        if (!isValidPosition(currentPiece, currentX, currentY, currentRot)) {
            state = PlayState::GameOver;
            triggerShake(0.45f, 10.0f);
            spawnBurst(Vec2{BOARD_X + BOARD_W * 0.5f, BOARD_Y + 120.0f}, Color(255, 60, 60), 60, 240.0f);
            if (engine) engine->getAudio().playSynth(SynthSoundType::Explosion, 0.75f);
            std::cout << "[Tetris] Game Over! Final Score: " << score << " | Lines: " << linesCleared << std::endl;
        }
    }

    bool tryMove(int dx, int dy) {
        if (state != PlayState::Playing || currentPiece == PieceType::None) return false;
        if (isValidPosition(currentPiece, currentX + dx, currentY + dy, currentRot)) {
            currentX += dx;
            currentY += dy;

            if (dx != 0 && engine) {
                engine->getAudio().playSynth(SynthSoundType::Select, 0.15f);
            }

            if (dy > 0) {
                if (!isValidPosition(currentPiece, currentX, currentY + 1, currentRot)) {
                    isGrounded = true;
                    lockTimer = 0.5f;
                } else {
                    isGrounded = false;
                }
            } else {
                if (isGrounded && lockResets < MAX_LOCK_RESETS) {
                    lockTimer = 0.5f;
                    lockResets++;
                }
            }
            return true;
        }
        return false;
    }

    bool rotate(bool clockwise) {
        if (state != PlayState::Playing || currentPiece == PieceType::None) return false;
        if (currentPiece == PieceType::O) return true;

        int nextRot = clockwise ? ((currentRot + 1) % 4) : ((currentRot + 3) % 4);
        int transIdx = getTransitionIndex(currentRot, nextRot);
        if (transIdx < 0) return false;

        const KickOffset (*kickTable)[5] = (currentPiece == PieceType::I) ? I_KICKS : JLSTZ_KICKS;

        for (int test = 0; test < 5; ++test) {
            int testDx = kickTable[transIdx][test].dx;
            int testDy = kickTable[transIdx][test].dy;

            if (isValidPosition(currentPiece, currentX + testDx, currentY + testDy, nextRot)) {
                currentX += testDx;
                currentY += testDy;
                currentRot = nextRot;

                if (engine) {
                    engine->getAudio().playSynth(SynthSoundType::Click, 0.25f);
                }

                if (!isValidPosition(currentPiece, currentX, currentY + 1, currentRot)) {
                    isGrounded = true;
                    if (lockResets < MAX_LOCK_RESETS) {
                        lockTimer = 0.5f;
                        lockResets++;
                    }
                } else {
                    isGrounded = false;
                }
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] int calculateDropDistance() const {
        int drop = 0;
        while (isValidPosition(currentPiece, currentX, currentY + drop + 1, currentRot)) {
            drop++;
        }
        return drop;
    }

    void hardDrop() {
        if (state != PlayState::Playing || currentPiece == PieceType::None) return;
        int drop = calculateDropDistance();
        currentY += drop;
        score += drop * 2;

        Color pCol = getPieceColor(currentPiece);
        for (int i = 0; i < 4; ++i) {
            int cx = currentX + PIECE_CELLS[static_cast<int>(currentPiece)][currentRot][i].x;
            int cy = currentY + PIECE_CELLS[static_cast<int>(currentPiece)][currentRot][i].y;
            float worldX = BOARD_X + cx * CELL_SIZE + CELL_SIZE * 0.5f;
            float worldY = BOARD_Y + (cy - FIRST_VISIBLE_ROW) * CELL_SIZE + CELL_SIZE;
            spawnDust(Vec2{worldX, worldY}, pCol, 5);
        }

        if (engine) {
            engine->getAudio().playSynth(SynthSoundType::Hit, 0.50f);
        }

        triggerShake(0.09f, 4.0f);
        lockCurrentPiece();
    }

    void holdCurrent() {
        if (state != PlayState::Playing || currentPiece == PieceType::None || !canHold) return;

        if (engine) {
            engine->getAudio().playSynth(SynthSoundType::Click, 0.35f);
        }

        PieceType toHold = currentPiece;
        if (holdPiece == PieceType::None) {
            holdPiece = toHold;
            spawnNextPiece();
        } else {
            PieceType swapped = holdPiece;
            holdPiece = toHold;
            currentPiece = swapped;
            currentRot = 0;
            currentX = (currentPiece == PieceType::O) ? 4 : 3;
            currentY = 3;
            isGrounded = false;
            lockTimer = 0.5f;
            lockResets = 0;
            gravityTimer = 0.0f;
        }

        canHold = false;
    }

    void lockCurrentPiece() {
        for (int i = 0; i < 4; ++i) {
            int cx = currentX + PIECE_CELLS[static_cast<int>(currentPiece)][currentRot][i].x;
            int cy = currentY + PIECE_CELLS[static_cast<int>(currentPiece)][currentRot][i].y;
            if (cx >= 0 && cx < BOARD_COLS && cy >= 0 && cy < BOARD_ROWS) {
                grid[cy][cx] = currentPiece;
            }
        }

        totalPiecesPlaced++;

        clearedRows.clear();
        for (int r = 0; r < BOARD_ROWS; ++r) {
            bool full = true;
            for (int c = 0; c < BOARD_COLS; ++c) {
                if (grid[r][c] == PieceType::None) {
                    full = false;
                    break;
                }
            }
            if (full) {
                clearedRows.push_back(r);
            }
        }

        if (!clearedRows.empty()) {
            if (engine) {
                engine->getAudio().playSynth(SynthSoundType::Coin, 0.60f);
            }
            state = PlayState::LineClearing;
            lineClearTimer = LINE_CLEAR_DURATION;

            int lines = static_cast<int>(clearedRows.size());
            linesCleared += lines;

            int64_t baseScore = 0;
            if (lines == 1) {
                baseScore = 100 * level;
                singles++;
                backToBackActive = false;
            } else if (lines == 2) {
                baseScore = 300 * level;
                doubles++;
                backToBackActive = false;
            } else if (lines == 3) {
                baseScore = 500 * level;
                triples++;
                backToBackActive = false;
            } else if (lines == 4) {
                tetrises++;
                if (backToBackActive) {
                    baseScore = static_cast<int64_t>(800 * level * 1.5f);
                    backToBacks++;
                } else {
                    baseScore = 800 * level;
                    backToBackActive = true;
                }
                triggerShake(0.18f, 7.5f);
            }

            comboCount++;
            if (comboCount > maxCombo) maxCombo = comboCount;
            if (comboCount > 1) {
                baseScore += 50 * (comboCount - 1) * level;
            }

            score += baseScore;

            // Spawn explosive line-clear particles along clearing rows
            for (int r : clearedRows) {
                float rowCenterY = BOARD_Y + (r - FIRST_VISIBLE_ROW) * CELL_SIZE + CELL_SIZE * 0.5f;
                for (int c = 0; c < BOARD_COLS; ++c) {
                    float cellCenterX = BOARD_X + c * CELL_SIZE + CELL_SIZE * 0.5f;
                    Color minoCol = getPieceColor(grid[r][c]);
                    spawnBurst(Vec2{cellCenterX, rowCenterY}, minoCol, 6, 180.0f);
                }
            }

            // Level Progression (Only show fading popups when a level is cleared)
            int newLevel = 1 + (linesCleared / 10);
            if (newLevel > level) {
                level = newLevel;
                if (engine) {
                    engine->getAudio().playSynth(SynthSoundType::Laser, 0.65f);
                }
                addToast("LEVEL CLEARED!", "LEVEL " + std::to_string(level) + " UNLOCKED", Color(50, 255, 120), 2.8f, 1.35f);
                spawnBurst(Vec2{BOARD_X + BOARD_W * 0.5f, BOARD_Y + BOARD_H * 0.5f}, Color(255, 235, 80), 80, 280.0f);
            }
        } else {
            comboCount = 0;
            spawnNextPiece();
        }

        if (score > highScore) {
            highScore = score;
        }
    }

    void finalizeLineClear() {
        for (int clearedRow : clearedRows) {
            for (int r = clearedRow; r > 0; --r) {
                for (int c = 0; c < BOARD_COLS; ++c) {
                    grid[r][c] = grid[r - 1][c];
                }
            }
            for (int c = 0; c < BOARD_COLS; ++c) {
                grid[0][c] = PieceType::None;
            }
        }

        bool perfectClear = true;
        for (int r = FIRST_VISIBLE_ROW; r < BOARD_ROWS; ++r) {
            for (int c = 0; c < BOARD_COLS; ++c) {
                if (grid[r][c] != PieceType::None) {
                    perfectClear = false;
                    break;
                }
            }
            if (!perfectClear) break;
        }

        if (perfectClear) {
            score += 2000 * level;
            spawnBurst(Vec2{BOARD_X + BOARD_W * 0.5f, BOARD_Y + BOARD_H * 0.5f}, Color(255, 255, 255), 100, 320.0f);
            triggerShake(0.25f, 9.0f);
        }

        clearedRows.clear();
        state = PlayState::Playing;
        spawnNextPiece();
    }

    void triggerShake(float duration, float magnitude) {
        screenShakeTimer = duration;
        screenShakeMagnitude = magnitude;
    }

    // Fading popups are triggered exclusively upon clearing a level
    void addToast(const std::string& title, const std::string& sub, const Color& col, float duration = 2.5f, float scale = 1.0f) {
        ToastNotification t;
        t.title = title;
        t.subtitle = sub;
        t.color = col;
        t.lifetime = duration;
        t.maxLifetime = duration;
        t.scale = scale;
        t.pos = Vec2{BOARD_X + BOARD_W * 0.5f, BOARD_Y + 220.0f};
        toasts.push_back(t);
    }

    void spawnBurst(const Vec2& origin, const Color& col, int count, float maxSpeed) {
        std::uniform_real_distribution<float> angleDist(0.0f, 6.2831853f);
        std::uniform_real_distribution<float> spdDist(20.0f, maxSpeed);
        std::uniform_real_distribution<float> lifeDist(0.35f, 0.75f);
        std::uniform_real_distribution<float> sizeDist(2.5f, 5.5f);

        for (int i = 0; i < count; ++i) {
            float ang = angleDist(rng);
            float spd = spdDist(rng);
            float life = lifeDist(rng);

            SparkParticle p;
            p.pos = origin;
            p.vel = Vec2{std::cos(ang) * spd, std::sin(ang) * spd};
            p.color = col;
            p.size = sizeDist(rng);
            p.lifetime = life;
            p.maxLifetime = life;
            p.rotSpeed = (spd - 100.0f) * 4.0f;
            particles.push_back(p);
        }
    }

    void spawnDust(const Vec2& origin, const Color& col, int count) {
        std::uniform_real_distribution<float> vxDist(-80.0f, 80.0f);
        std::uniform_real_distribution<float> vyDist(-140.0f, -30.0f);
        std::uniform_real_distribution<float> lifeDist(0.2f, 0.4f);

        for (int i = 0; i < count; ++i) {
            SparkParticle p;
            p.pos = origin;
            p.vel = Vec2{vxDist(rng), vyDist(rng)};
            p.color = col.withAlpha(210);
            p.size = 3.0f;
            p.lifetime = lifeDist(rng);
            p.maxLifetime = p.lifetime;
            particles.push_back(p);
        }
    }

    void update(float dt) {
        totalPlayTime += dt;
        animPulseTimer += dt;

        if (screenShakeTimer > 0.0f) {
            screenShakeTimer -= dt;
        }

        // Update Ambient Stars
        for (auto& s : stars) {
            s.pos.y += s.speed * dt;
            if (s.pos.y > static_cast<float>(WINDOW_HEIGHT + 5)) {
                s.pos.y = -5.0f;
                s.pos.x = std::uniform_real_distribution<float>(0.0f, static_cast<float>(WINDOW_WIDTH))(rng);
            }
        }

        // Update Particles
        for (size_t i = 0; i < particles.size();) {
            auto& p = particles[i];
            p.lifetime -= dt;
            if (p.lifetime <= 0.0f) {
                particles[i] = particles.back();
                particles.pop_back();
            } else {
                p.pos += p.vel * dt;
                p.vel.y += 180.0f * dt;
                p.vel *= (1.0f - 1.2f * dt);
                p.rotation += p.rotSpeed * dt;
                ++i;
            }
        }

        // Update Fading Level Clear Toasts
        for (size_t i = 0; i < toasts.size();) {
            auto& t = toasts[i];
            t.lifetime -= dt;
            if (t.lifetime <= 0.0f) {
                toasts[i] = toasts.back();
                toasts.pop_back();
            } else {
                t.pos.y -= 12.0f * dt;
                ++i;
            }
        }

        if (state == PlayState::Paused || state == PlayState::GameOver) {
            return;
        }

        if (state == PlayState::LineClearing) {
            lineClearTimer -= dt;
            if (lineClearTimer <= 0.0f) {
                finalizeLineClear();
            }
            return;
        }

        // DAS / ARR Movement
        if (leftHeld && !rightHeld) {
            leftTimer += dt;
            if (leftTimer > DAS_DELAY) {
                while (leftTimer > DAS_DELAY + ARR_RATE) {
                    tryMove(-1, 0);
                    leftTimer -= ARR_RATE;
                }
            }
        }

        if (rightHeld && !leftHeld) {
            rightTimer += dt;
            if (rightTimer > DAS_DELAY) {
                while (rightTimer > DAS_DELAY + ARR_RATE) {
                    tryMove(1, 0);
                    rightTimer -= ARR_RATE;
                }
            }
        }

        // Soft Drop
        if (downHeld) {
            softDropTimer += dt;
            while (softDropTimer >= SOFT_DROP_RATE) {
                softDropTimer -= SOFT_DROP_RATE;
                if (tryMove(0, 1)) {
                    score += 1;
                }
            }
        }

        // Gravity & Lock Delay
        gravityTimer += dt;
        float gravInterval = getGravityInterval();

        if (gravityTimer >= gravInterval) {
            gravityTimer = 0.0f;
            if (!tryMove(0, 1)) {
                isGrounded = true;
            }
        }

        if (!isValidPosition(currentPiece, currentX, currentY + 1, currentRot)) {
            isGrounded = true;
            lockTimer -= dt;
            if (lockTimer <= 0.0f) {
                lockCurrentPiece();
            }
        } else {
            isGrounded = false;
            lockTimer = 0.5f;
        }
    }
} g_tetris;

// =============================================================================
// RENDERING HELPERS
// =============================================================================

void drawStylizedBlock(Renderer& renderer, float x, float y, float size, const Color& baseColor, float alpha = 1.0f, bool ghost = false) {
    if (ghost) {
        Color border = baseColor.withAlpha(static_cast<uint8_t>(170 * alpha));
        Color fill = baseColor.withAlpha(static_cast<uint8_t>(40 * alpha));
        renderer.setDrawColor(fill);
        renderer.fillRect(x + 1.0f, y + 1.0f, size - 2.0f, size - 2.0f);
        renderer.setDrawColor(border);
        renderer.drawRect(x + 1.0f, y + 1.0f, size - 2.0f, size - 2.0f);
        return;
    }

    // Outer Gutter
    renderer.setDrawColor(Color(10, 14, 22, static_cast<uint8_t>(245 * alpha)));
    renderer.fillRect(x, y, size, size);

    float b = 1.0f;
    float bw = size - 2.0f;
    float bh = size - 2.0f;

    // Face Fill
    Color col = baseColor.withAlpha(static_cast<uint8_t>(baseColor.a * alpha));
    renderer.setDrawColor(col);
    renderer.fillRect(x + b, y + b, bw, bh);

    // Top Highlight Bevel
    Color topHighlight = lighter(baseColor, 0.45f).withAlpha(static_cast<uint8_t>(240 * alpha));
    renderer.setDrawColor(topHighlight);
    renderer.fillRect(x + b, y + b, bw, 3.0f);

    // Left Highlight Bevel
    Color leftHighlight = lighter(baseColor, 0.25f).withAlpha(static_cast<uint8_t>(220 * alpha));
    renderer.setDrawColor(leftHighlight);
    renderer.fillRect(x + b, y + b, 3.0f, bh);

    // Bottom Shadow Bevel
    Color botShadow = darker(baseColor, 0.45f).withAlpha(static_cast<uint8_t>(230 * alpha));
    renderer.setDrawColor(botShadow);
    renderer.fillRect(x + b, y + b + bh - 3.0f, bw, 3.0f);

    // Right Shadow Bevel
    Color rightShadow = darker(baseColor, 0.30f).withAlpha(static_cast<uint8_t>(220 * alpha));
    renderer.setDrawColor(rightShadow);
    renderer.fillRect(x + b + bw - 3.0f, y + b, 3.0f, bh);

    // Inner Glossy Core Inset
    Color coreCol = lighter(baseColor, 0.15f).withAlpha(static_cast<uint8_t>(210 * alpha));
    renderer.setDrawColor(coreCol);
    renderer.fillRect(x + b + 5.0f, y + b + 5.0f, bw - 10.0f, bh - 10.0f);

    // Specular Reflection Pip
    Color glint = Color(255, 255, 255, static_cast<uint8_t>(190 * alpha));
    renderer.setDrawColor(glint);
    renderer.fillRect(x + b + 5.0f, y + b + 5.0f, 2.0f, 2.0f);
}

void drawPiecePreview(Renderer& renderer, PieceType type, float centerX, float centerY, float cellSize, float alpha = 1.0f) {
    if (type == PieceType::None) return;

    Color col = getPieceColor(type);
    int pIdx = static_cast<int>(type);

    int minX = 99, maxX = -99, minY = 99, maxY = -99;
    for (int i = 0; i < 4; ++i) {
        int cx = PIECE_CELLS[pIdx][0][i].x;
        int cy = PIECE_CELLS[pIdx][0][i].y;
        if (cx < minX) minX = cx;
        if (cx > maxX) maxX = cx;
        if (cy < minY) minY = cy;
        if (cy > maxY) maxY = cy;
    }

    float pieceWidth = (maxX - minX + 1) * cellSize;
    float pieceHeight = (maxY - minY + 1) * cellSize;
    float startX = centerX - pieceWidth * 0.5f;
    float startY = centerY - pieceHeight * 0.5f;

    for (int i = 0; i < 4; ++i) {
        int cx = PIECE_CELLS[pIdx][0][i].x - minX;
        int cy = PIECE_CELLS[pIdx][0][i].y - minY;
        drawStylizedBlock(renderer, startX + cx * cellSize, startY + cy * cellSize, cellSize, col, alpha);
    }
}

// =============================================================================
// MAIN ENTRY POINT & ENGINE INTEGRATION
// =============================================================================

int main(int argc, char* argv[]) {
    // 1. Initialize Boxer Engine with compact 800x720 canvas
    Engine engine;
    if (!engine.init(argc, argv, "Tetris", WINDOW_WIDTH, WINDOW_HEIGHT, "tetris.json")) {
        std::cerr << "Failed to initialize Boxer Engine!" << std::endl;
        return 1;
    }

    engine.setCustomCameraEnabled(true);

    // 2. Initialize Game World & Mechanics
    World world;
    world.bounds = Rect{0.0f, 0.0f, static_cast<float>(WINDOW_WIDTH), static_cast<float>(WINDOW_HEIGHT)};
    world.boundsEnabled = false;
    engine.world = world;

    g_tetris.init(&engine);

    // 3. Custom Input & Event Callback
    engine.onEvent = [&engine](const SDL_Event& event) {
        if (event.type == SDL_EVENT_KEY_DOWN) {
            SDL_Keycode key = event.key.key;

            if (key == SDLK_R) {
                g_tetris.resetGame();
                return;
            }

            if (key == SDLK_P || key == SDLK_ESCAPE) {
                if (g_tetris.state == PlayState::Playing) {
                    g_tetris.state = PlayState::Paused;
                } else if (g_tetris.state == PlayState::Paused) {
                    g_tetris.state = PlayState::Playing;
                }
                return;
            }

            if (g_tetris.state == PlayState::GameOver) {
                if (key == SDLK_SPACE || key == SDLK_RETURN) {
                    g_tetris.resetGame();
                }
                return;
            }

            if (g_tetris.state != PlayState::Playing) return;

            // Move Left
            if (key == SDLK_LEFT || key == SDLK_A) {
                if (!g_tetris.leftHeld) {
                    g_tetris.tryMove(-1, 0);
                    g_tetris.leftHeld = true;
                    g_tetris.leftTimer = 0.0f;
                }
            }

            // Move Right
            if (key == SDLK_RIGHT || key == SDLK_D) {
                if (!g_tetris.rightHeld) {
                    g_tetris.tryMove(1, 0);
                    g_tetris.rightHeld = true;
                    g_tetris.rightTimer = 0.0f;
                }
            }

            // Soft Drop
            if (key == SDLK_DOWN || key == SDLK_S) {
                if (!g_tetris.downHeld) {
                    g_tetris.downHeld = true;
                    g_tetris.softDropTimer = 0.0f;
                    if (g_tetris.tryMove(0, 1)) {
                        g_tetris.score += 1;
                    }
                }
            }

            // Rotate CW
            if (key == SDLK_UP || key == SDLK_W || key == SDLK_X) {
                if (!event.key.repeat) {
                    g_tetris.rotate(true);
                }
            }

            // Rotate CCW
            if (key == SDLK_Z || key == SDLK_LCTRL || key == SDLK_RCTRL) {
                if (!event.key.repeat) {
                    g_tetris.rotate(false);
                }
            }

            // Hard Drop
            if (key == SDLK_SPACE) {
                if (!event.key.repeat) {
                    g_tetris.hardDrop();
                }
            }

            // Hold Piece
            if (key == SDLK_C || key == SDLK_LSHIFT || key == SDLK_RSHIFT || key == SDLK_H) {
                if (!event.key.repeat) {
                    g_tetris.holdCurrent();
                }
            }

        } else if (event.type == SDL_EVENT_KEY_UP) {
            SDL_Keycode key = event.key.key;
            if (key == SDLK_LEFT || key == SDLK_A) {
                g_tetris.leftHeld = false;
            }
            if (key == SDLK_RIGHT || key == SDLK_D) {
                g_tetris.rightHeld = false;
            }
            if (key == SDLK_DOWN || key == SDLK_S) {
                g_tetris.downHeld = false;
            }
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            if (g_tetris.state == PlayState::GameOver) {
                g_tetris.resetGame();
            }
        }
    };

    // 4. Custom Game Update Callback
    engine.onUpdate = [](float dt) {
        g_tetris.update(dt);
    };

    // 5. Custom Renderer Callback
    engine.onRender = [](Renderer& renderer) {
        renderer.resetCamera();

        Vec2 shake{0.0f, 0.0f};
        if (g_tetris.screenShakeTimer > 0.0f) {
            float phase = g_tetris.screenShakeTimer * 70.0f;
            float factor = g_tetris.screenShakeTimer / 0.2f;
            shake.x = std::sin(phase) * g_tetris.screenShakeMagnitude * factor;
            shake.y = std::cos(phase * 1.3f) * g_tetris.screenShakeMagnitude * factor;
        }

        // =====================================================================
        // 5a. Ambient Space Cosmos & Background
        // =====================================================================
        for (const auto& s : g_tetris.stars) {
            float twinkle = s.brightness * (0.65f + 0.35f * std::sin(g_tetris.animPulseTimer * s.twinkleSpeed));
            uint8_t alpha = static_cast<uint8_t>(std::clamp(twinkle * 255.0f, 40.0f, 255.0f));
            renderer.setDrawColor(Color(180, 220, 255, alpha));
            renderer.fillCircle(s.pos.x, s.pos.y, s.radius, 8);
        }

        // Cyber tech gridlines
        renderer.setDrawColor(Color(26, 36, 52, 45));
        for (float x = 0.0f; x <= static_cast<float>(WINDOW_WIDTH); x += 40.0f) {
            renderer.drawLine(x, 0.0f, x, static_cast<float>(WINDOW_HEIGHT));
        }
        for (float y = 0.0f; y <= static_cast<float>(WINDOW_HEIGHT); y += 40.0f) {
            renderer.drawLine(0.0f, y, static_cast<float>(WINDOW_WIDTH), y);
        }

        // =====================================================================
        // 5b. Tetris Matrix (The Main Playfield)
        // =====================================================================
        float curBoardX = BOARD_X + shake.x;
        float curBoardY = BOARD_Y + shake.y;

        // Dark Glass Matrix Backdrop
        renderer.setDrawColor(Color(10, 14, 22, 240));
        renderer.fillRect(curBoardX, curBoardY, BOARD_W, BOARD_H);

        // Matrix Grid Lines
        renderer.setDrawColor(Color(28, 38, 56, 110));
        for (int c = 1; c < BOARD_COLS; ++c) {
            float lx = curBoardX + c * CELL_SIZE;
            renderer.drawLine(lx, curBoardY, lx, curBoardY + BOARD_H);
        }
        for (int r = 1; r < VISIBLE_ROWS; ++r) {
            float ly = curBoardY + r * CELL_SIZE;
            renderer.drawLine(curBoardX, ly, curBoardX + BOARD_W, ly);
        }

        // Skyline Warning Zone (Subtle red tint on rows 0-2 if danger)
        renderer.setDrawColor(Color(255, 50, 50, 15));
        renderer.fillRect(curBoardX, curBoardY, BOARD_W, 3 * CELL_SIZE);

        // Render Settled Minos on Board
        for (int r = FIRST_VISIBLE_ROW; r < BOARD_ROWS; ++r) {
            int drawRow = r - FIRST_VISIBLE_ROW;

            bool isClearing = false;
            for (int cr : g_tetris.clearedRows) {
                if (cr == r) { isClearing = true; break; }
            }

            for (int c = 0; c < BOARD_COLS; ++c) {
                PieceType pt = g_tetris.grid[r][c];
                if (pt != PieceType::None) {
                    float bx = curBoardX + c * CELL_SIZE;
                    float by = curBoardY + drawRow * CELL_SIZE;

                    if (isClearing) {
                        float prog = g_tetris.lineClearTimer / g_tetris.LINE_CLEAR_DURATION;
                        Color flashCol = Color(255, 255, 255).lerp(getPieceColor(pt), 1.0f - prog);
                        drawStylizedBlock(renderer, bx, by, CELL_SIZE, flashCol, prog);
                    } else {
                        drawStylizedBlock(renderer, bx, by, CELL_SIZE, getPieceColor(pt));
                    }
                }
            }
        }

        // Render Ghost (Shadow) Tetromino
        if (g_tetris.state == PlayState::Playing && g_tetris.currentPiece != PieceType::None) {
            int ghostDrop = g_tetris.calculateDropDistance();
            int ghostY = g_tetris.currentY + ghostDrop;
            Color pCol = getPieceColor(g_tetris.currentPiece);

            for (int i = 0; i < 4; ++i) {
                int cx = g_tetris.currentX + PIECE_CELLS[static_cast<int>(g_tetris.currentPiece)][g_tetris.currentRot][i].x;
                int cy = ghostY + PIECE_CELLS[static_cast<int>(g_tetris.currentPiece)][g_tetris.currentRot][i].y;
                if (cy >= FIRST_VISIBLE_ROW && cy < BOARD_ROWS) {
                    float bx = curBoardX + cx * CELL_SIZE;
                    float by = curBoardY + (cy - FIRST_VISIBLE_ROW) * CELL_SIZE;
                    drawStylizedBlock(renderer, bx, by, CELL_SIZE, pCol, 0.85f, true);
                }
            }
        }

        // Render Active Falling Tetromino
        if (g_tetris.state == PlayState::Playing && g_tetris.currentPiece != PieceType::None) {
            Color pCol = getPieceColor(g_tetris.currentPiece);

            if (g_tetris.isGrounded) {
                float pulse = 0.5f + 0.5f * std::sin(g_tetris.animPulseTimer * 28.0f);
                pCol = pCol.lerp(Color(255, 255, 255), 0.35f * pulse);
            }

            for (int i = 0; i < 4; ++i) {
                int cx = g_tetris.currentX + PIECE_CELLS[static_cast<int>(g_tetris.currentPiece)][g_tetris.currentRot][i].x;
                int cy = g_tetris.currentY + PIECE_CELLS[static_cast<int>(g_tetris.currentPiece)][g_tetris.currentRot][i].y;
                if (cy >= FIRST_VISIBLE_ROW && cy < BOARD_ROWS) {
                    float bx = curBoardX + cx * CELL_SIZE;
                    float by = curBoardY + (cy - FIRST_VISIBLE_ROW) * CELL_SIZE;
                    drawStylizedBlock(renderer, bx, by, CELL_SIZE, pCol);
                }
            }
        }

        // Matrix Frame & Outer Neon Bevel
        renderer.setDrawColor(Color(65, 100, 160, 240));
        renderer.drawRect(curBoardX, curBoardY, BOARD_W, BOARD_H);
        renderer.setDrawColor(Color(0, 220, 255, 80));
        renderer.drawRect(curBoardX - 2.0f, curBoardY - 2.0f, BOARD_W + 4.0f, BOARD_H + 4.0f);

        // Matrix Corner Tech Brackets
        renderer.setDrawColor(Color(0, 240, 255));
        float bracketLen = 14.0f;
        // Top-Left
        renderer.drawLine(curBoardX - 3.0f, curBoardY - 3.0f, curBoardX - 3.0f + bracketLen, curBoardY - 3.0f);
        renderer.drawLine(curBoardX - 3.0f, curBoardY - 3.0f, curBoardX - 3.0f, curBoardY - 3.0f + bracketLen);
        // Top-Right
        renderer.drawLine(curBoardX + BOARD_W + 3.0f, curBoardY - 3.0f, curBoardX + BOARD_W + 3.0f - bracketLen, curBoardY - 3.0f);
        renderer.drawLine(curBoardX + BOARD_W + 3.0f, curBoardY - 3.0f, curBoardX + BOARD_W + 3.0f, curBoardY - 3.0f + bracketLen);
        // Bottom-Left
        renderer.drawLine(curBoardX - 3.0f, curBoardY + BOARD_H + 3.0f, curBoardX - 3.0f + bracketLen, curBoardY + BOARD_H + 3.0f);
        renderer.drawLine(curBoardX - 3.0f, curBoardY + BOARD_H + 3.0f, curBoardX - 3.0f, curBoardY + BOARD_H + 3.0f - bracketLen);
        // Bottom-Right
        renderer.drawLine(curBoardX + BOARD_W + 3.0f, curBoardY + BOARD_H + 3.0f, curBoardX + BOARD_W + 3.0f - bracketLen, curBoardY + BOARD_H + 3.0f);
        renderer.drawLine(curBoardX + BOARD_W + 3.0f, curBoardY + BOARD_H + 3.0f, curBoardX + BOARD_W + 3.0f, curBoardY + BOARD_H + 3.0f - bracketLen);

        // =====================================================================
        // 5c. Right Side Panels (NEXT PIECE & STATS / TELEMETRY)
        // =====================================================================

        // 1. NEXT PIECE BOX (y: 80 to 210, height: 130) - Only shows the single next piece
        renderer.setDrawColor(Color(16, 22, 34, 230));
        renderer.fillRect(RIGHT_X, 80.0f, RIGHT_W, 130.0f);
        renderer.setDrawColor(Color(45, 75, 115, 220));
        renderer.drawRect(RIGHT_X, 80.0f, RIGHT_W, 130.0f);

        renderer.setDrawColor(Color(0, 230, 255));
        renderer.drawDebugText("--- NEXT ---", RIGHT_X + 115.0f, 92.0f, 0.95f);

        // Only display the immediate single next tetromino
        if (!g_tetris.pieceQueue.empty()) {
            PieceType np = g_tetris.pieceQueue.front();
            drawPiecePreview(renderer, np, RIGHT_X + RIGHT_W * 0.5f, 155.0f, 24.0f, 1.0f);
        }

        // 2. STATS & TELEMETRY BOX (y: 230 to 640, height: 410)
        renderer.setDrawColor(Color(16, 22, 34, 230));
        renderer.fillRect(RIGHT_X, 230.0f, RIGHT_W, 410.0f);
        renderer.setDrawColor(Color(45, 75, 115, 220));
        renderer.drawRect(RIGHT_X, 230.0f, RIGHT_W, 410.0f);

        renderer.setDrawColor(Color(140, 195, 255));
        renderer.drawDebugText("--- STATS & TELEMETRY ---", RIGHT_X + 68.0f, 244.0f, 0.90f);

        // Current Score
        renderer.setDrawColor(Color(130, 185, 245, 220));
        renderer.drawDebugText("CURRENT SCORE", RIGHT_X + 24.0f, 274.0f, 0.85f);
        renderer.setDrawColor(Color(255, 255, 255));
        renderer.drawDebugText(formatScore(g_tetris.score), RIGHT_X + 24.0f, 294.0f, 1.35f);

        // High Score
        renderer.setDrawColor(Color(245, 205, 75, 220));
        renderer.drawDebugText("HIGH SCORE", RIGHT_X + 185.0f, 274.0f, 0.85f);
        renderer.setDrawColor(Color(255, 225, 95));
        renderer.drawDebugText(formatScore(g_tetris.highScore), RIGHT_X + 185.0f, 294.0f, 1.25f);

        // Level & Lines Cleared
        renderer.setDrawColor(Color(140, 195, 255, 220));
        renderer.drawDebugText("LEVEL", RIGHT_X + 24.0f, 340.0f, 0.85f);
        renderer.setDrawColor(Color(50, 230, 130));
        renderer.drawDebugText(std::to_string(g_tetris.level), RIGHT_X + 24.0f, 360.0f, 1.30f);

        renderer.setDrawColor(Color(140, 195, 255, 220));
        renderer.drawDebugText("LINES CLEARED", RIGHT_X + 110.0f, 340.0f, 0.85f);
        renderer.setDrawColor(Color(0, 230, 255));
        renderer.drawDebugText(std::to_string(g_tetris.linesCleared), RIGHT_X + 110.0f, 360.0f, 1.30f);

        // TIME PLAYED Display
        int playSec = static_cast<int>(g_tetris.totalPlayTime);
        std::ostringstream timeStr;
        timeStr << std::setfill('0') << std::setw(2) << (playSec / 60) << ":"
                << std::setfill('0') << std::setw(2) << (playSec % 60);

        renderer.setDrawColor(Color(140, 195, 255, 220));
        renderer.drawDebugText("TIME PLAYED", RIGHT_X + 215.0f, 340.0f, 0.85f);
        renderer.setDrawColor(Color(255, 240, 95));
        renderer.drawDebugText(timeStr.str(), RIGHT_X + 215.0f, 360.0f, 1.30f);

        // Level Up Progress Bar
        int linesToNext = 10 - (g_tetris.linesCleared % 10);
        float progress = static_cast<float>(10 - linesToNext) / 10.0f;
        float barX = RIGHT_X + 24.0f;
        float barY = 422.0f;
        float barW = RIGHT_W - 48.0f;
        float barH = 10.0f;

        renderer.setDrawColor(Color(180, 205, 235, 220));
        renderer.drawDebugText("NEXT LEVEL PROGRESS (" + std::to_string(linesToNext) + " LINES REMAIN)", barX, barY - 14.0f, 0.72f);

        renderer.setDrawColor(Color(26, 36, 52, 240));
        renderer.fillRect(barX, barY, barW, barH);
        renderer.setDrawColor(Color(50, 220, 120));
        renderer.fillRect(barX, barY, barW * progress, barH);
        renderer.setDrawColor(Color(65, 100, 150));
        renderer.drawRect(barX, barY, barW, barH);

        // Secondary Stats (Pieces Dropped, PPM, Tetrises, Streaks)
        float mins = std::max(0.01f, g_tetris.totalPlayTime / 60.0f);
        int ppm = static_cast<int>(g_tetris.totalPiecesPlaced / mins);

        renderer.setDrawColor(Color(180, 200, 225, 220));
        renderer.drawDebugText("Pieces Dropped: " + std::to_string(g_tetris.totalPiecesPlaced) +
                               "  (" + std::to_string(ppm) + " /min)", barX, 456.0f, 0.80f);

        renderer.setDrawColor(Color(180, 200, 225, 220));
        renderer.drawDebugText("Tetrises: " + std::to_string(g_tetris.tetrises) +
                               "  |  Max Streak: x" + std::to_string(g_tetris.maxCombo), barX, 482.0f, 0.80f);

        renderer.setDrawColor(Color(180, 200, 225, 220));
        renderer.drawDebugText("Singles: " + std::to_string(g_tetris.singles) +
                               " | Doubles: " + std::to_string(g_tetris.doubles) +
                               " | Triples: " + std::to_string(g_tetris.triples), barX, 508.0f, 0.78f);

        // Active Status Multipliers
        float statusY = 548.0f;
        if (g_tetris.backToBackActive) {
            renderer.setDrawColor(Color(255, 110, 230));
            renderer.drawDebugText("[BACK-TO-BACK BONUS 1.5x ACTIVE!]", barX, statusY, 0.80f);
            statusY += 22.0f;
        }
        if (g_tetris.comboCount > 1) {
            renderer.setDrawColor(Color(255, 160, 40));
            renderer.drawDebugText("[ACTIVE STREAK: COMBO x" + std::to_string(g_tetris.comboCount) + "]", barX, statusY, 0.80f);
            statusY += 22.0f;
        }


        // =====================================================================
        // 5d. Particle FX
        // =====================================================================
        for (const auto& p : g_tetris.particles) {
            float alphaProg = std::clamp(p.lifetime / p.maxLifetime, 0.0f, 1.0f);
            Color pCol = p.color.withAlpha(static_cast<uint8_t>(p.color.a * alphaProg));
            renderer.setDrawColor(pCol);
            renderer.fillRect(p.pos.x - p.size * 0.5f, p.pos.y - p.size * 0.5f, p.size, p.size);
        }

        // =====================================================================
        // 5e. Toast Banner Overlays (Only shown when a level is cleared)
        // =====================================================================
        for (const auto& t : g_tetris.toasts) {
            float alphaProg = std::clamp(t.lifetime / t.maxLifetime, 0.0f, 1.0f);
            float popScale = t.scale * (1.0f + 0.12f * (1.0f - alphaProg));

            float boxW = 260.0f * popScale;
            float boxH = 52.0f * popScale;
            float bx = t.pos.x - boxW * 0.5f;
            float by = t.pos.y - boxH * 0.5f;

            renderer.setDrawColor(Color(14, 20, 32, static_cast<uint8_t>(220 * alphaProg)));
            renderer.fillRect(bx, by, boxW, boxH);
            renderer.setDrawColor(t.color.withAlpha(static_cast<uint8_t>(240 * alphaProg)));
            renderer.drawRect(bx, by, boxW, boxH);

            renderer.drawDebugText(t.title, bx + 18.0f * popScale, by + 10.0f * popScale, 1.08f * popScale);
            renderer.setDrawColor(Color(255, 255, 255, static_cast<uint8_t>(230 * alphaProg)));
            renderer.drawDebugText(t.subtitle, bx + 18.0f * popScale, by + 29.0f * popScale, 0.85f * popScale);
        }

        // =====================================================================
        // 5f. Game Over Modal Overlay
        // =====================================================================
        if (g_tetris.state == PlayState::GameOver) {
            renderer.setDrawColor(Color(6, 10, 18, 225));
            renderer.fillRect(0.0f, 0.0f, static_cast<float>(WINDOW_WIDTH), static_cast<float>(WINDOW_HEIGHT));

            float cardW = 540.0f;
            float cardH = 340.0f;
            float cardX = (WINDOW_WIDTH - cardW) * 0.5f;
            float cardY = (WINDOW_HEIGHT - cardH) * 0.5f;

            renderer.setDrawColor(Color(16, 22, 36, 250));
            renderer.fillRect(cardX, cardY, cardW, cardH);
            renderer.setDrawColor(Color(255, 60, 60, 240));
            renderer.drawRect(cardX, cardY, cardW, cardH);
            renderer.setDrawColor(Color(255, 120, 120, 100));
            renderer.drawRect(cardX + 3.0f, cardY + 3.0f, cardW - 6.0f, cardH - 6.0f);

            renderer.setDrawColor(Color(255, 65, 65));
            renderer.drawDebugText("G A M E   O V E R", cardX + 150.0f, cardY + 32.0f, 1.85f);

            renderer.setDrawColor(Color(200, 220, 245));
            renderer.drawDebugText("FINAL SCORE:", cardX + 100.0f, cardY + 95.0f, 1.05f);
            renderer.setDrawColor(Color(255, 255, 255));
            renderer.drawDebugText(formatScore(g_tetris.score), cardX + 260.0f, cardY + 95.0f, 1.25f);

            renderer.setDrawColor(Color(245, 205, 75));
            renderer.drawDebugText("HIGH SCORE:", cardX + 100.0f, cardY + 130.0f, 1.05f);
            renderer.drawDebugText(formatScore(g_tetris.highScore), cardX + 260.0f, cardY + 130.0f, 1.15f);

            renderer.setDrawColor(Color(120, 220, 255));
            renderer.drawDebugText("LEVEL REACHED:", cardX + 100.0f, cardY + 165.0f, 1.05f);
            renderer.setDrawColor(Color(50, 240, 140));
            renderer.drawDebugText(std::to_string(g_tetris.level), cardX + 260.0f, cardY + 165.0f, 1.15f);

            renderer.setDrawColor(Color(120, 220, 255));
            renderer.drawDebugText("LINES CLEARED:", cardX + 100.0f, cardY + 200.0f, 1.05f);
            renderer.setDrawColor(Color(0, 235, 255));
            renderer.drawDebugText(std::to_string(g_tetris.linesCleared), cardX + 260.0f, cardY + 200.0f, 1.15f);

            renderer.setDrawColor(Color(200, 220, 245));
            renderer.drawDebugText("TIME PLAYED:", cardX + 100.0f, cardY + 235.0f, 1.05f);
            renderer.setDrawColor(Color(255, 240, 95));
            renderer.drawDebugText(timeStr.str(), cardX + 260.0f, cardY + 235.0f, 1.15f);

            float pulse = 0.5f + 0.5f * std::sin(g_tetris.animPulseTimer * 6.0f);
            renderer.setDrawColor(Color(static_cast<uint8_t>(255 * pulse), 235, static_cast<uint8_t>(90 * pulse), 255));
            renderer.drawDebugText("--- PRESS [SPACE] OR [R] TO PLAY AGAIN ---", cardX + 65.0f, cardY + 285.0f, 1.05f);
        }

        // =====================================================================
        // 5g. Pause Modal Overlay
        // =====================================================================
        if (g_tetris.state == PlayState::Paused) {
            renderer.setDrawColor(Color(8, 12, 22, 190));
            renderer.fillRect(0.0f, 0.0f, static_cast<float>(WINDOW_WIDTH), static_cast<float>(WINDOW_HEIGHT));

            float cardW = 440.0f;
            float cardH = 140.0f;
            float cardX = (WINDOW_WIDTH - cardW) * 0.5f;
            float cardY = (WINDOW_HEIGHT - cardH) * 0.5f;

            renderer.setDrawColor(Color(18, 26, 42, 245));
            renderer.fillRect(cardX, cardY, cardW, cardH);
            renderer.setDrawColor(Color(255, 205, 50, 240));
            renderer.drawRect(cardX, cardY, cardW, cardH);

            renderer.setDrawColor(Color(255, 215, 60));
            renderer.drawDebugText("P A U S E D", cardX + 140.0f, cardY + 35.0f, 1.75f);

            renderer.setDrawColor(Color(180, 215, 245));
            renderer.drawDebugText("PRESS [P] OR [ESC] TO RESUME", cardX + 90.0f, cardY + 85.0f, 1.0f);
        }
    };

    // 6. Reset Hook
    engine.onReset = []() {
        g_tetris.resetGame();
    };

    // 7. Run Engine Game Loop
    engine.run();
    return 0;
}
