#include "audio/AudioEngine.h"

#include <android/log.h>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kTwoPi = 6.283185307179586;
constexpr double kScreamDuration = 1.2;
constexpr double kImpactDecay = 25.0;

}  // namespace

bool AudioEngine::start() {
    AAudioStreamBuilder* builder = nullptr;
    if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) return false;

    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(builder, 1);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setDataCallback(builder, onAudio, this);

    const aaudio_result_t opened = AAudioStreamBuilder_openStream(builder, &stream_);
    AAudioStreamBuilder_delete(builder);
    if (opened != AAUDIO_OK) {
        __android_log_print(ANDROID_LOG_ERROR, "OculusGame", "AAudio open failed: %d", opened);
        return false;
    }

    sampleRate_ = AAudioStream_getSampleRate(stream_);
    return AAudioStream_requestStart(stream_) == AAUDIO_OK;
}

void AudioEngine::stop() {
    if (!stream_) return;
    AAudioStream_requestStop(stream_);
    AAudioStream_close(stream_);
    stream_ = nullptr;
}

void AudioEngine::playImpact(float strength) { pendingImpact_.store(strength); }

void AudioEngine::playScream() { pendingScream_.store(true); }

void AudioEngine::setDanger(float level) { danger_.store(level); }

aaudio_data_callback_result_t AudioEngine::onAudio(AAudioStream* /*stream*/, void* user, void* data, int32_t frames) {
    static_cast<AudioEngine*>(user)->render(static_cast<float*>(data), frames);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

double AudioEngine::nextNoise() {
    noiseState_ = noiseState_ * 1664525u + 1013904223u;
    return static_cast<double>(noiseState_ >> 8) / 8388608.0 - 1.0;
}

void AudioEngine::render(float* out, int32_t frames) {
    const double dt = 1.0 / sampleRate_;

    if (pendingScream_.exchange(false)) {
        screamTime_ = 0.0;
        screamPhase_ = 0.0;
    }
    const float impact = pendingImpact_.exchange(0.0f);
    if (impact > 0.0f) {
        impactLevel_ = impact;
        impactTime_ = 0.0;
    }

    const double targetDanger = danger_.load();

    for (int32_t i = 0; i < frames; ++i) {
        const double noise = nextNoise();
        double sample = 0.0;

        if (impactTime_ >= 0.0) {
            const double env = std::exp(-impactTime_ * kImpactDecay);
            sample += impactLevel_ * env * (0.6 * noise + 0.4 * std::sin(kTwoPi * 140.0 * impactTime_));
            impactTime_ += dt;
            if (env < 0.001) impactTime_ = -1.0;
        }

        if (screamTime_ >= 0.0) {
            const double t = screamTime_;
            if (t >= kScreamDuration) {
                screamTime_ = -1.0;
            } else {
                const double freq = 350.0 + 500.0 * (t / kScreamDuration) + 30.0 * std::sin(kTwoPi * 6.0 * t);
                screamPhase_ += freq * dt;
                screamPhase_ -= std::floor(screamPhase_);
                const double saw = 2.0 * screamPhase_ - 1.0;
                const double env = std::min(1.0, t * 15.0) * (1.0 - t / kScreamDuration);
                sample += 0.45 * env * (0.6 * saw + 0.4 * noise);
                screamTime_ += dt;
            }
        }

        dangerLevel_ += (targetDanger - dangerLevel_) * 0.0005;
        if (dangerLevel_ > 0.001) {
            const double pulse = 0.5 + 0.5 * std::sin(kTwoPi * 2.0 * time_);
            sample += dangerLevel_ * 0.18 * pulse *
                      (std::sin(kTwoPi * 55.0 * time_) + 0.5 * std::sin(kTwoPi * 82.4 * time_) + 0.15 * noise);
        }

        time_ += dt;
        out[i] = static_cast<float>(std::clamp(sample, -1.0, 1.0));
    }
}
