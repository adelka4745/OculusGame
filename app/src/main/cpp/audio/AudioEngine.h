#pragma once

#include <aaudio/AAudio.h>

#include <atomic>
#include <cstdint>

// Звуки синтезируются в коде: удар о поверхность, крик при поимке и гул погони.
class AudioEngine {
public:
    bool start();
    void stop();

    void playImpact(float strength);
    void playScream();
    void setDanger(float level);

private:
    static aaudio_data_callback_result_t onAudio(AAudioStream* stream, void* user, void* data, int32_t frames);
    void render(float* out, int32_t frames);
    double nextNoise();

    AAudioStream* stream_ = nullptr;
    double sampleRate_ = 48000.0;

    std::atomic<float> pendingImpact_{0.0f};
    std::atomic<bool> pendingScream_{false};
    std::atomic<float> danger_{0.0f};

    // Состояние синтеза: меняется только в потоке аудио.
    double impactLevel_ = 0.0;
    double impactTime_ = -1.0;
    double screamTime_ = -1.0;
    double screamPhase_ = 0.0;
    double dangerLevel_ = 0.0;
    double time_ = 0.0;
    uint32_t noiseState_ = 0x12345678u;
};
