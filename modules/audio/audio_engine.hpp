#pragma once

#include "../math/vec2.hpp"
#include <SDL3/SDL.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <cstdint>

namespace Boxer {

enum class SynthSoundType {
    Click,     // Soft UI click
    Select,    // Chime blip
    Jump,      // Rising pitch slide
    Explosion, // White noise burst with decay
    Coin,      // Dual-tone high chime
    Laser,     // Downward sweep
    Hit,       // Low punch thump
    Bounce     // Rubbery bounce sweep
};

struct SoundBuffer {
    std::vector<float> samples; // Normalized 48kHz mono float samples
    int sampleRate = 48000;
};

struct AudioListener {
    Vec2 position = {0.0f, 0.0f};
    float hearingRadius = 900.0f; // Distance where sound attenuates to zero
    float panRadius = 450.0f;     // Horizontal distance for full left/right stereo pan
};

class AudioEngine {
public:
    AudioEngine() = default;
    ~AudioEngine();

    bool init();
    void shutdown();
    [[nodiscard]] bool isInitialized() const { return m_initialized; }

    // Listener Configuration for 2D Positional Audio
    void setListener(const Vec2& position, float hearingRadius = 900.0f, float panRadius = 450.0f);
    [[nodiscard]] const AudioListener& getListener() const { return m_listener; }

    // Non-Directional (Global) Sound Effects
    bool loadWAV(const std::string& name, const std::string& filepath);
    void playSound(const std::string& name, float volume = 1.0f);
    void playSynth(SynthSoundType type, float volume = 1.0f);

    // Directional (2D Positional / Spatial) Sound Effects
    void playSpatialSound(const std::string& name, const Vec2& worldPos, float volume = 1.0f);
    void playSpatialSynth(SynthSoundType type, const Vec2& worldPos, float volume = 1.0f);

    // Background Music (Streaming & Looping)
    bool playMusic(const std::string& filepath, bool loop = true, float volume = 0.7f);
    void stopMusic();
    void pauseMusic();
    void resumeMusic();
    [[nodiscard]] bool isMusicPlaying() const;
    [[nodiscard]] const std::string& getCurrentMusicPath() const { return m_currentMusicPath; }

    // Volume Controls [0.0 .. 1.0]
    void setMasterVolume(float vol);
    void setSoundVolume(float vol);
    void setMusicVolume(float vol);
    [[nodiscard]] float getMasterVolume() const { return m_masterVolume; }
    [[nodiscard]] float getSoundVolume() const { return m_soundVolume; }
    [[nodiscard]] float getMusicVolume() const { return m_musicVolume; }

    // Audio mixing and streaming pump
    void update();

private:
    struct ActiveVoice {
        const SoundBuffer* buffer = nullptr;
        size_t playbackIndex = 0;
        float gainLeft = 1.0f;
        float gainRight = 1.0f;
        bool isPlaying = true;
        bool isMusic = false;
        bool loop = false;
    };

    void computeSpatialGains(const Vec2& worldPos, float baseVolume, float& outLeft, float& outRight) const;
    SoundBuffer generateSynth(SynthSoundType type);

    bool m_initialized = false;
    SDL_AudioStream* m_stream = nullptr;
    AudioListener m_listener;
    float m_masterVolume = 1.0f;
    float m_soundVolume = 1.0f;
    float m_musicVolume = 0.7f;
    bool m_musicPaused = false;
    std::string m_currentMusicPath;

    std::vector<ActiveVoice> m_activeVoices;
    std::unordered_map<std::string, SoundBuffer> m_sounds;
    std::unordered_map<int, SoundBuffer> m_synthCache;
    SoundBuffer m_musicBuffer;
};

} // namespace Boxer
