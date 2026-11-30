#include "audio_engine.hpp"
#include <cmath>
#include <algorithm>
#include <random>
#include <iostream>

namespace Boxer {

AudioEngine::~AudioEngine() {
    shutdown();
}

bool AudioEngine::init() {
    if (m_initialized) return true;

    if (!SDL_Init(SDL_INIT_AUDIO)) {
        std::cerr << "AudioEngine: Failed to initialize SDL audio: " << SDL_GetError() << std::endl;
        return false;
    }

    SDL_AudioSpec spec;
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = 48000;

    m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!m_stream) {
        std::cerr << "AudioEngine: Failed to open audio device stream: " << SDL_GetError() << std::endl;
        return false;
    }

    SDL_ResumeAudioStreamDevice(m_stream);
    m_initialized = true;
    return true;
}

void AudioEngine::shutdown() {
    if (!m_initialized) return;

    if (m_stream) {
        SDL_DestroyAudioStream(m_stream);
        m_stream = nullptr;
    }

    m_activeVoices.clear();
    m_sounds.clear();
    m_synthCache.clear();
    m_initialized = false;
}

void AudioEngine::setListener(const Vec2& position, float hearingRadius, float panRadius) {
    m_listener.position = position;
    m_listener.hearingRadius = std::max(50.0f, hearingRadius);
    m_listener.panRadius = std::max(50.0f, panRadius);
}

void AudioEngine::computeSpatialGains(const Vec2& worldPos, float baseVolume, float& outLeft, float& outRight) const {
    Vec2 diff = worldPos - m_listener.position;
    float dist = diff.length();

    // Distance attenuation: quadratic smooth falloff to 0 at hearingRadius
    float hRad = m_listener.hearingRadius;
    float att = std::clamp(1.0f - (dist / hRad), 0.0f, 1.0f);
    att = att * att;

    // Stereo panning based on horizontal offset
    float pRad = m_listener.panRadius;
    float pan = std::clamp(diff.x / pRad, -1.0f, 1.0f);

    // Constant-power panning
    float angle = (pan + 1.0f) * 0.25f * 3.14159265358979323846f;
    float panL = std::cos(angle);
    float panR = std::sin(angle);

    outLeft = baseVolume * m_soundVolume * m_masterVolume * att * panL;
    outRight = baseVolume * m_soundVolume * m_masterVolume * att * panR;
}

bool AudioEngine::loadWAV(const std::string& name, const std::string& filepath) {
    SDL_AudioSpec wavSpec;
    Uint8* wavData = nullptr;
    Uint32 wavLen = 0;

    if (!SDL_LoadWAV(filepath.c_str(), &wavSpec, &wavData, &wavLen)) {
        std::cerr << "AudioEngine: Failed to load WAV: " << filepath << " (" << SDL_GetError() << ")" << std::endl;
        return false;
    }

    SDL_AudioSpec targetSpec;
    targetSpec.format = SDL_AUDIO_F32;
    targetSpec.channels = 1;
    targetSpec.freq = 48000;

    SDL_AudioStream* convStream = SDL_CreateAudioStream(&wavSpec, &targetSpec);
    if (!convStream) {
        SDL_free(wavData);
        return false;
    }

    SDL_PutAudioStreamData(convStream, wavData, wavLen);
    SDL_FlushAudioStream(convStream);
    SDL_free(wavData);

    int available = SDL_GetAudioStreamAvailable(convStream);
    if (available > 0) {
        SoundBuffer buf;
        buf.sampleRate = 48000;
        buf.samples.resize(available / sizeof(float));
        SDL_GetAudioStreamData(convStream, buf.samples.data(), available);
        m_sounds[name] = std::move(buf);
    }
    SDL_DestroyAudioStream(convStream);
    return true;
}

void AudioEngine::playSound(const std::string& name, float volume) {
    if (!m_initialized) init();
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || it->second.samples.empty()) return;

    ActiveVoice voice;
    voice.buffer = &it->second;
    voice.playbackIndex = 0;
    float gain = volume * m_soundVolume * m_masterVolume;
    voice.gainLeft = gain;
    voice.gainRight = gain;
    voice.isPlaying = true;
    voice.isMusic = false;
    voice.loop = false;
    m_activeVoices.push_back(voice);
}

void AudioEngine::playSynth(SynthSoundType type, float volume) {
    if (!m_initialized) init();

    int key = static_cast<int>(type);
    if (m_synthCache.find(key) == m_synthCache.end()) {
        m_synthCache[key] = generateSynth(type);
    }

    const auto& buf = m_synthCache[key];
    if (buf.samples.empty()) return;

    ActiveVoice voice;
    voice.buffer = &buf;
    voice.playbackIndex = 0;
    float gain = volume * m_soundVolume * m_masterVolume;
    voice.gainLeft = gain;
    voice.gainRight = gain;
    voice.isPlaying = true;
    voice.isMusic = false;
    voice.loop = false;
    m_activeVoices.push_back(voice);
}

void AudioEngine::playSpatialSound(const std::string& name, const Vec2& worldPos, float volume) {
    if (!m_initialized) init();
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || it->second.samples.empty()) return;

    float gainL = 0.0f, gainR = 0.0f;
    computeSpatialGains(worldPos, volume, gainL, gainR);
    if (gainL <= 0.001f && gainR <= 0.001f) return; // Out of hearing range

    ActiveVoice voice;
    voice.buffer = &it->second;
    voice.playbackIndex = 0;
    voice.gainLeft = gainL;
    voice.gainRight = gainR;
    voice.isPlaying = true;
    voice.isMusic = false;
    voice.loop = false;
    m_activeVoices.push_back(voice);
}

void AudioEngine::playSpatialSynth(SynthSoundType type, const Vec2& worldPos, float volume) {
    if (!m_initialized) init();

    int key = static_cast<int>(type);
    if (m_synthCache.find(key) == m_synthCache.end()) {
        m_synthCache[key] = generateSynth(type);
    }

    const auto& buf = m_synthCache[key];
    if (buf.samples.empty()) return;

    float gainL = 0.0f, gainR = 0.0f;
    computeSpatialGains(worldPos, volume, gainL, gainR);
    if (gainL <= 0.001f && gainR <= 0.001f) return;

    ActiveVoice voice;
    voice.buffer = &buf;
    voice.playbackIndex = 0;
    voice.gainLeft = gainL;
    voice.gainRight = gainR;
    voice.isPlaying = true;
    voice.isMusic = false;
    voice.loop = false;
    m_activeVoices.push_back(voice);
}

bool AudioEngine::playMusic(const std::string& filepath, bool loop, float volume) {
    if (!m_initialized) init();

    // Stop existing music voice
    stopMusic();

    m_currentMusicPath = filepath;
    m_musicVolume = std::clamp(volume, 0.0f, 1.0f);
    m_musicPaused = false;

    // Load music WAV into m_musicBuffer
    SDL_AudioSpec wavSpec;
    Uint8* wavData = nullptr;
    Uint32 wavLen = 0;

    if (!SDL_LoadWAV(filepath.c_str(), &wavSpec, &wavData, &wavLen)) {
        return false;
    }

    SDL_AudioSpec targetSpec;
    targetSpec.format = SDL_AUDIO_F32;
    targetSpec.channels = 1;
    targetSpec.freq = 48000;

    SDL_AudioStream* convStream = SDL_CreateAudioStream(&wavSpec, &targetSpec);
    if (!convStream) {
        SDL_free(wavData);
        return false;
    }

    SDL_PutAudioStreamData(convStream, wavData, wavLen);
    SDL_FlushAudioStream(convStream);
    SDL_free(wavData);

    int available = SDL_GetAudioStreamAvailable(convStream);
    if (available > 0) {
        m_musicBuffer.sampleRate = 48000;
        m_musicBuffer.samples.resize(available / sizeof(float));
        SDL_GetAudioStreamData(convStream, m_musicBuffer.samples.data(), available);

        ActiveVoice voice;
        voice.buffer = &m_musicBuffer;
        voice.playbackIndex = 0;
        float gain = m_musicVolume * m_masterVolume;
        voice.gainLeft = gain;
        voice.gainRight = gain;
        voice.isPlaying = true;
        voice.isMusic = true;
        voice.loop = loop;
        m_activeVoices.push_back(voice);
    }
    SDL_DestroyAudioStream(convStream);
    return true;
}

void AudioEngine::stopMusic() {
    m_currentMusicPath.clear();
    m_musicPaused = false;
    m_activeVoices.erase(
        std::remove_if(m_activeVoices.begin(), m_activeVoices.end(), [](const ActiveVoice& v) {
            return v.isMusic;
        }),
        m_activeVoices.end()
    );
}

void AudioEngine::pauseMusic() {
    m_musicPaused = true;
}

void AudioEngine::resumeMusic() {
    m_musicPaused = false;
}

bool AudioEngine::isMusicPlaying() const {
    if (m_musicPaused) return false;
    for (const auto& v : m_activeVoices) {
        if (v.isMusic && v.isPlaying) return true;
    }
    return false;
}

void AudioEngine::setMasterVolume(float vol) {
    m_masterVolume = std::clamp(vol, 0.0f, 1.0f);
}

void AudioEngine::setSoundVolume(float vol) {
    m_soundVolume = std::clamp(vol, 0.0f, 1.0f);
}

void AudioEngine::setMusicVolume(float vol) {
    m_musicVolume = std::clamp(vol, 0.0f, 1.0f);
}

void AudioEngine::update() {
    if (!m_initialized || !m_stream) return;

    // Check how much buffered audio SDL currently holds
    int availableBytes = SDL_GetAudioStreamAvailable(m_stream);
    // Maintain about 80ms of audio buffer (48000 * 2 channels * sizeof(float) * 0.08 ~ 30720 bytes)
    constexpr int targetBufferBytes = 30720;
    if (availableBytes >= targetBufferBytes) {
        return;
    }

    constexpr int framesToMix = 1024;
    std::vector<float> mixBuffer(framesToMix * 2, 0.0f); // Interleaved stereo

    for (auto& voice : m_activeVoices) {
        if (!voice.isPlaying || !voice.buffer) continue;
        if (voice.isMusic && m_musicPaused) continue;

        const auto& samples = voice.buffer->samples;
        size_t totalSamples = samples.size();

        float curGainL = voice.gainLeft;
        float curGainR = voice.gainRight;
        if (voice.isMusic) {
            curGainL = m_musicVolume * m_masterVolume;
            curGainR = m_musicVolume * m_masterVolume;
        }

        for (int f = 0; f < framesToMix; ++f) {
            if (voice.playbackIndex >= totalSamples) {
                if (voice.loop) {
                    voice.playbackIndex = 0;
                } else {
                    voice.isPlaying = false;
                    break;
                }
            }

            float sample = samples[voice.playbackIndex++];
            mixBuffer[f * 2 + 0] += sample * curGainL;
            mixBuffer[f * 2 + 1] += sample * curGainR;
        }
    }

    // Remove dead voices
    m_activeVoices.erase(
        std::remove_if(m_activeVoices.begin(), m_activeVoices.end(), [](const ActiveVoice& v) {
            return !v.isPlaying;
        }),
        m_activeVoices.end()
    );

    // Soft-clamping / limiter to avoid digital distortion
    for (float& s : mixBuffer) {
        s = std::tanh(s);
    }

    SDL_PutAudioStreamData(m_stream, mixBuffer.data(), static_cast<int>(mixBuffer.size() * sizeof(float)));
}

// =============================================================================
// Mathematical Procedural Sound Synthesis
// =============================================================================

SoundBuffer AudioEngine::generateSynth(SynthSoundType type) {
    SoundBuffer buf;
    buf.sampleRate = 48000;
    const float sr = 48000.0f;
    constexpr float pi2 = 6.28318530717958647692f;

    switch (type) {
        case SynthSoundType::Click: {
            // Short 10ms click (sine wave with steep exponential decay)
            int count = static_cast<int>(sr * 0.012f);
            buf.samples.resize(count);
            for (int i = 0; i < count; ++i) {
                float t = static_cast<float>(i) / sr;
                float env = std::exp(-t * 400.0f);
                buf.samples[i] = std::sin(t * 1400.0f * pi2) * env * 0.6f;
            }
            break;
        }

        case SynthSoundType::Select: {
            // 40ms pleasant chirp
            int count = static_cast<int>(sr * 0.045f);
            buf.samples.resize(count);
            for (int i = 0; i < count; ++i) {
                float t = static_cast<float>(i) / sr;
                float progress = static_cast<float>(i) / count;
                float freq = 880.0f + 880.0f * progress;
                float env = std::sin(progress * 3.14159f);
                buf.samples[i] = std::sin(t * freq * pi2) * env * 0.5f;
            }
            break;
        }

        case SynthSoundType::Jump: {
            // 160ms rising slide
            int count = static_cast<int>(sr * 0.16f);
            buf.samples.resize(count);
            float phase = 0.0f;
            for (int i = 0; i < count; ++i) {
                float progress = static_cast<float>(i) / count;
                float freq = 180.0f + 480.0f * std::pow(progress, 1.5f);
                phase += freq / sr;
                float env = std::sin(progress * 3.14159f);
                buf.samples[i] = std::sin(phase * pi2) * env * 0.55f;
            }
            break;
        }

        case SynthSoundType::Explosion: {
            // 380ms white noise with exponential decay
            int count = static_cast<int>(sr * 0.38f);
            buf.samples.resize(count);
            std::mt19937 rng(42);
            std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
            float lowPass = 0.0f;
            for (int i = 0; i < count; ++i) {
                float t = static_cast<float>(i) / sr;
                float rawNoise = dist(rng);
                lowPass += (rawNoise - lowPass) * 0.25f; // Low-pass filter for deeper boom
                float env = std::exp(-t * 8.5f);
                buf.samples[i] = lowPass * env * 0.7f;
            }
            break;
        }

        case SynthSoundType::Coin: {
            // 150ms dual arpeggio: 987Hz (B5) then 1318Hz (E6)
            int count = static_cast<int>(sr * 0.15f);
            buf.samples.resize(count);
            int half = count / 2;
            for (int i = 0; i < count; ++i) {
                float t = static_cast<float>(i) / sr;
                float freq = (i < half) ? 987.77f : 1318.51f;
                float segProgress = (i < half) ? (static_cast<float>(i) / half) : (static_cast<float>(i - half) / half);
                float env = 1.0f - segProgress * 0.6f;
                buf.samples[i] = std::sin(t * freq * pi2) * env * 0.45f;
            }
            break;
        }

        case SynthSoundType::Laser: {
            // 140ms pitch drop
            int count = static_cast<int>(sr * 0.14f);
            buf.samples.resize(count);
            float phase = 0.0f;
            for (int i = 0; i < count; ++i) {
                float progress = static_cast<float>(i) / count;
                float freq = 850.0f * (1.0f - progress * 0.85f);
                phase += freq / sr;
                float env = 1.0f - progress;
                buf.samples[i] = std::sin(phase * pi2) * env * 0.5f;
            }
            break;
        }

        case SynthSoundType::Hit: {
            // 90ms punchy square wave drop
            int count = static_cast<int>(sr * 0.09f);
            buf.samples.resize(count);
            float phase = 0.0f;
            for (int i = 0; i < count; ++i) {
                float progress = static_cast<float>(i) / count;
                float freq = 180.0f * (1.0f - progress * 0.7f);
                phase += freq / sr;
                float sine = std::sin(phase * pi2);
                float square = (sine >= 0.0f) ? 0.6f : -0.6f;
                float env = 1.0f - progress;
                buf.samples[i] = square * env * 0.5f;
            }
            break;
        }

        case SynthSoundType::Bounce: {
            // 110ms rubbery boing
            int count = static_cast<int>(sr * 0.11f);
            buf.samples.resize(count);
            float phase = 0.0f;
            for (int i = 0; i < count; ++i) {
                float progress = static_cast<float>(i) / count;
                float freq = 140.0f + 200.0f * std::sin(progress * 3.14159f);
                phase += freq / sr;
                float env = std::sin(progress * 3.14159f);
                buf.samples[i] = std::sin(phase * pi2) * env * 0.55f;
            }
            break;
        }
    }

    return buf;
}

} // namespace Boxer
