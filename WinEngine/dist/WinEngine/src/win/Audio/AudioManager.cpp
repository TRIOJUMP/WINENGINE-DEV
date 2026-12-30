// win/Audio/AudioManager.cpp
#include "win/Audio/AudioManager.hpp"

#define STB_VORBIS_HEADER_ONLY
#include "win/Audio/stb_vorbis.c"

#define MINIAUDIO_IMPLEMENTATION
#include "win/Audio/miniaudio.h"

#undef STB_VORBIS_HEADER_ONLY

#include <cstdio>
#include <cmath>
#include <algorithm>
#include <cassert>
#include <filesystem>

namespace fs = std::filesystem;

namespace win {

// ==============================================================
// FLUX PCM : source de donnees miniaudio alimentee par une file
// ==============================================================
struct AudioStream::Impl {
    struct Source {
        ma_data_source_base base;   // doit rester en premier
        Impl* self = nullptr;
    } source;
    ma_sound sound{};
    bool attached = false;
    SoundCategory category = SoundCategory::SFX;
    uint32_t rate = 48000, channels = 2;
    float volume = 1.f, categoryVolume = 1.f;
    mutable std::mutex mutex;
    std::deque<int16_t> queue;
    uint64_t playedFrames = 0;
    bool suspended = false;   // pauseAll
    bool silenced = false;    // stopAll / stopCategory : on consomme sans son

    static ma_result read(ma_data_source* ds, void* out, ma_uint64 frames, ma_uint64* framesRead) {
        Impl* s = reinterpret_cast<Source*>(ds)->self;
        auto* dst = static_cast<int16_t*>(out);
        const size_t wanted = static_cast<size_t>(frames) * s->channels;
        size_t n = 0;
        {
            std::lock_guard<std::mutex> lock(s->mutex);
            if (!s->suspended) {
                n = std::min(wanted, s->queue.size());
                n -= n % s->channels;
                for (size_t i = 0; i < n; ++i) dst[i] = s->silenced ? int16_t(0) : s->queue[i];
                s->queue.erase(s->queue.begin(), s->queue.begin() + static_cast<std::ptrdiff_t>(n));
                s->playedFrames += n / s->channels;
            }
        }
        std::fill(dst + n, dst + wanted, int16_t(0));   // silence : le flux ne se termine jamais
        if (framesRead) *framesRead = frames;
        return MA_SUCCESS;
    }
    static ma_result seek(ma_data_source*, ma_uint64) { return MA_NOT_IMPLEMENTED; }
    static ma_result format(ma_data_source* ds, ma_format* fmt, ma_uint32* ch, ma_uint32* rate,
                            ma_channel* map, size_t mapCap) {
        Impl* s = reinterpret_cast<Source*>(ds)->self;
        if (fmt) *fmt = ma_format_s16;
        if (ch) *ch = s->channels;
        if (rate) *rate = s->rate;
        if (map) ma_channel_map_init_standard(ma_standard_channel_map_default, map, mapCap, s->channels);
        return MA_SUCCESS;
    }
    void applyVolume() { if (attached) ma_sound_set_volume(&sound, volume * categoryVolume); }
    void detach() {
        if (!attached) return;
        ma_sound_uninit(&sound);
        ma_data_source_uninit(&source.base);
        attached = false;
    }
};

AudioStream::AudioStream() : m_impl(std::make_unique<Impl>()) {}
AudioStream::~AudioStream() { m_impl->detach(); }

void AudioStream::push(const int16_t* samples, size_t valueCount) {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    m_impl->queue.insert(m_impl->queue.end(), samples, samples + valueCount);
}
void AudioStream::play() {
    if (!m_impl->attached) return;
    { std::lock_guard<std::mutex> lock(m_impl->mutex); m_impl->silenced = false; }
    ma_sound_start(&m_impl->sound);
}
void AudioStream::pause() { if (m_impl->attached) ma_sound_stop(&m_impl->sound); }
void AudioStream::clear() {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    m_impl->queue.clear();
    m_impl->playedFrames = 0;
}
void AudioStream::setVolume(float volume) {
    m_impl->volume = std::clamp(volume, 0.f, 1.f);
    m_impl->applyVolume();
}
double AudioStream::playedSeconds() const {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    return static_cast<double>(m_impl->playedFrames) / m_impl->rate;
}
double AudioStream::queuedSeconds() const {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    return static_cast<double>(m_impl->queue.size() / m_impl->channels) / m_impl->rate;
}
bool AudioStream::isSuspended() const {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    return m_impl->suspended;
}
bool AudioStream::isValid() const { return m_impl->attached; }
SoundCategory AudioStream::category() const { return m_impl->category; }

// ==============================================================
// NOEUDS DSP TEMPS REEL & VISUALISEUR MINIAUDIO
// ==============================================================
struct VisualizerTapNode {
    ma_node_base base;
    AudioManager* owner = nullptr;
    std::array<float, AudioManager::VIS_BUFFER_FRAMES>* ring = nullptr;
    size_t* writePos = nullptr;
    std::mutex* visMutex = nullptr;
};

static void visualizerTapProcess(ma_node* pNode, const float** ppFramesIn, ma_uint32* pFrameCountIn,
                                 float** ppFramesOut, ma_uint32* pFrameCountOut) {
    auto* tap = reinterpret_cast<VisualizerTapNode*>(pNode);
    ma_uint32 channels = ma_node_get_input_channels(pNode, 0);
    ma_uint32 frameCount = *pFrameCountOut;
    if (pFrameCountIn && *pFrameCountIn < frameCount) frameCount = *pFrameCountIn;

    const float* in = (ppFramesIn && ppFramesIn[0]) ? ppFramesIn[0] : nullptr;
    float* out = (ppFramesOut && ppFramesOut[0]) ? ppFramesOut[0] : nullptr;

    if (in && out && frameCount > 0) {
        std::copy(in, in + frameCount * channels, out);
        if (tap && tap->ring && tap->writePos && tap->visMutex) {
            std::lock_guard<std::mutex> lk(*tap->visMutex);
            for (ma_uint32 i = 0; i < frameCount; ++i) {
                float mono = 0.f;
                for (ma_uint32 c = 0; c < channels; ++c) {
                    mono += in[i * channels + c];
                }
                mono /= static_cast<float>(std::max<ma_uint32>(1, channels));
                (*tap->ring)[*tap->writePos] = std::clamp(mono, -1.f, 1.f);
                *tap->writePos = (*tap->writePos + 1) % AudioManager::VIS_BUFFER_FRAMES;
            }
        }
    } else if (out && frameCount > 0) {
        std::fill(out, out + frameCount * channels, 0.f);
    }
    *pFrameCountOut = frameCount;
}

static ma_node_vtable g_visualizerTapVTable = {
    visualizerTapProcess,
    nullptr,
    1,
    1,
    0
};

struct EffectDSPNode {
    ma_node_base base;
    AudioEffectType type = AudioEffectType::None;
    float mix = 0.5f;
    float p1 = 0.f;
    float p2 = 0.f;
    float p3 = 0.f;
    float sampleRate = 48000.f;
    ma_uint32 channels = 2;

    // Biquad filter state (L/R)
    float b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f;
    float x1[2]{}, x2[2]{}, y1[2]{}, y2[2]{};

    // Delay / Echo / Chorus / Flanger / Reverb circular buffers
    static constexpr size_t MAX_DELAY_SAMPLES = 96000; // 2s @ 48kHz
    std::vector<float> delayBufL;
    std::vector<float> delayBufR;
    size_t delayIdx = 0;

    // Reverb Schroeder comb filters (4 combs)
    std::vector<float> combBuf[4];
    size_t combIdx[4]{};
    float combLP[4]{};

    // LFO / Envelope / Bitcrusher state
    float lfoPhase = 0.f;
    float envFollower = 0.f;
    int crushCounter = 0;
    float crushHold[2]{};

    void initBuffers(float sr) {
        sampleRate = (sr > 0.f) ? sr : 48000.f;
        delayBufL.assign(MAX_DELAY_SAMPLES, 0.f);
        delayBufR.assign(MAX_DELAY_SAMPLES, 0.f);
        delayIdx = 0;
        const size_t combLens[4] = {1557, 1617, 1491, 1422};
        for (int c = 0; c < 4; ++c) {
            combBuf[c].assign(combLens[c], 0.f);
            combIdx[c] = 0;
            combLP[c] = 0.f;
        }
        std::fill(std::begin(x1), std::end(x1), 0.f);
        std::fill(std::begin(x2), std::end(x2), 0.f);
        std::fill(std::begin(y1), std::end(y1), 0.f);
        std::fill(std::begin(y2), std::end(y2), 0.f);
        lfoPhase = 0.f;
        envFollower = 0.f;
        crushCounter = 0;
        crushHold[0] = crushHold[1] = 0.f;
    }

    void computeBiquad(int mode, float freq, float q, float gainDb = 0.f) {
        freq = std::clamp(freq, 20.f, sampleRate * 0.45f);
        q = std::max(0.1f, q);
        float w0 = 2.f * 3.14159265f * freq / sampleRate;
        float cosw = std::cos(w0);
        float sinw = std::sin(w0);
        float alpha = sinw / (2.f * q);
        float A = std::pow(10.f, gainDb / 40.f);

        float nb0 = 1.f, nb1 = 0.f, nb2 = 0.f, na0 = 1.f, na1 = 0.f, na2 = 0.f;
        if (mode == 0) { // Lowpass
            nb0 = (1.f - cosw) * 0.5f;
            nb1 = 1.f - cosw;
            nb2 = (1.f - cosw) * 0.5f;
            na0 = 1.f + alpha;
            na1 = -2.f * cosw;
            na2 = 1.f - alpha;
        } else if (mode == 1) { // Highpass
            nb0 = (1.f + cosw) * 0.5f;
            nb1 = -(1.f + cosw);
            nb2 = (1.f + cosw) * 0.5f;
            na0 = 1.f + alpha;
            na1 = -2.f * cosw;
            na2 = 1.f - alpha;
        } else if (mode == 2) { // Bandpass
            nb0 = alpha;
            nb1 = 0.f;
            nb2 = -alpha;
            na0 = 1.f + alpha;
            na1 = -2.f * cosw;
            na2 = 1.f - alpha;
        } else { // Low-shelf
            float sqA = std::sqrt(A);
            float twoSqAlpha = 2.f * sqA * alpha;
            nb0 = A * ((A + 1.f) - (A - 1.f) * cosw + twoSqAlpha);
            nb1 = 2.f * A * ((A - 1.f) - (A + 1.f) * cosw);
            nb2 = A * ((A + 1.f) - (A - 1.f) * cosw - twoSqAlpha);
            na0 = (A + 1.f) + (A - 1.f) * cosw + twoSqAlpha;
            na1 = -2.f * ((A - 1.f) + (A + 1.f) * cosw);
            na2 = (A + 1.f) + (A - 1.f) * cosw - twoSqAlpha;
        }
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0;
        a1 = na1 / na0; a2 = na2 / na0;
    }

    void configure(AudioEffectType t, float m, float param1, float param2, float param3) {
        type = t;
        mix = std::clamp(m, 0.f, 1.f);
        p1 = param1; p2 = param2; p3 = param3;

        switch (type) {
            case AudioEffectType::Lowpass: {
                float cutoff = (p1 > 0.f) ? p1 : (2200.f - mix * 1700.f);
                computeBiquad(0, cutoff, (p2 > 0.f) ? p2 : 0.707f);
                break;
            }
            case AudioEffectType::Highpass: {
                float cutoff = (p1 > 0.f) ? p1 : (300.f + mix * 1800.f);
                computeBiquad(1, cutoff, (p2 > 0.f) ? p2 : 0.707f);
                break;
            }
            case AudioEffectType::Bandpass: {
                float freq = (p1 > 0.f) ? p1 : 1000.f;
                computeBiquad(2, freq, (p2 > 0.f) ? p2 : 1.5f);
                break;
            }
            case AudioEffectType::Underwater: {
                float cutoff = (p1 > 0.f) ? p1 : 380.f;
                computeBiquad(0, cutoff, 1.4f);
                break;
            }
            case AudioEffectType::Phone: {
                computeBiquad(2, (p1 > 0.f) ? p1 : 1200.f, 1.8f);
                break;
            }
            case AudioEffectType::BassBoost: {
                float freq = (p1 > 0.f) ? p1 : 140.f;
                float gainDb = (p2 > 0.f) ? p2 : (6.f + mix * 8.f);
                computeBiquad(3, freq, 0.707f, gainDb);
                break;
            }
            default:
                break;
        }
    }

    float runBiquad(int ch, float in) {
        int c = (ch == 0) ? 0 : 1;
        float out = b0 * in + b1 * x1[c] + b2 * x2[c] - a1 * y1[c] - a2 * y2[c];
        x2[c] = x1[c]; x1[c] = in;
        y2[c] = y1[c]; y1[c] = out;
        return out;
    }
};

static void effectDSPProcess(ma_node* pNode, const float** ppFramesIn, ma_uint32* pFrameCountIn,
                             float** ppFramesOut, ma_uint32* pFrameCountOut) {
    auto* fx = reinterpret_cast<EffectDSPNode*>(pNode);
    ma_uint32 channels = ma_node_get_input_channels(pNode, 0);
    ma_uint32 frameCount = *pFrameCountOut;
    if (pFrameCountIn && *pFrameCountIn < frameCount) frameCount = *pFrameCountIn;

    const float* in = (ppFramesIn && ppFramesIn[0]) ? ppFramesIn[0] : nullptr;
    float* out = (ppFramesOut && ppFramesOut[0]) ? ppFramesOut[0] : nullptr;
    if (!in || !out || frameCount == 0) {
        if (out && frameCount > 0) std::fill(out, out + frameCount * channels, 0.f);
        *pFrameCountOut = frameCount;
        return;
    }

    if (!fx || fx->type == AudioEffectType::None) {
        std::copy(in, in + frameCount * channels, out);
        *pFrameCountOut = frameCount;
        return;
    }

    const float sr = fx->sampleRate;
    const float mix = fx->mix;

    for (ma_uint32 i = 0; i < frameCount; ++i) {
        float inL = in[i * channels];
        float inR = (channels > 1) ? in[i * channels + 1] : inL;
        float wetL = inL, wetR = inR;

        switch (fx->type) {
            case AudioEffectType::Lowpass:
            case AudioEffectType::Highpass:
            case AudioEffectType::Bandpass:
            case AudioEffectType::BassBoost: {
                wetL = fx->runBiquad(0, inL);
                wetR = fx->runBiquad(1, inR);
                break;
            }
            case AudioEffectType::Underwater: {
                // Filtre passe-bas profond + leger chorus lent
                float fL = fx->runBiquad(0, inL);
                float fR = fx->runBiquad(1, inR);
                fx->lfoPhase += 2.f * 3.14159265f * 0.45f / sr;
                if (fx->lfoPhase > 6.2831853f) fx->lfoPhase -= 6.2831853f;
                size_t d = static_cast<size_t>((0.008f + 0.004f * std::sin(fx->lfoPhase)) * sr);
                d = std::clamp<size_t>(d, 1, EffectDSPNode::MAX_DELAY_SAMPLES - 1);
                size_t rIdx = (fx->delayIdx + EffectDSPNode::MAX_DELAY_SAMPLES - d) % EffectDSPNode::MAX_DELAY_SAMPLES;
                fx->delayBufL[fx->delayIdx] = fL;
                fx->delayBufR[fx->delayIdx] = fR;
                wetL = 0.65f * fL + 0.35f * fx->delayBufL[rIdx];
                wetR = 0.65f * fR + 0.35f * fx->delayBufR[rIdx];
                fx->delayIdx = (fx->delayIdx + 1) % EffectDSPNode::MAX_DELAY_SAMPLES;
                break;
            }
            case AudioEffectType::Phone: {
                float bpL = fx->runBiquad(0, inL) * 2.2f;
                float bpR = fx->runBiquad(1, inR) * 2.2f;
                wetL = std::tanh(bpL * 1.6f) * 0.75f;
                wetR = std::tanh(bpR * 1.6f) * 0.75f;
                break;
            }
            case AudioEffectType::Distortion: {
                float drive = (fx->p1 > 0.f) ? fx->p1 : (3.0f + mix * 12.0f);
                wetL = std::tanh(inL * drive) / std::tanh(drive);
                wetR = std::tanh(inR * drive) / std::tanh(drive);
                break;
            }
            case AudioEffectType::Delay:
            case AudioEffectType::Echo: {
                float delaySec = (fx->p1 > 0.f) ? fx->p1 : (fx->type == AudioEffectType::Echo ? 0.35f : 0.22f);
                float feedback = (fx->p2 > 0.f) ? std::clamp(fx->p2, 0.f, 0.9f) : (fx->type == AudioEffectType::Echo ? 0.55f : 0.4f);
                size_t d = std::clamp<size_t>(static_cast<size_t>(delaySec * sr), 1, EffectDSPNode::MAX_DELAY_SAMPLES - 1);
                size_t rIdx = (fx->delayIdx + EffectDSPNode::MAX_DELAY_SAMPLES - d) % EffectDSPNode::MAX_DELAY_SAMPLES;
                float dL = fx->delayBufL[rIdx];
                float dR = fx->delayBufR[rIdx];
                float damp = (fx->type == AudioEffectType::Echo) ? 0.85f : 1.0f;
                fx->delayBufL[fx->delayIdx] = inL + dL * feedback * damp;
                fx->delayBufR[fx->delayIdx] = inR + dR * feedback * damp;
                wetL = inL + dL;
                wetR = inR + dR;
                fx->delayIdx = (fx->delayIdx + 1) % EffectDSPNode::MAX_DELAY_SAMPLES;
                break;
            }
            case AudioEffectType::Reverb: {
                float room = (fx->p1 > 0.f) ? std::clamp(fx->p1, 0.2f, 0.94f) : 0.80f;
                float damp = (fx->p2 > 0.f) ? std::clamp(fx->p2, 0.05f, 0.9f) : 0.35f;
                float mono = 0.5f * (inL + inR);
                float accL = 0.f, accR = 0.f;
                for (int c = 0; c < 4; ++c) {
                    size_t idx = fx->combIdx[c];
                    float delayed = fx->combBuf[c][idx];
                    fx->combLP[c] = delayed * (1.f - damp) + fx->combLP[c] * damp;
                    fx->combBuf[c][idx] = mono + fx->combLP[c] * room;
                    fx->combIdx[c] = (idx + 1) % fx->combBuf[c].size();
                    if (c % 2 == 0) accL += delayed; else accR += delayed;
                }
                wetL = inL * 0.6f + accL * 0.35f;
                wetR = inR * 0.6f + accR * 0.35f;
                break;
            }
            case AudioEffectType::Flanger:
            case AudioEffectType::Chorus: {
                bool isFlanger = (fx->type == AudioEffectType::Flanger);
                float rate = (fx->p1 > 0.f) ? fx->p1 : (isFlanger ? 0.6f : 1.4f);
                float depthMs = (fx->p2 > 0.f) ? fx->p2 : (isFlanger ? 2.5f : 8.0f);
                float baseMs = isFlanger ? 2.5f : 18.0f;
                fx->lfoPhase += 2.f * 3.14159265f * rate / sr;
                if (fx->lfoPhase > 6.2831853f) fx->lfoPhase -= 6.2831853f;
                float delayMs = baseMs + depthMs * std::sin(fx->lfoPhase);
                size_t d = std::clamp<size_t>(static_cast<size_t>(delayMs * 0.001f * sr), 1, EffectDSPNode::MAX_DELAY_SAMPLES - 1);
                size_t rIdx = (fx->delayIdx + EffectDSPNode::MAX_DELAY_SAMPLES - d) % EffectDSPNode::MAX_DELAY_SAMPLES;
                float fb = isFlanger ? 0.45f : 0.15f;
                float dL = fx->delayBufL[rIdx];
                float dR = fx->delayBufR[rIdx];
                fx->delayBufL[fx->delayIdx] = inL + dL * fb;
                fx->delayBufR[fx->delayIdx] = inR + dR * fb;
                wetL = 0.5f * (inL + dL);
                wetR = 0.5f * (inR + dR);
                fx->delayIdx = (fx->delayIdx + 1) % EffectDSPNode::MAX_DELAY_SAMPLES;
                break;
            }
            case AudioEffectType::Tremolo: {
                float rate = (fx->p1 > 0.f) ? fx->p1 : 6.0f;
                float depth = (fx->p2 > 0.f) ? std::clamp(fx->p2, 0.f, 1.f) : 0.8f;
                fx->lfoPhase += 2.f * 3.14159265f * rate / sr;
                if (fx->lfoPhase > 6.2831853f) fx->lfoPhase -= 6.2831853f;
                float mod = 1.f - depth * 0.5f * (1.f + std::sin(fx->lfoPhase));
                wetL = inL * mod;
                wetR = inR * mod;
                break;
            }
            case AudioEffectType::Bitcrusher: {
                int bits = (fx->p1 > 0.f) ? std::clamp(static_cast<int>(fx->p1), 2, 16) : 5;
                int downsample = (fx->p2 > 0.f) ? std::clamp(static_cast<int>(fx->p2), 1, 32) : 6;
                if (fx->crushCounter == 0) {
                    float levels = static_cast<float>(1 << (bits - 1));
                    fx->crushHold[0] = std::round(inL * levels) / levels;
                    fx->crushHold[1] = std::round(inR * levels) / levels;
                }
                fx->crushCounter = (fx->crushCounter + 1) % downsample;
                wetL = fx->crushHold[0];
                wetR = fx->crushHold[1];
                break;
            }
            case AudioEffectType::Robot: {
                float carrierHz = (fx->p1 > 0.f) ? fx->p1 : 120.f;
                fx->lfoPhase += 2.f * 3.14159265f * carrierHz / sr;
                if (fx->lfoPhase > 6.2831853f) fx->lfoPhase -= 6.2831853f;
                float carrier = std::sin(fx->lfoPhase);
                wetL = inL * carrier;
                wetR = inR * carrier;
                break;
            }
            case AudioEffectType::AutoWah: {
                float level = std::max(std::fabs(inL), std::fabs(inR));
                fx->envFollower = 0.995f * fx->envFollower + 0.005f * level;
                float sens = (fx->p1 > 0.f) ? fx->p1 : 1.0f;
                float freq = 300.f + std::min(1.f, fx->envFollower * 6.f * sens) * 2600.f;
                if (i % 16 == 0) fx->computeBiquad(2, freq, 2.5f);
                wetL = fx->runBiquad(0, inL) * 2.0f;
                wetR = fx->runBiquad(1, inR) * 2.0f;
                break;
            }
            default:
                break;
        }

        out[i * channels] = inL + (wetL - inL) * mix;
        if (channels > 1) out[i * channels + 1] = inR + (wetR - inR) * mix;
    }

    *pFrameCountOut = frameCount;
}

static ma_node_vtable g_effectDSPVTable = {
    effectDSPProcess,
    nullptr,
    1,
    1,
    0
};

inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

static std::string toLower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower((unsigned char)c));
    return s;
}

static bool isSupportedExt(const std::string& ext,
                            const std::vector<std::string>& exts) {
    std::string lo = toLower(ext);
    for (const auto& e : exts) if (lo == e) return true;
    return false;
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// CONSTRUCTION / DESTRUCTION
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
AudioManager::AudioManager() : m_rng(m_rd()) {
    for (int i = 0; i < static_cast<int>(SoundCategory::Count); ++i)
        m_categoryVolumes[i] = 1.0f;
}

AudioManager::AudioManager(const AudioConfig& config) : AudioManager() {
    initialize(config);
}

AudioManager::~AudioManager() {
    shutdown();
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// INITIALISATION
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
bool AudioManager::initialize(const AudioConfig& config) {
    if (m_initialized) shutdown();

    m_config = config;

    m_categoryVolumes[static_cast<int>(SoundCategory::Master)]  = config.masterVolume;
    m_categoryVolumes[static_cast<int>(SoundCategory::Music)]   = config.musicVolume;
    m_categoryVolumes[static_cast<int>(SoundCategory::SFX)]     = config.sfxVolume;
    m_categoryVolumes[static_cast<int>(SoundCategory::Voice)]   = config.voiceVolume;
    m_categoryVolumes[static_cast<int>(SoundCategory::UI)]      = config.uiVolume;
    m_categoryVolumes[static_cast<int>(SoundCategory::Ambient)] = config.ambientVolume;

    m_engine = new ma_engine();
    ma_engine_config engineConfig = ma_engine_config_init();
    engineConfig.sampleRate = config.sampleRate;

    if (ma_engine_init(&engineConfig, m_engine) != MA_SUCCESS) {
        printf("[AudioManager] Failed to initialize engine\n");
        delete m_engine;
        m_engine = nullptr;
        return false;
    }

    ma_engine_set_volume(m_engine,
        m_categoryVolumes[static_cast<int>(SoundCategory::Master)]);

    m_initialized = true;
    m_firstUpdate = true;
    initVisualizerNode();

    // Tempo
    m_bpm = 120.f;
    m_beatDuration = 60.f / m_bpm;
    m_tempoAccumulator = 0.f;
    m_currentBeat = 0;
    m_currentBar = 0;

    printf("[AudioManager] Initialized successfully\n");
    return true;
}

namespace {
// Tampon PCM associe a un son : libere avec lui (pcm reste nul si les
// donnees appartiennent a l'appelant, cf. loadSoundFromMemory).
struct OggResource {
    std::vector<float>* pcm;
    ma_audio_buffer*    buf;
    ~OggResource() {
        if (buf) {
            ma_audio_buffer_uninit(buf);
            delete buf;
        }
        delete pcm;
    }
};
} // namespace

std::shared_ptr<AudioStream> AudioManager::createStream(uint32_t sampleRate, uint32_t channels,
                                                        SoundCategory category) {
    if (!m_initialized || !m_engine || sampleRate == 0 || channels == 0) return nullptr;
    std::shared_ptr<AudioStream> stream(new AudioStream());
    auto& s = *stream->m_impl;
    s.rate = sampleRate;
    s.channels = channels;
    s.category = category;

    static const ma_data_source_vtable vtable = {
        &AudioStream::Impl::read, &AudioStream::Impl::seek, &AudioStream::Impl::format,
        nullptr, nullptr, nullptr, 0};
    ma_data_source_config config = ma_data_source_config_init();
    config.vtable = &vtable;
    s.source.self = &s;
    if (ma_data_source_init(&config, &s.source.base) != MA_SUCCESS) return nullptr;
    if (ma_sound_init_from_data_source(m_engine, &s.source.base, MA_SOUND_FLAG_NO_SPATIALIZATION,
                                       nullptr, &s.sound) != MA_SUCCESS) {
        ma_data_source_uninit(&s.source.base);
        return nullptr;
    }
    s.attached = true;
    if (m_visualizerNode)
        ma_node_attach_output_bus(&s.sound, 0, &static_cast<VisualizerTapNode*>(m_visualizerNode)->base, 0);

    std::lock_guard<std::mutex> lock(m_mutex);
    s.categoryVolume = m_categoryVolumes[static_cast<int>(category)];
    // le volume Master passe deja par le moteur
    if (category == SoundCategory::Master) s.categoryVolume = 1.f;
    s.applyVolume();
    m_streams.erase(std::remove_if(m_streams.begin(), m_streams.end(),
                    [](const std::weak_ptr<AudioStream>& w) { return w.expired(); }), m_streams.end());
    m_streams.push_back(stream);
    return stream;
}

void AudioManager::shutdown() {
    if (!m_initialized) return;
    m_initialized = false;

    if (m_recording.isRecording) stopRecording();

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& [name, sd] : m_sounds) {
            freeSoundData(sd.get());
        }
        m_sounds.clear();
        m_soundsByCategory.clear();
        // les flux encore detenus ailleurs deviennent inertes
        for (auto& weak : m_streams)
            if (auto stream = weak.lock()) stream->m_impl->detach();
        m_streams.clear();
    }

    shutdownVisualizerNode();

    if (m_engine) {
        ma_engine_uninit(m_engine);
        delete m_engine;
        m_engine = nullptr;
    }

    m_currentMusic.clear();
    m_fades.clear();
    m_crossfade = {};
    m_tempoCallback = nullptr;
    printf("[AudioManager] Shutdown complete\n");
}

void AudioManager::freeSoundData(SoundData* sd) {
    if (!sd) return;
    if (sd->sound) {
        ma_sound_stop(sd->sound);
        ma_sound_uninit(sd->sound);
        delete sd->sound;
        sd->sound = nullptr;
    }
    if (sd->oggRes) {
        delete static_cast<OggResource*>(sd->oggRes);
        sd->oggRes = nullptr;
    }
    destroyEffectNode(*sd);
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// UPDATE
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::update() {
    if (!m_initialized) return;

    auto now = std::chrono::steady_clock::now();
    float dt = 0.f;
    if (!m_firstUpdate) {
        dt = std::chrono::duration<float>(now - m_lastUpdateTime).count();
        dt = std::min(dt, 0.1f);
    }
    m_lastUpdateTime = now;
    m_firstUpdate    = false;

    updateFades(dt);
    updateCrossfade(dt);
    updateCompletionCallbacks();
    updatePitchBends(dt);
    updateTempo(dt);
}

void AudioManager::updateFades(float dt) {
    if (m_masterFadeTarget >= 0.f) {
        float& vol = m_categoryVolumes[static_cast<int>(SoundCategory::Master)];
        float diff = m_masterFadeTarget - vol;
        float step = m_masterFadeSpeed * dt;
        if (std::fabs(diff) <= step) {
            vol = m_masterFadeTarget;
            m_masterFadeTarget = -1.f;
        } else {
            vol += (diff > 0 ? step : -step);
        }
        ma_engine_set_volume(m_engine, vol);
    }

    auto it = m_fades.begin();
    while (it != m_fades.end()) {
        it->elapsed += dt;
        float t = (it->duration > 0.f) ? std::min(it->elapsed / it->duration, 1.f) : 1.f;

        if (it->isMaster) {
            float v = lerp(getMasterVolume(), it->targetVolume, t);
            m_categoryVolumes[static_cast<int>(SoundCategory::Master)] = v;
            ma_engine_set_volume(m_engine, v);
        } else if (it->isCategory) {
            float startVol = m_categoryVolumes[static_cast<int>(it->category)];
            m_categoryVolumes[static_cast<int>(it->category)] = lerp(startVol, it->targetVolume, t);
            updateVolumeForCategory(it->category);
        } else {
            std::lock_guard<std::mutex> lock(m_mutex);
            auto sit = m_sounds.find(it->name);
            if (sit != m_sounds.end() && sit->second->sound) {
                float v = lerp(sit->second->volume, it->targetVolume, t);
                sit->second->volume = v;
                ma_sound_set_volume(sit->second->sound,
                    v * m_categoryVolumes[static_cast<int>(sit->second->category)]);
            }
        }

        if (t >= 1.f) {
            if (it->stopOnEnd && !it->name.empty()) {
                std::lock_guard<std::mutex> lock(m_mutex);
                auto sit = m_sounds.find(it->name);
                if (sit != m_sounds.end() && sit->second->sound)
                    ma_sound_stop(sit->second->sound);
            }
            it = m_fades.erase(it);
        } else {
            ++it;
        }
    }
}

void AudioManager::updateCrossfade(float dt) {
    if (!m_crossfade.active) return;

    m_crossfade.elapsed += dt;
    float t = (m_crossfade.duration > 0.f)
        ? std::min(m_crossfade.elapsed / m_crossfade.duration, 1.f)
        : 1.f;

    if (!m_crossfade.fromName.empty()) {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_sounds.find(m_crossfade.fromName);
        if (it != m_sounds.end() && it->second->sound) {
            float v = lerp(m_crossfade.fromVolStart, 0.f, t);
            ma_sound_set_volume(it->second->sound, v);
        }
    }

    if (!m_crossfade.toName.empty()) {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_sounds.find(m_crossfade.toName);
        if (it != m_sounds.end() && it->second->sound) {
            float v = lerp(0.f, m_crossfade.toVolTarget, t);
            ma_sound_set_volume(it->second->sound, v);
        }
    }

    if (t >= 1.f) {
        if (!m_crossfade.fromName.empty()) {
            std::lock_guard<std::mutex> lock(m_mutex);
            auto it = m_sounds.find(m_crossfade.fromName);
            if (it != m_sounds.end() && it->second->sound)
                ma_sound_stop(it->second->sound);
        }
        m_crossfade = {};
    }
}

void AudioManager::updateCompletionCallbacks() {
    std::vector<std::function<void()>> callbacks;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        bool anyPlaying = false;
        for (auto& [name, sd] : m_sounds) {
            if (!sd->sound) continue;
            bool playing = ma_sound_is_playing(sd->sound) == MA_TRUE;
            if (playing) { anyPlaying = true; continue; }
            if (!sd->isPaused && !sd->loop && sd->onComplete) {
                callbacks.push_back(std::move(sd->onComplete));
                sd->onComplete = nullptr;
            }
        }
        if (!anyPlaying && m_onAllSoundsStopped) {
            callbacks.push_back(std::move(m_onAllSoundsStopped));
            m_onAllSoundsStopped = nullptr;
        }
    }

    for (auto& callback : callbacks) callback();
}

void AudioManager::updatePitchBends(float dt) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& [name, sd] : m_sounds) {
        if (!sd->pitchBending || !sd->sound) continue;
        float current = sd->pitch;
        float target = sd->pitchTarget;
        float step = sd->pitchSpeed * dt;
        if (std::fabs(target - current) <= step) {
            sd->pitch = target;
            sd->pitchBending = false;
        } else {
            sd->pitch += (target > current ? step : -step);
        }
        ma_sound_set_pitch(sd->sound, sd->pitch);
    }
}

void AudioManager::updateTempo(float dt) {
    if (m_bpm <= 0.f) return;
    m_beatDuration = 60.f / m_bpm;
    m_tempoAccumulator += dt;
    while (m_tempoAccumulator >= m_beatDuration) {
        m_tempoAccumulator -= m_beatDuration;
        m_currentBeat++;
        if (m_currentBeat % 4 == 0) m_currentBar++;
        if (m_tempoCallback) m_tempoCallback(m_currentBeat, m_currentBar);
    }
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// FINDFILE
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
std::string AudioManager::findFile(const std::string& directory,
                                   const std::string& name) const {
    std::string nameExt = fs::path(name).extension().string();
    if (isSupportedExt(nameExt, m_config.autoLoadExtensions)) {
        if (fs::exists(name))           return name;
        if (!directory.empty()) {
            std::string full = directory + name;
            if (fs::exists(full))       return full;
        }
        return "";
    }
    for (const auto& ext : m_config.autoLoadExtensions) {
        std::string direct = name + ext;
        if (fs::exists(direct))         return direct;
        if (!directory.empty()) {
            std::string full = directory + name + ext;
            if (fs::exists(full))       return full;
        }
    }
    return "";
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// CREATESOUND â€“ avec initialisation des membres boucle
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
bool AudioManager::createSound(const std::string& name, const std::string& filePath,
                                SoundCategory category, bool) {
    if (!m_initialized || filePath.empty()) return false;

    std::string ext = toLower(fs::path(filePath).extension().string());

    ma_sound*  sound  = new ma_sound();
    ma_result  result = MA_ERROR;

    if (ext == ".ogg") {
        // DÃ©codage OGG via ma_decoder
        ma_decoder_config dcfg = ma_decoder_config_init(
            ma_format_f32,
            (ma_uint32)m_config.channels,
            (ma_uint32)m_config.sampleRate);

        ma_decoder decoder;
        result = ma_decoder_init_file(filePath.c_str(), &dcfg, &decoder);
        if (result != MA_SUCCESS) {
            printf("[AudioManager] OGG decoder init failed: %s (error %d)\n",
                   filePath.c_str(), result);
            delete sound;
            return false;
        }

        ma_uint64 frameCount = 0;
        ma_decoder_get_length_in_pcm_frames(&decoder, &frameCount);

        auto* pcmData = new std::vector<float>();

        if (frameCount == 0) {
            float chunk[4096];
            ma_uint64 framesRead = 0;
            do {
                result = ma_decoder_read_pcm_frames(
                    &decoder, chunk,
                    4096 / m_config.channels, &framesRead);
                pcmData->insert(pcmData->end(),
                    chunk, chunk + framesRead * m_config.channels);
            } while (framesRead > 0);
            frameCount = pcmData->size() / m_config.channels;
        } else {
            pcmData->resize(frameCount * m_config.channels);
            ma_uint64 framesRead = 0;
            ma_decoder_read_pcm_frames(&decoder, pcmData->data(),
                                       frameCount, &framesRead);
            frameCount = framesRead;
            pcmData->resize(frameCount * m_config.channels);
        }

        ma_decoder_uninit(&decoder);

        if (frameCount == 0) {
            printf("[AudioManager] OGG empty after decode: %s\n", filePath.c_str());
            delete pcmData;
            delete sound;
            return false;
        }

        ma_audio_buffer_config bufcfg = ma_audio_buffer_config_init(
            ma_format_f32,
            (ma_uint32)m_config.channels,
            (ma_uint32)frameCount,
            pcmData->data(), nullptr);

        auto* audioBuf = new ma_audio_buffer();
        if (ma_audio_buffer_init(&bufcfg, audioBuf) != MA_SUCCESS) {
            printf("[AudioManager] OGG audio_buffer_init failed: %s\n", filePath.c_str());
            delete audioBuf;
            delete pcmData;
            delete sound;
            return false;
        }

        result = ma_sound_init_from_data_source(
            m_engine, audioBuf, 0, nullptr, sound);

        if (result != MA_SUCCESS) {
            printf("[AudioManager] OGG sound_init failed: %s (error %d)\n",
                   filePath.c_str(), result);
            ma_audio_buffer_uninit(audioBuf);
            delete audioBuf;
            delete pcmData;
            delete sound;
            return false;
        }

        auto* res = new OggResource{pcmData, audioBuf};

        auto data       = std::make_unique<SoundData>();
        data->sound     = sound;
        data->filePath  = filePath;
        data->category  = category;
        data->volume    = (category == SoundCategory::Music)
                        ? m_categoryVolumes[static_cast<int>(SoundCategory::Music)]
                        : 1.0f;
        data->oggRes    = res;
        data->hasLoopPoints = false;
        data->loopStartSeconds = 0.f;
        data->loopEndSeconds = 0.f;
        data->pitchTarget = 1.0f;
        data->pitchSpeed = 0.f;
        data->pitchBending = false;
        data->effectNode = nullptr;
        data->activeEffect = AudioEffectType::None;
        data->effectMix = 0.5f;

        float catVol = m_categoryVolumes[static_cast<int>(category)];
        ma_sound_set_volume(sound, data->volume * catVol);
        attachSoundToGraph(*data);

        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_sounds.find(name);
        if (it != m_sounds.end()) {
            freeSoundData(it->second.get());
            auto& catList = m_soundsByCategory[it->second->category];
            catList.erase(std::remove(catList.begin(), catList.end(), name),
                          catList.end());
        }
        m_sounds[name] = std::move(data);
        m_soundsByCategory[category].push_back(name);
        printf("[AudioManager] Loaded OGG: %s from %s\n", name.c_str(), filePath.c_str());
        return true;
    }

    // Formats standard (WAV, MP3, FLAC)
    result = ma_sound_init_from_file(
        m_engine, filePath.c_str(),
        MA_SOUND_FLAG_DECODE, nullptr, nullptr, sound);

    if (result != MA_SUCCESS) {
        printf("[AudioManager] Failed to load: %s (error %d)\n",
               filePath.c_str(), result);
        delete sound;
        return false;
    }

    auto data       = std::make_unique<SoundData>();
    data->sound     = sound;
    data->filePath  = filePath;
    data->category  = category;
    data->volume    = (category == SoundCategory::Music)
                    ? m_categoryVolumes[static_cast<int>(SoundCategory::Music)]
                    : 1.0f;
    data->oggRes    = nullptr;
    data->hasLoopPoints = false;
    data->loopStartSeconds = 0.f;
    data->loopEndSeconds = 0.f;
    data->pitchTarget = 1.0f;
    data->pitchSpeed = 0.f;
    data->pitchBending = false;
    data->effectNode = nullptr;
    data->activeEffect = AudioEffectType::None;
    data->effectMix = 0.5f;

    float catVol = m_categoryVolumes[static_cast<int>(category)];
    ma_sound_set_volume(sound, data->volume * catVol);
    attachSoundToGraph(*data);

    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it != m_sounds.end()) {
        freeSoundData(it->second.get());
        auto& catList = m_soundsByCategory[it->second->category];
        catList.erase(std::remove(catList.begin(), catList.end(), name),
                      catList.end());
    }
    if (auto old = m_sounds.find(name); old != m_sounds.end()) {
        freeSoundData(old->second.get());
        auto& oldList = m_soundsByCategory[old->second->category];
        oldList.erase(std::remove(oldList.begin(), oldList.end(), name), oldList.end());
    }
    m_sounds[name] = std::move(data);
    m_soundsByCategory[category].push_back(name);
    printf("[AudioManager] Loaded: %s from %s\n", name.c_str(), filePath.c_str());
    return true;
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// CHARGEMENT PUBLIC
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
bool AudioManager::loadSound(const std::string& name, const std::string& filePath) {
    if (!m_initialized) return false;
    std::string resolved = findFile(m_config.soundDirectory, filePath);
    if (resolved.empty()) resolved = filePath;
    return createSound(name, resolved, SoundCategory::SFX, false);
}

bool AudioManager::loadMusic(const std::string& name, const std::string& filePath) {
    if (!m_initialized) return false;
    std::string resolved = findFile(m_config.musicDirectory, filePath);
    if (resolved.empty()) resolved = filePath;
    return createSound(name, resolved, SoundCategory::Music, false);
}

void AudioManager::loadSoundAuto(const std::string& name) {
    if (!m_initialized) return;
    std::string path = findFile(m_config.soundDirectory, name);
    if (!path.empty()) createSound(name, path, SoundCategory::SFX, false);
    else printf("[AudioManager] loadSoundAuto: '%s' not found in '%s'\n",
                name.c_str(), m_config.soundDirectory.c_str());
}

void AudioManager::loadMusicAuto(const std::string& name) {
    if (!m_initialized) return;
    std::string path = findFile(m_config.musicDirectory, name);
    if (!path.empty()) createSound(name, path, SoundCategory::Music, false);
    else printf("[AudioManager] loadMusicAuto: '%s' not found in '%s'\n",
                name.c_str(), m_config.musicDirectory.c_str());
}

void AudioManager::loadSoundFromMemory(const std::string& name,
                                       const float* data, size_t frameCount,
                                       int sampleRate, int channels) {
    if (!m_initialized || !data || frameCount == 0) return;

    ma_audio_buffer_config cfg = ma_audio_buffer_config_init(
        ma_format_f32, (ma_uint32)channels, (ma_uint32)frameCount, data, nullptr);

    auto* buf = new ma_audio_buffer();
    if (ma_audio_buffer_init(&cfg, buf) != MA_SUCCESS) {
        delete buf; return;
    }
    auto* sound = new ma_sound();
    if (ma_sound_init_from_data_source(m_engine, buf, 0, nullptr, sound) != MA_SUCCESS) {
        ma_audio_buffer_uninit(buf);
        delete buf; delete sound; return;
    }
    auto sd      = std::make_unique<SoundData>();
    sd->sound    = sound;
    sd->category = SoundCategory::SFX;
    sd->oggRes   = new OggResource{nullptr, buf};
    sd->hasLoopPoints = false;
    sd->loopStartSeconds = 0.f;
    sd->loopEndSeconds = 0.f;
    sd->volume = 1.0f;
    sd->pitch = 1.0f;
    sd->pan = 0.0f;
    sd->isPaused = false;
    sd->loop = false;
    sd->pitchTarget = 1.0f;
    sd->pitchSpeed = 0.f;
    sd->pitchBending = false;
    sd->effectNode = nullptr;
    sd->activeEffect = AudioEffectType::None;
    sd->effectMix = 0.5f;
    attachSoundToGraph(*sd);

    std::lock_guard<std::mutex> lock(m_mutex);
    if (auto old = m_sounds.find(name); old != m_sounds.end()) {
        freeSoundData(old->second.get());
        auto& oldList = m_soundsByCategory[old->second->category];
        oldList.erase(std::remove(oldList.begin(), oldList.end(), name), oldList.end());
    }
    m_sounds[name] = std::move(sd);
    m_soundsByCategory[SoundCategory::SFX].push_back(name);
    printf("[AudioManager] Loaded from memory: %s\n", name.c_str());
}

// â”€â”€ Scan â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::scanDirectory(const std::string& directory, SoundCategory category) {
    if (!m_initialized || directory.empty()) return;
    std::error_code ec;
    for (auto& entry : fs::recursive_directory_iterator(directory, ec)) {
        if (!entry.is_regular_file()) continue;
        std::string ext = entry.path().extension().string();
        if (!isSupportedExt(ext, m_config.autoLoadExtensions)) continue;
        std::string stem = entry.path().stem().string();
        createSound(stem, entry.path().string(), category, false);
    }
}

void AudioManager::scanSoundDirectory() { scanDirectory(m_config.soundDirectory, SoundCategory::SFX); }
void AudioManager::scanMusicDirectory() { scanDirectory(m_config.musicDirectory, SoundCategory::Music); }
void AudioManager::scanAllDirectories() { scanSoundDirectory(); scanMusicDirectory(); }

// â”€â”€ DÃ©chargement â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::unload(const std::string& name) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end()) return;
    freeSoundData(it->second.get());
    auto& catList = m_soundsByCategory[it->second->category];
    catList.erase(std::remove(catList.begin(), catList.end(), name), catList.end());
    m_sounds.erase(it);
}

void AudioManager::unloadAll() {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& [n, sd] : m_sounds) freeSoundData(sd.get());
    m_sounds.clear();
    m_soundsByCategory.clear();
    m_currentMusic.clear();
}

void AudioManager::unloadByCategory(SoundCategory category) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto& names = m_soundsByCategory[category];
    for (const auto& n : names) {
        auto it = m_sounds.find(n);
        if (it == m_sounds.end()) continue;
        freeSoundData(it->second.get());
        m_sounds.erase(it);
    }
    names.clear();
}

bool AudioManager::isLoaded(const std::string& name) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_sounds.count(name) > 0;
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// LECTURE
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::play(const std::string& name, float volume, bool loop) {
    if (!m_initialized) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end()) { printf("[AudioManager] Sound not found: %s\n", name.c_str()); return; }
    auto& sd = *it->second;
    if (!sd.sound) return;
    sd.volume   = std::clamp(volume, 0.f, 1.f);
    sd.loop     = loop;
    sd.isPaused = false;
    ma_sound_set_looping(sd.sound, loop ? MA_TRUE : MA_FALSE);
    ma_sound_set_volume(sd.sound,
        sd.volume * m_categoryVolumes[static_cast<int>(sd.category)]);

    // Application des points de boucle (si disponibles)
    // Note : ma_sound_set_loop_point_in_seconds n'existe peut-Ãªtre pas dans votre version de miniaudio.
    // Si elle est absente, commentez les deux lignes suivantes et utilisez simplement la boucle standard.
    #ifdef MA_SOUND_SET_LOOP_POINT_IN_SECONDS_EXISTS
    if (sd.hasLoopPoints) {
        ma_sound_set_loop_point_in_seconds(sd.sound, sd.loopStartSeconds, sd.loopEndSeconds);
        ma_sound_set_looping(sd.sound, MA_TRUE);
    }
    #endif

    ma_sound_seek_to_pcm_frame(sd.sound, 0);
    ma_sound_start(sd.sound);
    printf("[AudioManager] Playing: %s  volume: %.2f\n", name.c_str(), volume);
}

void AudioManager::playSFX(const std::string& name, float volume) {
    if (!m_initialized) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end()) { printf("[AudioManager] Sound not found: %s\n", name.c_str()); return; }
    auto& sd = *it->second;
    if (!sd.sound) return;
    float effVol = std::clamp(volume, 0.f, 1.f)
                 * m_categoryVolumes[static_cast<int>(SoundCategory::SFX)]
                 * m_categoryVolumes[static_cast<int>(SoundCategory::Master)];
    ma_sound_set_volume(sd.sound, effVol);
    ma_sound_set_looping(sd.sound, MA_FALSE);
    ma_sound_seek_to_pcm_frame(sd.sound, 0);
    ma_sound_start(sd.sound);
    printf("[AudioManager] Playing SFX: %s\n", name.c_str());
}

void AudioManager::playMusic(const std::string& name, float volume, bool loop) {
    if (!m_initialized) return;
    float targetVol = (volume < 0.f)
                    ? m_categoryVolumes[static_cast<int>(SoundCategory::Music)]
                    : std::clamp(volume, 0.f, 1.f);
    std::unique_lock<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end()) { printf("[AudioManager] Music not found: %s\n", name.c_str()); return; }
    auto& sd = *it->second;
    if (!sd.sound) return;
    sd.volume   = targetVol;
    sd.loop     = loop;
    sd.isPaused = false;
    float effVol = targetVol * m_categoryVolumes[static_cast<int>(SoundCategory::Music)];
    ma_sound_set_volume(sd.sound, effVol);
    ma_sound_set_looping(sd.sound, loop ? MA_TRUE : MA_FALSE);

    #ifdef MA_SOUND_SET_LOOP_POINT_IN_SECONDS_EXISTS
    if (sd.hasLoopPoints) {
        ma_sound_set_loop_point_in_seconds(sd.sound, sd.loopStartSeconds, sd.loopEndSeconds);
        ma_sound_set_looping(sd.sound, MA_TRUE);
    }
    #endif

    ma_sound_seek_to_pcm_frame(sd.sound, 0);
    ma_sound_start(sd.sound);
    m_currentMusic = name;
    printf("[AudioManager] Playing music: %s  volume: %.2f\n", name.c_str(), targetVol);
    auto callback = m_onMusicChanged;
    lock.unlock();
    if (callback) callback(name);
}

void AudioManager::playOneShot(const std::string& filePath, float volume) {
    if (!m_initialized) return;
    std::string tmpName = "__oneshot_"
        + fs::path(filePath).stem().string()
        + "_"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::string resolved = findFile("", filePath);
    if (resolved.empty()) resolved = filePath;
    createSound(tmpName, resolved, SoundCategory::SFX, false);
    play(tmpName, volume, false);
    setOnComplete(tmpName, [this, tmpName]() { unload(tmpName); });
}

void AudioManager::playRandom(const std::vector<std::string>& names, float volume) {
    if (names.empty()) return;
    std::uniform_int_distribution<size_t> dist(0, names.size() - 1);
    playSFX(names[dist(m_rng)], volume);
}

// â”€â”€ Stop / Pause / Resume â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::stop(const std::string& name) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end()) return;
    if (it->second->sound) ma_sound_stop(it->second->sound);
    it->second->isPaused = false;
}

void AudioManager::stopAll() {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& weak : m_streams)
        if (auto stream = weak.lock()) {
            std::lock_guard<std::mutex> inner(stream->m_impl->mutex);
            stream->m_impl->silenced = true;
        }
    for (auto& [n, sd] : m_sounds)
        if (sd->sound) { ma_sound_stop(sd->sound); sd->isPaused = false; }
    m_currentMusic.clear();
    printf("[AudioManager] Stopped all sounds\n");
}

void AudioManager::stopCategory(SoundCategory category) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& weak : m_streams)
        if (auto stream = weak.lock(); stream && stream->category() == category) {
            std::lock_guard<std::mutex> inner(stream->m_impl->mutex);
            stream->m_impl->silenced = true;
        }
    auto it = m_soundsByCategory.find(category);
    if (it == m_soundsByCategory.end()) return;
    for (const auto& n : it->second) {
        auto sit = m_sounds.find(n);
        if (sit != m_sounds.end() && sit->second->sound)
            ma_sound_stop(sit->second->sound);
    }
}

void AudioManager::pause(const std::string& name) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return;
    ma_sound_stop(it->second->sound);
    it->second->isPaused = true;
}

void AudioManager::resume(const std::string& name) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound || !it->second->isPaused) return;
    ma_sound_start(it->second->sound);
    it->second->isPaused = false;
}

void AudioManager::pauseAll() {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& weak : m_streams)
        if (auto stream = weak.lock()) {
            std::lock_guard<std::mutex> inner(stream->m_impl->mutex);
            stream->m_impl->suspended = true;
        }
    for (auto& [n, sd] : m_sounds) {
        if (sd->sound && ma_sound_is_playing(sd->sound)) {
            ma_sound_stop(sd->sound);
            sd->isPaused = true;
        }
    }
}

void AudioManager::resumeAll() {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& weak : m_streams)
        if (auto stream = weak.lock()) {
            std::lock_guard<std::mutex> inner(stream->m_impl->mutex);
            stream->m_impl->suspended = false;
        }
    for (auto& [n, sd] : m_sounds) {
        if (sd->sound && sd->isPaused) {
            ma_sound_start(sd->sound);
            sd->isPaused = false;
        }
    }
}

void AudioManager::stopMusic()  { if (!m_currentMusic.empty()) { stop(m_currentMusic); m_currentMusic.clear(); } }
void AudioManager::pauseMusic() { if (!m_currentMusic.empty()) pause(m_currentMusic); }
void AudioManager::resumeMusic(){ if (!m_currentMusic.empty()) resume(m_currentMusic); }

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// VOLUME ET FADES
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::setMasterVolume(float v) {
    v = std::clamp(v, 0.f, 1.f);
    m_categoryVolumes[static_cast<int>(SoundCategory::Master)] = v;
    if (m_engine) ma_engine_set_volume(m_engine, v);
}

void AudioManager::setMusicVolume(float v) { setCategoryVolume(SoundCategory::Music, v); }
void AudioManager::setSFXVolume(float v)   { setCategoryVolume(SoundCategory::SFX, v); }

void AudioManager::setCategoryVolume(SoundCategory category, float v) {
    v = std::clamp(v, 0.f, 1.f);
    m_categoryVolumes[static_cast<int>(category)] = v;
    updateVolumeForCategory(category);
}

void AudioManager::setVolume(const std::string& name, float volume) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return;
    it->second->volume = std::clamp(volume, 0.f, 1.f);
    ma_sound_set_volume(it->second->sound,
        it->second->volume * m_categoryVolumes[static_cast<int>(it->second->category)]);
}

void AudioManager::updateVolumeForCategory(SoundCategory category) {
    std::lock_guard<std::mutex> lock(m_mutex);
    float catVol = m_categoryVolumes[static_cast<int>(category)];
    for (auto& weak : m_streams)
        if (auto stream = weak.lock(); stream && stream->category() == category && category != SoundCategory::Master) {
            stream->m_impl->categoryVolume = catVol;
            stream->m_impl->applyVolume();
        }
    auto it = m_soundsByCategory.find(category);
    if (it == m_soundsByCategory.end()) return;
    for (const auto& n : it->second) {
        auto sit = m_sounds.find(n);
        if (sit != m_sounds.end() && sit->second->sound)
            ma_sound_set_volume(sit->second->sound, sit->second->volume * catVol);
    }
}

void AudioManager::fadeVolume(const std::string& name, float targetVolume, float duration) {
    FadeInfo fi;
    fi.name         = name;
    fi.targetVolume = std::clamp(targetVolume, 0.f, 1.f);
    fi.duration     = duration;
    fi.elapsed      = 0.f;
    fi.isMaster     = false;
    fi.isCategory   = false;
    m_fades.push_back(fi);
}

void AudioManager::fadeOutAndStop(const std::string& name, float duration) {
    FadeInfo fi;
    fi.name         = name;
    fi.targetVolume = 0.f;
    fi.duration     = duration;
    fi.elapsed      = 0.f;
    fi.stopOnEnd    = true;
    m_fades.push_back(fi);
}

void AudioManager::fadeMasterVolume(float targetVolume, float duration) {
    float current = m_categoryVolumes[static_cast<int>(SoundCategory::Master)];
    m_masterFadeTarget = std::clamp(targetVolume, 0.f, 1.f);
    m_masterFadeSpeed  = (duration > 0.f)
                       ? std::fabs(m_masterFadeTarget - current) / duration
                       : 9999.f;
}

void AudioManager::fadeCategoryVolume(SoundCategory category,
                                      float targetVolume, float duration) {
    FadeInfo fi;
    fi.targetVolume = std::clamp(targetVolume, 0.f, 1.f);
    fi.duration     = duration;
    fi.elapsed      = 0.f;
    fi.isCategory   = true;
    fi.category     = category;
    m_fades.push_back(fi);
}

void AudioManager::crossfadeMusic(const std::string& name, float fadeDuration,
                                  float targetVolume) {
    if (!m_initialized) return;
    float toVol = (targetVolume < 0.f)
                ? m_categoryVolumes[static_cast<int>(SoundCategory::Music)]
                : std::clamp(targetVolume, 0.f, 1.f);
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_sounds.find(name);
        if (it == m_sounds.end()) {
            printf("[AudioManager] Music not found for crossfade: %s\n", name.c_str());
            return;
        }
        ma_sound_set_volume(it->second->sound, 0.f);
        ma_sound_set_looping(it->second->sound, MA_TRUE);
        ma_sound_seek_to_pcm_frame(it->second->sound, 0);
        ma_sound_start(it->second->sound);
    }
    m_crossfade.active       = true;
    m_crossfade.fromName     = m_currentMusic;
    m_crossfade.toName       = name;
    m_crossfade.duration     = fadeDuration;
    m_crossfade.elapsed      = 0.f;
    m_crossfade.fromVolStart = m_currentMusic.empty() ? 0.f : getSoundVolume(m_currentMusic);
    m_crossfade.toVolTarget  = toVol;
    m_currentMusic = name;
    if (m_onMusicChanged) m_onMusicChanged(name);
}

void AudioManager::fadeInMusic(const std::string& name, float duration, bool loop) {
    if (!m_initialized) return;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_sounds.find(name);
        if (it == m_sounds.end()) {
            printf("[AudioManager] Music not found: %s\n", name.c_str());
            return;
        }
        it->second->volume = 0.f;
        ma_sound_set_volume(it->second->sound, 0.f);
        ma_sound_set_looping(it->second->sound, loop ? MA_TRUE : MA_FALSE);
        ma_sound_seek_to_pcm_frame(it->second->sound, 0);
        ma_sound_start(it->second->sound);
    }
    m_currentMusic = name;
    float targetVol = m_categoryVolumes[static_cast<int>(SoundCategory::Music)];
    fadeVolume(name, targetVol, duration);
    if (m_onMusicChanged) m_onMusicChanged(name);
}

void AudioManager::fadeOutMusic(float duration) {
    if (!m_currentMusic.empty()) fadeOutAndStop(m_currentMusic, duration);
}

float AudioManager::getMasterVolume()  const { return m_categoryVolumes[static_cast<int>(SoundCategory::Master)]; }
float AudioManager::getMusicVolume()   const { return m_categoryVolumes[static_cast<int>(SoundCategory::Music)]; }
float AudioManager::getSFXVolume()     const { return m_categoryVolumes[static_cast<int>(SoundCategory::SFX)]; }
float AudioManager::getCategoryVolume(SoundCategory category) const {
    return m_categoryVolumes[static_cast<int>(category)];
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// CONTRÃ”LES AVANCÃ‰S
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::setPitch(const std::string& name, float pitch) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return;
    it->second->pitch = std::clamp(pitch, 0.01f, 10.f);
    ma_sound_set_pitch(it->second->sound, it->second->pitch);
}

void AudioManager::setPan(const std::string& name, float pan) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return;
    it->second->pan = std::clamp(pan, -1.f, 1.f);
    ma_sound_set_pan(it->second->sound, it->second->pan);
}

void AudioManager::setLooping(const std::string& name, bool loop) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return;
    it->second->loop = loop;
    ma_sound_set_looping(it->second->sound, loop ? MA_TRUE : MA_FALSE);
}

// â”€â”€ LOOP POINTS â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::setLoopPoints(const std::string& name, float startSeconds, float endSeconds) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) {
        printf("[AudioManager] Sound not found: %s\n", name.c_str());
        return;
    }
    auto& sd = *it->second;
    sd.hasLoopPoints = true;
    sd.loopStartSeconds = startSeconds;
    sd.loopEndSeconds = endSeconds;

    #ifdef MA_SOUND_SET_LOOP_POINT_IN_SECONDS_EXISTS
    ma_sound_set_loop_point_in_seconds(sd.sound, startSeconds, endSeconds);
    ma_sound_set_looping(sd.sound, MA_TRUE);
    #endif
    printf("[AudioManager] Loop points set for %s: %.2f -> %.2f\n", name.c_str(), startSeconds, endSeconds);
}

// â”€â”€ PITCH BEND â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::setPitchBend(const std::string& name, float targetPitch, float duration) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) {
        printf("[AudioManager] Sound not found: %s\n", name.c_str());
        return;
    }
    auto& sd = *it->second;
    sd.pitchTarget = std::clamp(targetPitch, 0.01f, 10.f);
    sd.pitchSpeed = (duration > 0.f) ? std::fabs(sd.pitchTarget - sd.pitch) / duration : 9999.f;
    sd.pitchBending = true;
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// TEMPO
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::setBPM(float bpm) {
    m_bpm = std::max(1.f, bpm);
    m_beatDuration = 60.f / m_bpm;
}

float AudioManager::getBeatTime() const {
    return m_currentBeat * m_beatDuration;
}

float AudioManager::getBarTime() const {
    return m_currentBar * (4.f * m_beatDuration);
}

int AudioManager::getCurrentBeat() const {
    return m_currentBeat;
}

int AudioManager::getCurrentBar() const {
    return m_currentBar;
}

void AudioManager::resetTempoClock() {
    m_currentBeat = 0;
    m_currentBar = 0;
    m_tempoAccumulator = 0.f;
}

void AudioManager::setTempoCallback(std::function<void(int beat, int bar)> callback) {
    m_tempoCallback = callback;
}

void AudioManager::playAtBeat(const std::string& name, int beatNumber, float volume, bool loop) {
    if (m_bpm <= 0.f) return;
    float delay = (beatNumber - m_currentBeat) * m_beatDuration - m_tempoAccumulator;
    if (delay < 0.f) delay += (beatNumber + 4 - m_currentBeat) * m_beatDuration;
    printf("[AudioManager] playAtBeat: %s at beat %d (delay %.3f)\n", name.c_str(), beatNumber, delay);
    // Pour une vraie planification, il faudrait utiliser un scheduler interne
}

void AudioManager::playAtBar(const std::string& name, int barNumber, float beatOffset, float volume, bool loop) {
    int beat = barNumber * 4 + static_cast<int>(beatOffset);
    playAtBeat(name, beat, volume, loop);
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// EFFETS
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::initVisualizerNode() {
    if (!m_engine || m_visualizerNode) return;
    auto* tap = new VisualizerTapNode();
    tap->owner = this;
    tap->ring = &m_visMonoRing;
    tap->writePos = &m_visWritePos;
    tap->visMutex = &m_visMutex;
    m_visMonoRing.fill(0.f);
    m_visWritePos = 0;

    ma_uint32 ch = ma_engine_get_channels(m_engine);
    if (ch == 0) ch = static_cast<ma_uint32>(m_config.channels);
    ma_uint32 inCh[1] = { ch };
    ma_uint32 outCh[1] = { ch };

    ma_node_config cfg = ma_node_config_init();
    cfg.vtable = &g_visualizerTapVTable;
    cfg.pInputChannels = inCh;
    cfg.pOutputChannels = outCh;

    if (ma_node_init(ma_engine_get_node_graph(m_engine), &cfg, nullptr, &tap->base) != MA_SUCCESS) {
        delete tap;
        return;
    }
    ma_node_attach_output_bus(&tap->base, 0, ma_engine_get_endpoint(m_engine), 0);
    m_visualizerNode = tap;
}

void AudioManager::shutdownVisualizerNode() {
    if (!m_visualizerNode) return;
    auto* tap = static_cast<VisualizerTapNode*>(m_visualizerNode);
    ma_node_uninit(&tap->base, nullptr);
    delete tap;
    m_visualizerNode = nullptr;
}

void AudioManager::attachSoundToGraph(SoundData& sd) {
    if (!m_engine || !sd.sound) return;
    ma_node* target = m_visualizerNode
        ? &static_cast<VisualizerTapNode*>(m_visualizerNode)->base
        : ma_engine_get_endpoint(m_engine);
    if (sd.effectNode) {
        auto* fx = static_cast<EffectDSPNode*>(sd.effectNode);
        ma_node_attach_output_bus(sd.sound, 0, &fx->base, 0);
        ma_node_attach_output_bus(&fx->base, 0, target, 0);
    } else {
        ma_node_attach_output_bus(sd.sound, 0, target, 0);
    }
}

void AudioManager::destroyEffectNode(SoundData& sd) {
    if (!sd.effectNode) return;
    auto* fx = static_cast<EffectDSPNode*>(sd.effectNode);
    if (sd.sound && m_engine) {
        ma_node* target = m_visualizerNode
            ? &static_cast<VisualizerTapNode*>(m_visualizerNode)->base
            : ma_engine_get_endpoint(m_engine);
        ma_node_attach_output_bus(sd.sound, 0, target, 0);
    }
    ma_node_uninit(&fx->base, nullptr);
    delete fx;
    sd.effectNode = nullptr;
}

void AudioManager::applyEffect(SoundData& sd, AudioEffectType type, float mix, float p1, float p2, float p3) {
    sd.activeEffect = type;
    sd.effectMix = std::clamp(mix, 0.f, 1.f);

    if (type == AudioEffectType::None) {
        destroyEffectNode(sd);
        return;
    }

    if (!m_engine || !sd.sound) return;

    auto* fx = static_cast<EffectDSPNode*>(sd.effectNode);
    if (!fx) {
        fx = new EffectDSPNode();
        ma_uint32 ch = ma_engine_get_channels(m_engine);
        if (ch == 0) ch = static_cast<ma_uint32>(m_config.channels);
        fx->channels = ch;
        fx->initBuffers(static_cast<float>(ma_engine_get_sample_rate(m_engine)));

        ma_uint32 inCh[1] = { ch };
        ma_uint32 outCh[1] = { ch };
        ma_node_config cfg = ma_node_config_init();
        cfg.vtable = &g_effectDSPVTable;
        cfg.pInputChannels = inCh;
        cfg.pOutputChannels = outCh;

        if (ma_node_init(ma_engine_get_node_graph(m_engine), &cfg, nullptr, &fx->base) != MA_SUCCESS) {
            delete fx;
            return;
        }
        sd.effectNode = fx;
    }

    fx->configure(type, sd.effectMix, p1, p2, p3);
    attachSoundToGraph(sd);
}

void AudioManager::addEffect(const std::string& name, AudioEffectType type, float mix, float param1, float param2, float param3) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) {
        printf("[AudioManager] Sound not found: %s\n", name.c_str());
        return;
    }
    applyEffect(*it->second, type, mix, param1, param2, param3);
}

void AudioManager::removeEffect(const std::string& name) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return;
    it->second->activeEffect = AudioEffectType::None;
    destroyEffectNode(*it->second);
    ma_sound_set_pitch(it->second->sound, it->second->pitch);
    ma_sound_set_volume(it->second->sound,
        it->second->volume * m_categoryVolumes[static_cast<int>(it->second->category)]);
}

void AudioManager::clearEffects(const std::string& name) {
    removeEffect(name);
}

void AudioManager::setEffectPreset(const std::string& name, AudioEffectType preset, float mix) {
    addEffect(name, preset, mix, 0.f, 0.f, 0.f);
}

// =========================================================
// VISUALISATION GRAPHIQUE (MUSIQUES & SONS)
// =========================================================
std::vector<float> AudioManager::getWaveform(int sampleCount) const {
    if (sampleCount <= 0) return {};
    std::vector<float> out(sampleCount, 0.f);
    std::lock_guard<std::mutex> lk(m_visMutex);
    size_t step = std::max<size_t>(1, VIS_BUFFER_FRAMES / static_cast<size_t>(sampleCount));
    for (int i = 0; i < sampleCount; ++i) {
        size_t idx = (m_visWritePos + static_cast<size_t>(i) * step) % VIS_BUFFER_FRAMES;
        out[i] = m_visMonoRing[idx];
    }
    return out;
}

std::vector<float> AudioManager::getSpectrumBands(int bandCount) const {
    if (bandCount <= 0) return {};
    std::array<float, VIS_BUFFER_FRAMES> snapshot{};
    size_t wPos = 0;
    {
        std::lock_guard<std::mutex> lk(m_visMutex);
        snapshot = m_visMonoRing;
        wPos = m_visWritePos;
    }

    const int N = 256;
    std::vector<float> win(N, 0.f);
    for (int i = 0; i < N; ++i) {
        size_t idx = (wPos + VIS_BUFFER_FRAMES - N + i) % VIS_BUFFER_FRAMES;
        float hann = 0.5f * (1.f - std::cos(2.f * 3.14159265f * i / (N - 1)));
        win[i] = snapshot[idx] * hann;
    }

    std::vector<float> bands(bandCount, 0.f);
    float sr = static_cast<float>(m_config.sampleRate > 0 ? m_config.sampleRate : 48000);
    const float minHz = 40.f;
    const float maxHz = std::min(12000.f, sr * 0.45f);

    if (m_visSmoothBands.size() != static_cast<size_t>(bandCount)) {
        m_visSmoothBands.assign(bandCount, 0.f);
    }

    for (int b = 0; b < bandCount; ++b) {
        float t = static_cast<float>(b) / std::max(1, bandCount - 1);
        float freq = minHz * std::pow(maxHz / minHz, t);
        float k = freq * N / sr;
        float omega = 2.f * 3.14159265f * k / N;
        float coeff = 2.f * std::cos(omega);
        float q1 = 0.f, q2 = 0.f;
        for (int n = 0; n < N; ++n) {
            float q0 = coeff * q1 - q2 + win[n];
            q2 = q1;
            q1 = q0;
        }
        float mag = std::sqrt(std::max(0.f, q1 * q1 + q2 * q2 - q1 * q2 * coeff)) / (N * 0.35f);
        float val = std::clamp(std::sqrt(mag), 0.f, 1.f);
        m_visSmoothBands[b] = m_visSmoothBands[b] * 0.65f + val * 0.35f;
        bands[b] = m_visSmoothBands[b];
    }
    return bands;
}

float AudioManager::getPeakLevel() const {
    std::lock_guard<std::mutex> lk(m_visMutex);
    float peak = 0.f;
    for (float s : m_visMonoRing) peak = std::max(peak, std::fabs(s));
    return peak;
}

float AudioManager::getRMSLevel() const {
    std::lock_guard<std::mutex> lk(m_visMutex);
    double sum = 0.0;
    for (float s : m_visMonoRing) sum += static_cast<double>(s) * s;
    return static_cast<float>(std::sqrt(sum / static_cast<double>(VIS_BUFFER_FRAMES)));
}

void AudioManager::renderVisualizer(sf::RenderTarget& target,
                                    const sf::FloatRect& bounds,
                                    int bandCount,
                                    const sf::Color& barColor,
                                    bool drawWaveform) const {
    if (bandCount <= 0 || bounds.size.x <= 0.f || bounds.size.y <= 0.f) return;

    sf::RectangleShape bg(bounds.size);
    bg.setPosition(bounds.position);
    bg.setFillColor(sf::Color(15, 18, 28, 190));
    bg.setOutlineThickness(1.f);
    bg.setOutlineColor(sf::Color(60, 80, 110, 200));
    target.draw(bg);

    auto bands = getSpectrumBands(bandCount);
    float barSlot = bounds.size.x / static_cast<float>(bandCount);
    float barW = std::max(1.f, barSlot * 0.78f);

    for (int i = 0; i < bandCount; ++i) {
        float h = bands[i] * (bounds.size.y * 0.85f);
        sf::RectangleShape bar({barW, std::max(2.f, h)});
        bar.setPosition({
            bounds.position.x + i * barSlot + (barSlot - barW) * 0.5f,
            bounds.position.y + bounds.size.y - std::max(2.f, h) - 2.f
        });
        sf::Color c = barColor;
        c.r = static_cast<uint8_t>(std::min(255, static_cast<int>(barColor.r + bands[i] * 80)));
        c.a = 220;
        bar.setFillColor(c);
        target.draw(bar);
    }

    if (drawWaveform) {
        auto wave = getWaveform(128);
        if (wave.size() > 1) {
            sf::VertexArray line(sf::PrimitiveType::LineStrip, wave.size());
            float midY = bounds.position.y + bounds.size.y * 0.35f;
            float amp = bounds.size.y * 0.25f;
            for (size_t i = 0; i < wave.size(); ++i) {
                float x = bounds.position.x + (static_cast<float>(i) / (wave.size() - 1)) * bounds.size.x;
                float y = midY + wave[i] * amp;
                line[i] = sf::Vertex{{x, y}, sf::Color(255, 255, 255, 200)};
            }
            target.draw(line);
        }
    }
}

void AudioManager::setListenerPosition(float x, float y, float z) {
    if (m_engine) ma_engine_listener_set_position(m_engine, 0, x, y, z);
}
void AudioManager::setListenerDirection(float x, float y, float z) {
    if (m_engine) ma_engine_listener_set_direction(m_engine, 0, x, y, z);
}
void AudioManager::setListenerVelocity(float x, float y, float z) {
    if (m_engine) ma_engine_listener_set_velocity(m_engine, 0, x, y, z);
}
void AudioManager::setListenerOrientation(float fx, float fy, float fz,
                                           float ux, float uy, float uz) {
    if (m_engine) {
        ma_engine_listener_set_direction(m_engine, 0, fx, fy, fz);
        ma_engine_listener_set_world_up(m_engine, 0, ux, uy, uz);
    }
}

void AudioManager::setSound3DParams(const std::string& name, const Sound3DParams& p) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return;
    auto& sd = *it->second;
    sd.params3D = p;
    sd.is3D     = true;
    ma_sound_set_position(sd.sound, p.posX, p.posY, p.posZ);
    ma_sound_set_velocity(sd.sound, p.velX, p.velY, p.velZ);
    ma_sound_set_min_distance(sd.sound, p.minDistance);
    ma_sound_set_max_distance(sd.sound, p.maxDistance);
    ma_sound_set_rolloff(sd.sound, p.rolloff);
    ma_sound_set_cone(sd.sound, p.coneInnerAngle, p.coneOuterAngle, p.coneOuterGain);
}

void AudioManager::setSoundPosition3D(const std::string& name, float x, float y, float z) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return;
    ma_sound_set_position(it->second->sound, x, y, z);
}

void AudioManager::setSoundVelocity3D(const std::string& name, float x, float y, float z) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return;
    ma_sound_set_velocity(it->second->sound, x, y, z);
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// ENREGISTREMENT
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
bool AudioManager::startRecording(const std::string& fileName,
                                  std::function<void(const std::string&)> onComplete,
                                  std::function<void(float)> onProgress) {
    if (!m_initialized || m_recording.isRecording) return false;
    m_recording.fileName         = fileName;
    m_recording.onRecordComplete = onComplete;
    m_recording.onRecordProgress = onProgress;
    m_recording.isRecording      = true;
    m_recording.samples.clear();
    printf("[AudioManager] Recording started: %s\n", fileName.c_str());
    return true;
}

void AudioManager::stopRecording() {
    if (!m_recording.isRecording) return;
    m_recording.isRecording = false;
    m_recording.duration    = static_cast<float>(m_recording.samples.size())
                            / static_cast<float>(m_recording.sampleRate * m_recording.channels);
    printf("[AudioManager] Recording stopped (%.2fs)\n", m_recording.duration);
    if (m_recording.onRecordComplete)
        m_recording.onRecordComplete(m_recording.fileName);
}

bool  AudioManager::isRecording()          const { return m_recording.isRecording; }
float AudioManager::getRecordingDuration() const { return m_recording.duration; }
std::vector<float> AudioManager::getRecordedSamples() const { return m_recording.samples; }

bool AudioManager::saveRecording(const std::string& filePath) {
    if (m_recording.samples.empty()) return false;
    printf("[AudioManager] saveRecording: %s (stub)\n", filePath.c_str());
    return true;
}
void AudioManager::playRecording()         { m_recording.isPlaying = true; }
void AudioManager::stopRecordingPlayback() { m_recording.isPlaying = false; }
bool AudioManager::isRecordingPlaying() const { return m_recording.isPlaying; }

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// UTILITAIRES
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::generateSineWave(float* buffer, int sampleCount,
                                    float frequency, float sampleRate) {
    for (int i = 0; i < sampleCount; ++i)
        buffer[i] = std::sin(2.f * 3.14159265f * frequency * i / sampleRate);
}

void AudioManager::playBeep(float frequency, float duration, float volume) {
    if (!m_initialized) return;
    int sr      = m_config.sampleRate;
    int samples = static_cast<int>(sr * duration);
    std::vector<float> buf(samples * 2);
    for (int i = 0; i < samples; ++i) {
        float s = std::sin(2.f * 3.14159265f * frequency * i / sr)
                * volume
                * (1.f - static_cast<float>(i) / samples);
        buf[i * 2]     = s;
        buf[i * 2 + 1] = s;
    }
    loadSoundFromMemory("__beep__", buf.data(), samples, sr, 2);
    play("__beep__", volume, false);
}

void AudioManager::playClick()        { playBeep(800.f, 0.04f, 0.4f); }
void AudioManager::playNotification() { playBeep(880.f, 0.15f, 0.5f); }

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// INFORMATIONS
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
bool AudioManager::isPlaying(const std::string& name) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return false;
    return ma_sound_is_playing(it->second->sound) == MA_TRUE;
}

bool AudioManager::isPaused(const std::string& name) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end()) return false;
    return it->second->isPaused;
}

float AudioManager::getSoundVolume(const std::string& name) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end()) return 0.f;
    return it->second->volume;
}

float AudioManager::getSoundDuration(const std::string& name) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return 0.f;
    float dur = 0.f;
    ma_sound_get_length_in_seconds(it->second->sound, &dur);
    return dur;
}

float AudioManager::getSoundPosition(const std::string& name) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return 0.f;
    float pos = 0.f;
    ma_sound_get_cursor_in_seconds(it->second->sound, &pos);
    return pos;
}

void AudioManager::setSoundPosition(const std::string& name, float seconds) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end() || !it->second->sound) return;
    ma_uint64 pcm = static_cast<ma_uint64>(
        seconds * ma_engine_get_sample_rate(m_engine));
    ma_sound_seek_to_pcm_frame(it->second->sound, pcm);
}

std::optional<SoundInfo> AudioManager::getSoundInfo(const std::string& name) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it == m_sounds.end()) return std::nullopt;
    const auto& sd = *it->second;
    SoundInfo info;
    info.name     = name;
    info.category = sd.category;
    info.loaded   = sd.sound != nullptr;
    info.playing  = sd.sound && ma_sound_is_playing(sd.sound) == MA_TRUE;
    info.paused   = sd.isPaused;
    info.looping  = sd.loop;
    info.volume   = sd.volume;
    info.pitch    = sd.pitch;
    info.pan      = sd.pan;
    if (sd.sound) {
        ma_sound_get_length_in_seconds(sd.sound, &info.duration);
        ma_sound_get_cursor_in_seconds(sd.sound, &info.position);
    }
    info.hasLoopPoints = sd.hasLoopPoints;
    if (sd.hasLoopPoints) {
        info.loopStart = sd.loopStartSeconds;
        info.loopEnd   = sd.loopEndSeconds;
    }
    return info;
}

std::vector<SoundInfo> AudioManager::getAllSoundInfos() const {
    std::vector<SoundInfo> result;
    std::lock_guard<std::mutex> lock(m_mutex);
    result.reserve(m_sounds.size());
    for (const auto& [n, sd] : m_sounds) {
        SoundInfo info;
        info.name     = n;
        info.category = sd->category;
        info.loaded   = sd->sound != nullptr;
        info.playing  = sd->sound && ma_sound_is_playing(sd->sound) == MA_TRUE;
        info.paused   = sd->isPaused;
        info.looping  = sd->loop;
        info.volume   = sd->volume;
        info.pitch    = sd->pitch;
        info.pan      = sd->pan;
        if (sd->sound) {
            ma_sound_get_length_in_seconds(sd->sound, &info.duration);
            ma_sound_get_cursor_in_seconds(sd->sound, &info.position);
        }
        info.hasLoopPoints = sd->hasLoopPoints;
        if (sd->hasLoopPoints) {
            info.loopStart = sd->loopStartSeconds;
            info.loopEnd   = sd->loopEndSeconds;
        }
        result.push_back(info);
    }
    return result;
}

std::vector<std::string> AudioManager::getLoadedNames() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<std::string> names;
    names.reserve(m_sounds.size());
    for (const auto& [n, _] : m_sounds) names.push_back(n);
    return names;
}

std::vector<std::string> AudioManager::getLoadedNamesByCategory(SoundCategory cat) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_soundsByCategory.find(cat);
    if (it == m_soundsByCategory.end()) return {};
    return it->second;
}

std::string AudioManager::getCurrentMusic() const { return m_currentMusic; }

int AudioManager::getActiveSoundCount() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    int count = 0;
    for (const auto& [n, sd] : m_sounds)
        if (sd->sound && ma_sound_is_playing(sd->sound) == MA_TRUE) ++count;
    return count;
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// STATUS
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::printStatus() const {
    printf("=== AudioManager Status ===\n");
    printf("Initialized  : %s\n", m_initialized ? "Yes" : "No");
    printf("Master Vol   : %.2f\n", getMasterVolume());
    printf("Music Vol    : %.2f\n", getMusicVolume());
    printf("SFX Vol      : %.2f\n", getSFXVolume());
    printf("Current Music: %s\n",   m_currentMusic.c_str());
    printf("Active sounds: %d\n",   getActiveSoundCount());
    printf("Loaded sounds: %zu\n",  m_sounds.size());
    printf("Recording    : %s\n",   m_recording.isRecording ? "Yes" : "No");
    printf("BPM          : %.2f\n", m_bpm);
    printf("Current Beat : %d\n",   m_currentBeat);
    printf("Current Bar  : %d\n",   m_currentBar);
    printf("===========================\n");
}

// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
// CALLBACKS
// â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
void AudioManager::setOnComplete(const std::string& name, std::function<void()> callback) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(name);
    if (it != m_sounds.end()) it->second->onComplete = callback;
}

void AudioManager::setOnAllSoundsStopped(std::function<void()> callback) {
    m_onAllSoundsStopped = callback;
}

void AudioManager::setOnMusicChanged(std::function<void(const std::string&)> callback) {
    m_onMusicChanged = callback;
}

} // namespace win