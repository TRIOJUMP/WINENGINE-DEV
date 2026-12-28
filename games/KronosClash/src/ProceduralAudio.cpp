#include "ProceduralAudio.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace kronos {
namespace {

constexpr int kSampleRate = 48000;
constexpr float kTwoPi = 6.28318530718f;

float hashNoise(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return (static_cast<float>(state >> 8) / static_cast<float>(0xFFFFFF)) * 2.f - 1.f;
}

std::vector<float> makeHit(float duration, float fStart, float fEnd, float noiseMix, float punch) {
    const size_t count = static_cast<size_t>(duration * kSampleRate);
    std::vector<float> out(count, 0.f);
    uint32_t seed = 0x51A7BEEFu;
    float phase = 0.f;
    for (size_t i = 0; i < count; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
        const float p = static_cast<float>(i) / static_cast<float>(count);
        const float freq = fStart + (fEnd - fStart) * std::pow(p, 0.55f);
        phase += kTwoPi * freq / static_cast<float>(kSampleRate);
        const float env = std::exp(-p * punch);
        const float body = std::sin(phase);
        const float crack = hashNoise(seed) * std::exp(-p * 18.f);
        const float s = (body * (1.f - noiseMix) + crack * noiseMix) * env;
        out[i] = std::tanh(s * 1.6f) * 0.72f;
        (void)t;
    }
    return out;
}

std::vector<float> makeGuard(bool crush) {
    const float duration = crush ? 0.34f : 0.14f;
    const size_t count = static_cast<size_t>(duration * kSampleRate);
    std::vector<float> out(count, 0.f);
    uint32_t seed = 0xCAFE1234u;
    float p1 = 0.f, p2 = 0.f;
    for (size_t i = 0; i < count; ++i) {
        const float p = static_cast<float>(i) / static_cast<float>(count);
        const float env = std::exp(-p * (crush ? 4.8f : 14.f));
        p1 += kTwoPi * (crush ? 320.f : 1240.f) / static_cast<float>(kSampleRate);
        p2 += kTwoPi * (crush ? 175.f : 1910.f) / static_cast<float>(kSampleRate);
        float metal = 0.5f * std::sin(p1) + 0.35f * std::sin(p2);
        if (crush) {
            metal += hashNoise(seed) * 0.65f * std::exp(-p * 6.f);
        } else {
            metal += hashNoise(seed) * 0.15f * std::exp(-p * 26.f);
        }
        out[i] = std::tanh(metal * 1.5f) * env * 0.65f;
    }
    return out;
}

std::vector<float> makeWhoosh(float duration, float fLow, float fHigh) {
    const size_t count = static_cast<size_t>(duration * kSampleRate);
    std::vector<float> out(count, 0.f);
    uint32_t seed = 0x13579BDFu;
    float lp = 0.f;
    for (size_t i = 0; i < count; ++i) {
        const float p = static_cast<float>(i) / static_cast<float>(count);
        const float env = std::sin(p * 3.14159265f);
        const float cutoff = (fLow + (fHigh - fLow) * env) / static_cast<float>(kSampleRate);
        const float alpha = std::clamp(cutoff * 6.f, 0.02f, 0.7f);
        lp += alpha * (hashNoise(seed) - lp);
        out[i] = lp * env * 0.55f;
    }
    return out;
}

std::vector<float> makeJump() {
    const float duration = 0.16f;
    const size_t count = static_cast<size_t>(duration * kSampleRate);
    std::vector<float> out(count, 0.f);
    float phase = 0.f;
    for (size_t i = 0; i < count; ++i) {
        const float p = static_cast<float>(i) / static_cast<float>(count);
        const float freq = 180.f + 340.f * p;
        phase += kTwoPi * freq / static_cast<float>(kSampleRate);
        const float env = (1.f - p) * (1.f - p);
        out[i] = std::sin(phase) * env * 0.35f;
    }
    return out;
}

std::vector<float> makeCast(bool rising) {
    const float duration = rising ? 0.30f : 0.28f;
    const size_t count = static_cast<size_t>(duration * kSampleRate);
    std::vector<float> out(count, 0.f);
    uint32_t seed = 0xABCDEF01u;
    float phase = 0.f;
    for (size_t i = 0; i < count; ++i) {
        const float p = static_cast<float>(i) / static_cast<float>(count);
        const float freq = rising ? (260.f + 780.f * std::pow(p, 0.7f))
                                  : (620.f - 360.f * std::pow(p, 0.65f));
        phase += kTwoPi * freq / static_cast<float>(kSampleRate);
        const float env = std::sin(std::min(1.f, p * 4.f) * 1.57f) * std::exp(-p * 3.8f);
        const float s = 0.6f * std::sin(phase) + 0.25f * std::sin(phase * 2.f) + 0.25f * hashNoise(seed) * (1.f - p);
        out[i] = std::tanh(s * 1.3f) * env * 0.55f;
    }
    return out;
}

std::vector<float> makeSuperFlash() {
    const float duration = 0.58f;
    const size_t count = static_cast<size_t>(duration * kSampleRate);
    std::vector<float> out(count, 0.f);
    float p1 = 0.f, p2 = 0.f, p3 = 0.f;
    for (size_t i = 0; i < count; ++i) {
        const float p = static_cast<float>(i) / static_cast<float>(count);
        const float sweep = 110.f + 1150.f * std::exp(-p * 5.f);
        p1 += kTwoPi * sweep / static_cast<float>(kSampleRate);
        p2 += kTwoPi * 440.f / static_cast<float>(kSampleRate);
        p3 += kTwoPi * 660.f / static_cast<float>(kSampleRate);
        const float env = std::exp(-p * 3.2f);
        const float chime = (0.35f * std::sin(p2) + 0.25f * std::sin(p3)) * std::exp(-p * 4.5f);
        out[i] = std::tanh((0.65f * std::sin(p1) + chime) * 1.5f) * env * 0.72f;
    }
    return out;
}

std::vector<float> makeBell(float freq, float duration, float decay) {
    const size_t count = static_cast<size_t>(duration * kSampleRate);
    std::vector<float> out(count, 0.f);
    float p1 = 0.f, p2 = 0.f, p3 = 0.f;
    for (size_t i = 0; i < count; ++i) {
        const float p = static_cast<float>(i) / static_cast<float>(count);
        p1 += kTwoPi * freq / static_cast<float>(kSampleRate);
        p2 += kTwoPi * (freq * 2.01f) / static_cast<float>(kSampleRate);
        p3 += kTwoPi * (freq * 3.12f) / static_cast<float>(kSampleRate);
        const float env = std::exp(-p * decay);
        out[i] = (0.55f * std::sin(p1) + 0.3f * std::sin(p2) + 0.15f * std::sin(p3)) * env * 0.55f;
    }
    return out;
}

std::vector<float> makeKO() {
    const float duration = 0.75f;
    const size_t count = static_cast<size_t>(duration * kSampleRate);
    std::vector<float> out(count, 0.f);
    uint32_t seed = 0xDEAD2026u;
    float p1 = 0.f, p2 = 0.f;
    for (size_t i = 0; i < count; ++i) {
        const float p = static_cast<float>(i) / static_cast<float>(count);
        const float subFreq = 140.f - 95.f * std::pow(p, 0.45f);
        p1 += kTwoPi * subFreq / static_cast<float>(kSampleRate);
        p2 += kTwoPi * 210.f / static_cast<float>(kSampleRate);
        const float env = std::exp(-p * 3.0f);
        const float s = 0.7f * std::sin(p1) + 0.35f * std::sin(p2) * std::exp(-p * 6.f)
                      + 0.45f * hashNoise(seed) * std::exp(-p * 11.f);
        out[i] = std::tanh(s * 1.8f) * env * 0.78f;
    }
    return out;
}

std::vector<float> makeTone(float f1, float f2, float duration) {
    const size_t count = static_cast<size_t>(duration * kSampleRate);
    std::vector<float> out(count, 0.f);
    float phase = 0.f;
    for (size_t i = 0; i < count; ++i) {
        const float p = static_cast<float>(i) / static_cast<float>(count);
        const float freq = f1 + (f2 - f1) * p;
        phase += kTwoPi * freq / static_cast<float>(kSampleRate);
        const float env = std::exp(-p * 9.f);
        out[i] = std::sin(phase) * env * 0.35f;
    }
    return out;
}

} // namespace

void ProceduralAudio::uploadMonoToStereo(win::AudioManager& audio,
                                         const std::string& name,
                                         const std::vector<float>& mono,
                                         int sampleRate) {
    if (!audio.isInitialized() || mono.empty()) return;
    std::vector<float> stereo(mono.size() * 2);
    for (size_t i = 0; i < mono.size(); ++i) {
        stereo[i * 2]     = mono[i];
        stereo[i * 2 + 1] = mono[i];
    }
    audio.loadSoundFromMemory(name, stereo.data(), mono.size(), sampleRate, 2);
}

void ProceduralAudio::registerAllSFX(win::AudioManager& audio) {
    if (!audio.isInitialized()) return;

    uploadMonoToStereo(audio, "hit_light",   makeHit(0.11f, 340.f, 95.f, 0.38f, 12.f), kSampleRate);
    uploadMonoToStereo(audio, "hit_heavy",   makeHit(0.22f, 220.f, 58.f, 0.45f, 7.5f), kSampleRate);
    uploadMonoToStereo(audio, "hit_counter", makeHit(0.26f, 480.f, 75.f, 0.50f, 6.8f), kSampleRate);
    uploadMonoToStereo(audio, "guard",       makeGuard(false), kSampleRate);
    uploadMonoToStereo(audio, "guard_crush", makeGuard(true),  kSampleRate);
    uploadMonoToStereo(audio, "whiff",       makeWhoosh(0.11f, 650.f, 240.f), kSampleRate);
    uploadMonoToStereo(audio, "dash",        makeWhoosh(0.16f, 300.f, 1400.f), kSampleRate);
    uploadMonoToStereo(audio, "jump",        makeJump(), kSampleRate);
    uploadMonoToStereo(audio, "cast_wave",   makeCast(false), kSampleRate);
    uploadMonoToStereo(audio, "cast_dp",     makeCast(true),  kSampleRate);
    uploadMonoToStereo(audio, "super_flash", makeSuperFlash(), kSampleRate);
    uploadMonoToStereo(audio, "round_bell",  makeBell(587.33f, 0.65f, 4.2f), kSampleRate);
    uploadMonoToStereo(audio, "fight_gong",  makeBell(784.00f, 0.45f, 6.0f), kSampleRate);
    uploadMonoToStereo(audio, "ko",          makeKO(), kSampleRate);
    uploadMonoToStereo(audio, "ui_move",     makeTone(520.f, 640.f, 0.06f), kSampleRate);
    uploadMonoToStereo(audio, "ui_confirm",  makeTone(440.f, 880.f, 0.14f), kSampleRate);
    uploadMonoToStereo(audio, "ui_back",     makeTone(420.f, 240.f, 0.10f), kSampleRate);
}

} // namespace kronos
