#include "AudioConnector.hpp"

#include <win/Audio/miniaudio.h>

#include <SFML/Audio/SoundBuffer.hpp>
#include <SFML/Audio/SoundChannel.hpp>
#include <imgui.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <random>
#include <utility>

namespace win::tools {
namespace {

constexpr const char* kCategoryLabels[] = {
    "Music", "SFX", "Voice", "UI", "Ambient"
};
constexpr win::SoundCategory kCategories[] = {
    win::SoundCategory::Music,
    win::SoundCategory::SFX,
    win::SoundCategory::Voice,
    win::SoundCategory::UI,
    win::SoundCategory::Ambient
};
constexpr const char* kFilterLabels[] = {
    "All", "Music", "SFX", "Voice", "UI", "Ambient"
};
constexpr const char* kEffectLabels[] = {
    "None", "Lowpass", "Highpass", "Bandpass", "Reverb", "Delay", "Echo",
    "Flanger", "Chorus", "Underwater", "Phone", "Distortion", "Tremolo",
    "Bitcrusher", "Robot", "AutoWah", "BassBoost"
};
constexpr const char* kSynthWaveLabels[] = {
    "Sinus", "Carré", "Triangle", "Dent de scie", "Bruit blanc"
};
constexpr double kTwoPi = 6.28318530717958647692;
constexpr std::size_t kWaveformBuckets = 240;

template <std::size_t N>
void copyStr(std::array<char, N>& buf, const std::string& text) {
    std::snprintf(buf.data(), buf.size(), "%s", text.c_str());
}

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

int categoryToCombo(win::SoundCategory cat) {
    for (int i = 0; i < 5; ++i) {
        if (kCategories[i] == cat) {
            return i;
        }
    }
    return 1;
}

bool setErr(std::string* error, const std::string& msg) {
    if (error) {
        *error = msg;
    }
    return false;
}

bool decodeAudioFileFloat(const std::filesystem::path& path,
                          std::vector<float>& outSamples,
                          unsigned& outChannels,
                          unsigned& outSampleRate,
                          std::uint64_t& outFrames,
                          std::string* error = nullptr) {
    outSamples.clear();
    outChannels = 0;
    outSampleRate = 0;
    outFrames = 0;

    if (!std::filesystem::exists(path)) {
        return setErr(error, "Fichier audio introuvable : " + path.u8string());
    }

    ma_decoder decoder{};
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 0, 0);
#ifdef _WIN32
    const ma_result initRes = ma_decoder_init_file_w(path.c_str(), &cfg, &decoder);
#else
    const std::string pathUtf8 = path.u8string();
    const ma_result initRes = ma_decoder_init_file(pathUtf8.c_str(), &cfg, &decoder);
#endif
    if (initRes != MA_SUCCESS) {
        return setErr(error, "Impossible de décoder le fichier audio : " + path.filename().u8string());
    }

    outChannels = std::max(1u, static_cast<unsigned>(decoder.outputChannels));
    outSampleRate = std::max(1u, static_cast<unsigned>(decoder.outputSampleRate));

    ma_uint64 lengthFrames = 0;
    ma_decoder_get_length_in_pcm_frames(&decoder, &lengthFrames);

    if (lengthFrames > 0 && lengthFrames < 200'000'000ULL) {
        outSamples.resize(static_cast<std::size_t>(lengthFrames) * outChannels);
        ma_uint64 totalRead = 0;
        while (totalRead < lengthFrames) {
            ma_uint64 readNow = 0;
            const ma_uint64 toRead = std::min<ma_uint64>(16384, lengthFrames - totalRead);
            const ma_result res = ma_decoder_read_pcm_frames(
                &decoder,
                outSamples.data() + static_cast<std::size_t>(totalRead) * outChannels,
                toRead,
                &readNow);
            totalRead += readNow;
            if (readNow == 0 || res != MA_SUCCESS) break;
        }
        outFrames = totalRead;
        outSamples.resize(static_cast<std::size_t>(totalRead) * outChannels);
    } else {
        // Fallback pour flux VBR / MP3 / OGG sans longueur connue d'avance
        const ma_uint64 chunkFrames = 8192;
        std::vector<float> chunk(static_cast<std::size_t>(chunkFrames) * outChannels);
        while (true) {
            ma_uint64 readNow = 0;
            const ma_result res = ma_decoder_read_pcm_frames(&decoder, chunk.data(), chunkFrames, &readNow);
            if (readNow > 0) {
                outSamples.insert(outSamples.end(),
                                  chunk.begin(),
                                  chunk.begin() + static_cast<std::ptrdiff_t>(readNow * outChannels));
                outFrames += readNow;
            }
            if (readNow == 0 || res != MA_SUCCESS) break;
        }
    }

    ma_decoder_uninit(&decoder);
    if (outFrames == 0 || outSamples.empty()) {
        return setErr(error, "Fichier audio vide après décodage.");
    }
    return true;
}

DecodedAudioInfo analyzeAudioFile(const std::filesystem::path& path) {
    DecodedAudioInfo info;
    info.resolvedPath = path.u8string();
    std::vector<float> samples;
    std::string err;
    if (!decodeAudioFileFloat(path, samples, info.channels, info.sampleRate, info.frameCount, &err)) {
        info.error = std::move(err);
        return info;
    }

    info.valid = true;
    info.durationSec = info.sampleRate > 0
        ? static_cast<float>(info.frameCount) / static_cast<float>(info.sampleRate)
        : 0.0f;

    info.waveformMin.assign(kWaveformBuckets, 0.0f);
    info.waveformMax.assign(kWaveformBuckets, 0.0f);
    for (std::size_t b = 0; b < kWaveformBuckets; ++b) {
        const std::size_t fStart = static_cast<std::size_t>(
            (static_cast<std::uint64_t>(b) * info.frameCount) / kWaveformBuckets);
        const std::size_t fEnd = std::max(
            fStart + 1,
            static_cast<std::size_t>(
                (static_cast<std::uint64_t>(b + 1) * info.frameCount) / kWaveformBuckets));
        float lo = 0.0f;
        float hi = 0.0f;
        const std::size_t clampedEnd = std::min(fEnd, static_cast<std::size_t>(info.frameCount));
        const std::size_t step = std::max<std::size_t>(1, (clampedEnd - fStart) / 64);
        for (std::size_t f = fStart; f < clampedEnd; f += step) {
            float mono = 0.0f;
            for (unsigned c = 0; c < info.channels; ++c) {
                mono += samples[f * info.channels + c];
            }
            mono /= static_cast<float>(info.channels);
            lo = std::min(lo, mono);
            hi = std::max(hi, mono);
        }
        info.waveformMin[b] = std::clamp(lo, -1.0f, 1.0f);
        info.waveformMax[b] = std::clamp(hi, -1.0f, 1.0f);
    }
    return info;
}

void writeU16LE(std::ofstream& out, std::uint16_t v) {
    const unsigned char bytes[2] = {
        static_cast<unsigned char>(v & 0xFFu),
        static_cast<unsigned char>((v >> 8) & 0xFFu)
    };
    out.write(reinterpret_cast<const char*>(bytes), 2);
}

void writeU32LE(std::ofstream& out, std::uint32_t v) {
    const unsigned char bytes[4] = {
        static_cast<unsigned char>(v & 0xFFu),
        static_cast<unsigned char>((v >> 8) & 0xFFu),
        static_cast<unsigned char>((v >> 16) & 0xFFu),
        static_cast<unsigned char>((v >> 24) & 0xFFu)
    };
    out.write(reinterpret_cast<const char*>(bytes), 4);
}

void applyOfflineEffect(std::vector<float>& samples,
                        unsigned channels,
                        unsigned sampleRate,
                        win::AudioEffectType effect,
                        float mix) {
    if (effect == win::AudioEffectType::None || mix <= 0.001f || samples.empty()) {
        return;
    }
    const std::size_t frames = samples.size() / channels;
    const float dry = 1.0f - std::clamp(mix, 0.0f, 1.0f);
    const float wet = std::clamp(mix, 0.0f, 1.0f);
    std::vector<float> orig = samples;

    auto processSimpleDelay = [&](float delaySec, float feedback, float wetGain) {
        const std::size_t delayFrames = std::max<std::size_t>(1, static_cast<std::size_t>(delaySec * sampleRate));
        std::vector<float> buf(delayFrames * channels, 0.0f);
        std::size_t cursor = 0;
        for (std::size_t f = 0; f < frames; ++f) {
            for (unsigned c = 0; c < channels; ++c) {
                const std::size_t idx = f * channels + c;
                const std::size_t dIdx = cursor * channels + c;
                const float delayed = buf[dIdx];
                buf[dIdx] = orig[idx] + delayed * feedback;
                samples[idx] = orig[idx] * dry + (orig[idx] + delayed * wetGain) * wet;
            }
            cursor = (cursor + 1) % delayFrames;
        }
    };

    switch (effect) {
    case win::AudioEffectType::Lowpass:
    case win::AudioEffectType::Underwater: {
        const float cutoff = (effect == win::AudioEffectType::Underwater) ? 550.0f : 1800.0f;
        const float alpha = std::clamp(static_cast<float>(kTwoPi * cutoff / (sampleRate + kTwoPi * cutoff)), 0.01f, 0.99f);
        std::vector<float> prev(channels, 0.0f);
        for (std::size_t f = 0; f < frames; ++f) {
            for (unsigned c = 0; c < channels; ++c) {
                const std::size_t idx = f * channels + c;
                prev[c] = prev[c] + alpha * (orig[idx] - prev[c]);
                samples[idx] = orig[idx] * dry + prev[c] * wet;
            }
        }
        break;
    }
    case win::AudioEffectType::Highpass:
    case win::AudioEffectType::Phone: {
        const float hpCut = (effect == win::AudioEffectType::Phone) ? 450.0f : 900.0f;
        const float rc = 1.0f / static_cast<float>(kTwoPi * hpCut);
        const float dt = 1.0f / static_cast<float>(sampleRate);
        const float alpha = rc / (rc + dt);
        std::vector<float> prevIn(channels, 0.0f);
        std::vector<float> prevOut(channels, 0.0f);
        for (std::size_t f = 0; f < frames; ++f) {
            for (unsigned c = 0; c < channels; ++c) {
                const std::size_t idx = f * channels + c;
                const float y = alpha * (prevOut[c] + orig[idx] - prevIn[c]);
                prevIn[c] = orig[idx];
                prevOut[c] = y;
                samples[idx] = orig[idx] * dry + y * wet;
            }
        }
        break;
    }
    case win::AudioEffectType::Bandpass:
    case win::AudioEffectType::AutoWah: {
        std::vector<float> lp(channels, 0.0f), hp(channels, 0.0f);
        for (std::size_t f = 0; f < frames; ++f) {
            const float lfo = (effect == win::AudioEffectType::AutoWah)
                ? 0.5f + 0.5f * std::sin(static_cast<float>(kTwoPi * 3.0 * f / sampleRate))
                : 0.5f;
            const float alpha = std::clamp(0.05f + lfo * 0.25f, 0.02f, 0.5f);
            for (unsigned c = 0; c < channels; ++c) {
                const std::size_t idx = f * channels + c;
                lp[c] += alpha * (orig[idx] - lp[c]);
                hp[c] += 0.015f * (lp[c] - hp[c]);
                const float bp = lp[c] - hp[c];
                samples[idx] = orig[idx] * dry + bp * wet * 1.4f;
            }
        }
        break;
    }
    case win::AudioEffectType::Delay:
        processSimpleDelay(0.28f, 0.35f, 0.55f);
        break;
    case win::AudioEffectType::Echo:
        processSimpleDelay(0.36f, 0.52f, 0.65f);
        break;
    case win::AudioEffectType::Reverb:
        processSimpleDelay(0.073f, 0.58f, 0.48f);
        break;
    case win::AudioEffectType::Distortion: {
        const float drive = 1.0f + wet * 10.0f;
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const float shaped = std::tanh(orig[i] * drive);
            samples[i] = orig[i] * dry + shaped * wet;
        }
        break;
    }
    case win::AudioEffectType::Tremolo: {
        for (std::size_t f = 0; f < frames; ++f) {
            const float mod = 0.5f + 0.5f * std::sin(static_cast<float>(kTwoPi * 6.0 * f / sampleRate));
            const float g = dry + wet * mod;
            for (unsigned c = 0; c < channels; ++c) {
                samples[f * channels + c] = orig[f * channels + c] * g;
            }
        }
        break;
    }
    case win::AudioEffectType::Bitcrusher: {
        const float levels = std::max(4.0f, 32.0f - wet * 26.0f);
        const std::size_t hold = std::max<std::size_t>(1, static_cast<std::size_t>(1.0f + wet * 7.0f));
        for (std::size_t f = 0; f < frames; ++f) {
            const std::size_t srcF = (f / hold) * hold;
            for (unsigned c = 0; c < channels; ++c) {
                const float v = orig[srcF * channels + c];
                const float q = std::round(v * levels) / levels;
                samples[f * channels + c] = orig[f * channels + c] * dry + q * wet;
            }
        }
        break;
    }
    case win::AudioEffectType::Robot: {
        for (std::size_t f = 0; f < frames; ++f) {
            const float carrier = std::sin(static_cast<float>(kTwoPi * 95.0 * f / sampleRate));
            for (unsigned c = 0; c < channels; ++c) {
                const std::size_t idx = f * channels + c;
                samples[idx] = orig[idx] * dry + (orig[idx] * carrier) * wet;
            }
        }
        break;
    }
    case win::AudioEffectType::Chorus:
    case win::AudioEffectType::Flanger: {
        const float baseMs = (effect == win::AudioEffectType::Flanger) ? 3.5f : 18.0f;
        const float depthMs = (effect == win::AudioEffectType::Flanger) ? 2.5f : 6.0f;
        const float rateHz = (effect == win::AudioEffectType::Flanger) ? 0.55f : 1.15f;
        for (std::size_t f = 0; f < frames; ++f) {
            const float lfo = 0.5f + 0.5f * std::sin(static_cast<float>(kTwoPi * rateHz * f / sampleRate));
            const std::size_t d = static_cast<std::size_t>(((baseMs + lfo * depthMs) * 0.001f) * sampleRate);
            const std::size_t srcF = f > d ? f - d : 0;
            for (unsigned c = 0; c < channels; ++c) {
                const std::size_t idx = f * channels + c;
                const float mod = orig[srcF * channels + c];
                samples[idx] = orig[idx] * dry + (0.6f * orig[idx] + 0.6f * mod) * wet;
            }
        }
        break;
    }
    case win::AudioEffectType::BassBoost: {
        const float alpha = 0.04f;
        std::vector<float> low(channels, 0.0f);
        for (std::size_t f = 0; f < frames; ++f) {
            for (unsigned c = 0; c < channels; ++c) {
                const std::size_t idx = f * channels + c;
                low[c] += alpha * (orig[idx] - low[c]);
                samples[idx] = orig[idx] + low[c] * wet * 1.15f;
            }
        }
        break;
    }
    case win::AudioEffectType::None:
        break;
    }
}

std::vector<float> resampleInterleaved(const std::vector<float>& input,
                                       unsigned channels,
                                       float speedFactor) {
    if (input.empty() || channels == 0 || std::abs(speedFactor - 1.0f) < 0.001f) {
        return input;
    }
    const std::size_t inFrames = input.size() / channels;
    const std::size_t outFrames = std::max<std::size_t>(
        1, static_cast<std::size_t>(std::round(static_cast<double>(inFrames) / speedFactor)));
    std::vector<float> out(outFrames * channels, 0.0f);
    for (std::size_t f = 0; f < outFrames; ++f) {
        const double srcPos = static_cast<double>(f) * speedFactor;
        const std::size_t i0 = std::min(inFrames - 1, static_cast<std::size_t>(srcPos));
        const std::size_t i1 = std::min(inFrames - 1, i0 + 1);
        const float frac = static_cast<float>(srcPos - static_cast<double>(i0));
        for (unsigned c = 0; c < channels; ++c) {
            const float s0 = input[i0 * channels + c];
            const float s1 = input[i1 * channels + c];
            out[f * channels + c] = s0 + (s1 - s0) * frac;
        }
    }
    return out;
}

bool writeEncodedAudioFile(const std::filesystem::path& path,
                           const std::vector<float>& interleavedSamples,
                           unsigned channels,
                           unsigned sampleRate,
                           std::string* error) {
    std::string ext = toLower(path.extension().u8string());
    if (ext.empty() || ext == ".wav") {
        std::filesystem::path target = path;
        if (ext.empty()) target.replace_extension(".wav");
        return AudioConnectorWorkspace::writeWavPcm16(
            target, interleavedSamples, channels, sampleRate, error);
    }

    if (ext == ".ogg" || ext == ".flac") {
        std::vector<std::int16_t> pcm16(interleavedSamples.size());
        for (std::size_t i = 0; i < interleavedSamples.size(); ++i) {
            const float clamped = std::clamp(interleavedSamples[i], -1.0f, 1.0f);
            pcm16[i] = static_cast<std::int16_t>(std::lrint(clamped * 32767.0f));
        }
        std::vector<sf::SoundChannel> channelMap;
        if (channels == 1) {
            channelMap = {sf::SoundChannel::Mono};
        } else if (channels == 2) {
            channelMap = {sf::SoundChannel::FrontLeft, sf::SoundChannel::FrontRight};
        } else {
            channelMap.assign(channels, sf::SoundChannel::Unspecified);
        }
        sf::SoundBuffer buffer;
        if (!buffer.loadFromSamples(pcm16.data(), pcm16.size(), channels, sampleRate, channelMap)) {
            return setErr(error, "Échec de préparation du buffer audio pour export " + ext + ".");
        }
        std::error_code ec;
        if (!path.parent_path().empty()) {
            std::filesystem::create_directories(path.parent_path(), ec);
        }
        if (!buffer.saveToFile(path)) {
            return setErr(error, "Échec d'encodage " + ext + " (essayez .wav).");
        }
        return true;
    }

    return setErr(error, "Format d'export non supporté : " + ext + " (utilisez .wav, .ogg ou .flac).");
}

std::string formatDurationMmSs(float seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0f) seconds = 0.0f;
    const int totalMs = static_cast<int>(std::round(seconds * 1000.0f));
    const int mins = totalMs / 60000;
    const int secs = (totalMs % 60000) / 1000;
    const int centis = (totalMs % 1000) / 10;
    char buf[32]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d.%02d (%.2fs)", mins, secs, centis, seconds);
    return buf;
}

} // namespace

const char* soundCategoryName(win::SoundCategory category) {
    switch (category) {
    case win::SoundCategory::Master: return "Master";
    case win::SoundCategory::Music: return "Music";
    case win::SoundCategory::SFX: return "SFX";
    case win::SoundCategory::Voice: return "Voice";
    case win::SoundCategory::UI: return "UI";
    case win::SoundCategory::Ambient: return "Ambient";
    case win::SoundCategory::Count: break;
    }
    return "SFX";
}

const char* audioEffectName(win::AudioEffectType effect) {
    const int idx = static_cast<int>(effect);
    if (idx >= 0 && idx < 17) {
        return kEffectLabels[idx];
    }
    return "None";
}

nlohmann::json AudioBankEntry::toJson() const {
    return {
        {"id", id},
        {"file_path", filePath},
        {"category", soundCategoryName(category)},
        {"volume", volume},
        {"pitch", pitch},
        {"pan", pan},
        {"loop", loop},
        {"has_loop_points", hasLoopPoints},
        {"loop_start", loopStart},
        {"loop_end", loopEnd},
        {"effect", static_cast<int>(effect)},
        {"effect_mix", effectMix},
        {"trim_start", trimStart},
        {"trim_end", trimEnd},
        {"fade_in", fadeIn},
        {"fade_out", fadeOut},
        {"gain", gain},
        {"normalize", normalize},
        {"reverse", reverse},
        {"bake_pitch", bakePitch},
        {"bake_effect", bakeEffect}
    };
}

bool AudioBankEntry::fromJson(const nlohmann::json& j, std::string* error) {
    try {
        AudioBankEntry parsed;
        parsed.id = j.at("id").get<std::string>();
        parsed.filePath = j.value("file_path", std::string{});
        const std::string cat = j.value("category", std::string{"SFX"});
        if (cat == "Music") parsed.category = win::SoundCategory::Music;
        else if (cat == "Voice") parsed.category = win::SoundCategory::Voice;
        else if (cat == "UI") parsed.category = win::SoundCategory::UI;
        else if (cat == "Ambient") parsed.category = win::SoundCategory::Ambient;
        else parsed.category = win::SoundCategory::SFX;

        parsed.volume = std::clamp(j.value("volume", 1.0f), 0.0f, 2.0f);
        parsed.pitch = std::clamp(j.value("pitch", 1.0f), 0.1f, 4.0f);
        parsed.pan = std::clamp(j.value("pan", 0.0f), -1.0f, 1.0f);
        parsed.loop = j.value("loop", false);
        parsed.hasLoopPoints = j.value("has_loop_points", false);
        parsed.loopStart = std::max(0.0f, j.value("loop_start", 0.0f));
        parsed.loopEnd = std::max(0.0f, j.value("loop_end", 0.0f));
        const int eff = j.value("effect", 0);
        parsed.effect = (eff >= 0 && eff < 17)
            ? static_cast<win::AudioEffectType>(eff)
            : win::AudioEffectType::None;
        parsed.effectMix = std::clamp(j.value("effect_mix", 0.5f), 0.0f, 1.0f);

        parsed.trimStart = std::max(0.0f, j.value("trim_start", 0.0f));
        parsed.trimEnd = std::max(0.0f, j.value("trim_end", 0.0f));
        parsed.fadeIn = std::max(0.0f, j.value("fade_in", 0.0f));
        parsed.fadeOut = std::max(0.0f, j.value("fade_out", 0.0f));
        parsed.gain = std::clamp(j.value("gain", 1.0f), 0.05f, 4.0f);
        parsed.normalize = j.value("normalize", false);
        parsed.reverse = j.value("reverse", false);
        parsed.bakePitch = j.value("bake_pitch", true);
        parsed.bakeEffect = j.value("bake_effect", true);

        if (parsed.id.empty()) {
            return setErr(error, "Audio bank entry id cannot be empty");
        }
        *this = std::move(parsed);
        return true;
    } catch (const std::exception& ex) {
        return setErr(error, std::string("Invalid audio bank entry: ") + ex.what());
    }
}

bool AudioBankDocument::validate(std::string* error) const {
    if (name.empty()) {
        return setErr(error, "Audio bank name cannot be empty");
    }
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].id.empty()) {
            return setErr(error, "Audio entry id cannot be empty");
        }
        for (std::size_t j = i + 1; j < entries.size(); ++j) {
            if (entries[i].id == entries[j].id) {
                return setErr(error, "Duplicate audio entry id: " + entries[i].id);
            }
        }
    }
    return true;
}

nlohmann::json AudioBankDocument::toJson() const {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& e : entries) {
        arr.push_back(e.toJson());
    }
    return {
        {"format", "wintools.audiobank"},
        {"version", CurrentVersion},
        {"name", name},
        {"entries", std::move(arr)}
    };
}

bool AudioBankDocument::fromJson(const nlohmann::json& j, std::string* error) {
    try {
        if (j.at("format").get<std::string>() != "wintools.audiobank") {
            return setErr(error, "Unsupported audio bank format");
        }
        if (j.at("version").get<int>() != CurrentVersion) {
            return setErr(error, "Unsupported audio bank version");
        }
        AudioBankDocument parsed;
        parsed.name = j.value("name", std::string{"AudioBank"});
        if (j.contains("entries") && j["entries"].is_array()) {
            for (const auto& item : j["entries"]) {
                AudioBankEntry entry;
                if (!entry.fromJson(item, error)) {
                    return false;
                }
                parsed.entries.push_back(std::move(entry));
            }
        }
        if (!parsed.validate(error)) {
            return false;
        }
        *this = std::move(parsed);
        return true;
    } catch (const std::exception& ex) {
        return setErr(error, std::string("Invalid audio bank document: ") + ex.what());
    }
}

bool AudioBankDocument::load(const std::filesystem::path& path, std::string* error) {
    if (error) error->clear();
    std::ifstream in(path);
    if (!in) {
        return setErr(error, "Cannot open audio bank: " + path.u8string());
    }
    try {
        nlohmann::json j;
        in >> j;
        return fromJson(j, error);
    } catch (const std::exception& ex) {
        return setErr(error, std::string("Cannot parse audio bank: ") + ex.what());
    }
}

bool AudioBankDocument::save(const std::filesystem::path& path, std::string* error) const {
    if (error) error->clear();
    if (!validate(error)) {
        return false;
    }
    std::error_code ec;
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path);
    if (!out) {
        return setErr(error, "Cannot write audio bank: " + path.u8string());
    }
    out << toJson().dump(2) << '\n';
    if (!out) {
        return setErr(error, "Failed while writing audio bank: " + path.u8string());
    }
    return true;
}

const AudioBankEntry* AudioBankDocument::find(const std::string& id) const {
    for (const auto& e : entries) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

AudioBankEntry* AudioBankDocument::find(const std::string& id) {
    for (auto& e : entries) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

std::vector<std::string> AudioBankDocument::getIds(int categoryFilter) const {
    std::vector<std::string> ids;
    ids.reserve(entries.size());
    for (const auto& e : entries) {
        if (categoryFilter > 0 && categoryFilter <= 5 &&
            e.category != kCategories[categoryFilter - 1]) {
            continue;
        }
        ids.push_back(e.id);
    }
    return ids;
}

std::filesystem::path AudioBankDocument::resolvePath(
    const AudioBankEntry& entry, const std::filesystem::path& bankPath) const {
    std::filesystem::path p = std::filesystem::u8path(entry.filePath);
    if (p.is_relative() && !bankPath.empty()) {
        return bankPath.parent_path() / p;
    }
    return p;
}

// =========================================================================
// Helpers statiques (durée & export WAV)
// =========================================================================

float AudioConnectorWorkspace::computeEffectiveDuration(const AudioBankEntry& entry,
                                                        float sourceDurationSec) noexcept {
    if (sourceDurationSec <= 0.0f) return 0.0f;
    const float start = std::clamp(entry.trimStart, 0.0f, sourceDurationSec);
    const float end = (entry.trimEnd > start && entry.trimEnd <= sourceDurationSec)
        ? entry.trimEnd
        : sourceDurationSec;
    const float trimmed = std::max(0.0f, end - start);
    const float pitch = std::clamp(entry.pitch, 0.1f, 4.0f);
    return trimmed / pitch;
}

bool AudioConnectorWorkspace::writeWavPcm16(const std::filesystem::path& path,
                                            const std::vector<float>& interleavedSamples,
                                            unsigned channels,
                                            unsigned sampleRate,
                                            std::string* error) {
    if (channels == 0 || sampleRate == 0 || interleavedSamples.empty()) {
        return setErr(error, "Données audio invalides pour l'écriture WAV.");
    }
    std::error_code ec;
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        return setErr(error, "Impossible d'écrire le fichier WAV : " + path.u8string());
    }

    const std::uint16_t bitsPerSample = 16;
    const std::uint16_t blockAlign = static_cast<std::uint16_t>(channels * (bitsPerSample / 8));
    const std::uint32_t byteRate = sampleRate * blockAlign;
    const std::uint32_t dataBytes = static_cast<std::uint32_t>(interleavedSamples.size() * 2);

    out.write("RIFF", 4);
    writeU32LE(out, 36u + dataBytes);
    out.write("WAVE", 4);

    out.write("fmt ", 4);
    writeU32LE(out, 16u);
    writeU16LE(out, 1u); // PCM
    writeU16LE(out, static_cast<std::uint16_t>(channels));
    writeU32LE(out, sampleRate);
    writeU32LE(out, byteRate);
    writeU16LE(out, blockAlign);
    writeU16LE(out, bitsPerSample);

    out.write("data", 4);
    writeU32LE(out, dataBytes);

    std::vector<std::int16_t> pcm16(interleavedSamples.size());
    for (std::size_t i = 0; i < interleavedSamples.size(); ++i) {
        const float clamped = std::clamp(interleavedSamples[i], -1.0f, 1.0f);
        pcm16[i] = static_cast<std::int16_t>(std::lrint(clamped * 32767.0f));
    }
    out.write(reinterpret_cast<const char*>(pcm16.data()),
              static_cast<std::streamsize>(pcm16.size() * sizeof(std::int16_t)));
    if (!out) {
        return setErr(error, "Erreur pendant l'écriture WAV : " + path.u8string());
    }
    return true;
}

// =========================================================================
// AudioConnectorWorkspace
// =========================================================================

AudioConnectorWorkspace::Snapshot AudioConnectorWorkspace::captureSnapshot() const {
    return {m_document, m_selectedIndex};
}

void AudioConnectorWorkspace::applySnapshot(const Snapshot& snap) {
    m_document = snap.document;
    if (m_document.entries.empty()) {
        m_selectedIndex = -1;
    } else {
        m_selectedIndex = std::clamp(snap.selectedIndex, 0,
                                     static_cast<int>(m_document.entries.size()) - 1);
    }
    copyStr(m_bankName, m_document.name);
    m_lastSelected = -1;
    m_cachedWaveformKey.clear();
    m_dirty = true;
    syncBuffersFromSelection();
    refreshSelectedAudioInfo(true);
}

void AudioConnectorWorkspace::pushHistory(const char* label) {
    m_history.push(captureSnapshot(), label ? label : "Modification audio");
}

void AudioConnectorWorkspace::beginEditTransaction() {
    if (!m_editTransaction) {
        m_editTransaction = captureSnapshot();
        m_editTransactionDirty = false;
    }
}

void AudioConnectorWorkspace::finishEditTransaction(const char* label) {
    if (m_editTransaction && m_editTransactionDirty) {
        m_history.push(*m_editTransaction, label ? label : "Réglage audio");
    }
    m_editTransaction.reset();
    m_editTransactionDirty = false;
}

void AudioConnectorWorkspace::undo() {
    finishEditTransaction("Réglage audio");
    Snapshot restored;
    if (m_history.undo(captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Action audio annulée.";
    }
}

void AudioConnectorWorkspace::redo() {
    finishEditTransaction("Réglage audio");
    Snapshot restored;
    if (m_history.redo(captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Action audio rétablie.";
    }
}

void AudioConnectorWorkspace::jumpToUndo(std::size_t idx) {
    finishEditTransaction("Réglage audio");
    Snapshot restored;
    if (m_history.jumpToUndo(idx, captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Retour à l'étape audio sélectionnée.";
    }
}

void AudioConnectorWorkspace::jumpToRedo(std::size_t idx) {
    finishEditTransaction("Réglage audio");
    Snapshot restored;
    if (m_history.jumpToRedo(idx, captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Étape audio rétablie.";
    }
}

void AudioConnectorWorkspace::bindAudioManager(win::AudioManager* audio) {
    m_audio = audio;
    copyStr(m_bankName, m_document.name);
}

void AudioConnectorWorkspace::newBank() {
    stopAll();
    pushHistory("Nouvelle banque audio");
    m_editTransaction.reset();
    m_editTransactionDirty = false;
    m_document = {};
    m_bankPath.clear();
    m_selectedIndex = -1;
    m_lastSelected = -1;
    m_selectedInfo = {};
    m_cachedWaveformKey.clear();
    m_dirty = false;
    copyStr(m_bankName, m_document.name);
    m_editId.fill('\0');
    m_editPath.fill('\0');
    m_status = "Nouvelle banque audio prête (ajoutez un fichier ou créez un SFX avec le synthé).";
}

bool AudioConnectorWorkspace::loadBank(const std::filesystem::path& path, std::string* error) {
    AudioBankDocument loaded;
    if (!loaded.load(path, error)) {
        m_status = error ? *error : "Impossible de charger la banque audio.";
        return false;
    }
    stopAll();
    m_history.clear();
    m_editTransaction.reset();
    m_editTransactionDirty = false;
    m_document = std::move(loaded);
    m_bankPath = path;
    m_selectedIndex = m_document.entries.empty() ? -1 : 0;
    m_lastSelected = -1;
    m_cachedWaveformKey.clear();
    m_dirty = false;
    copyStr(m_bankName, m_document.name);
    syncBuffersFromSelection();
    refreshSelectedAudioInfo(true);
    m_status = "Banque audio chargée : " + path.filename().u8string();
    return true;
}

bool AudioConnectorWorkspace::saveBank(std::string* error) {
    if (m_bankPath.empty()) {
        return setErr(error, "Utilisez 'Enregistrer sous...' pour choisir le chemin de la banque.");
    }
    return saveBankAs(m_bankPath, error);
}

bool AudioConnectorWorkspace::saveBankAs(const std::filesystem::path& path, std::string* error) {
    if (!m_document.save(path, error)) {
        m_status = error ? *error : "Échec de sauvegarde de la banque audio.";
        return false;
    }
    m_bankPath = path;
    m_dirty = false;
    m_status = "Banque audio sauvegardée : " + path.filename().u8string();
    return true;
}

std::string AudioConnectorWorkspace::makeUniqueId(const std::string& base) const {
    std::string clean = base.empty() ? "sound" : base;
    for (char& c : clean) {
        if (c == ' ') c = '_';
    }
    if (!m_document.find(clean)) {
        return clean;
    }
    for (int i = 2; i < 9999; ++i) {
        const std::string candidate = clean + "_" + std::to_string(i);
        if (!m_document.find(candidate)) {
            return candidate;
        }
    }
    return clean + "_x";
}

bool AudioConnectorWorkspace::addReference(
    const std::filesystem::path& audioFile,
    win::SoundCategory category,
    std::string* error) {
    if (audioFile.empty()) {
        return setErr(error, "Chemin audio vide.");
    }
    pushHistory("Ajout référence audio");
    AudioBankEntry entry;
    entry.id = makeUniqueId(audioFile.stem().u8string());
    entry.category = category;
    entry.loop = (category == win::SoundCategory::Music ||
                  category == win::SoundCategory::Ambient);

    if (!m_bankPath.empty()) {
        std::error_code ec;
        const auto rel = std::filesystem::relative(audioFile, m_bankPath.parent_path(), ec);
        entry.filePath = (!ec && !rel.empty()) ? rel.u8string() : audioFile.u8string();
    } else {
        entry.filePath = audioFile.u8string();
    }

    m_document.entries.push_back(std::move(entry));
    m_selectedIndex = static_cast<int>(m_document.entries.size()) - 1;
    m_lastSelected = -1;
    m_cachedWaveformKey.clear();
    m_dirty = true;
    syncBuffersFromSelection();
    refreshSelectedAudioInfo(true);
    m_status = "Audio ajouté : " + m_document.entries.back().id;
    return true;
}

bool AudioConnectorWorkspace::updateEntry(std::size_t index,
                                          const AudioBankEntry& entry,
                                          std::string* error) {
    if (index >= m_document.entries.size()) {
        return setErr(error, "Aucune entrée audio sélectionnée.");
    }
    if (entry.id != m_document.entries[index].id) {
        return setErr(error, "Changing an audio entry id is not supported.");
    }
    AudioBankDocument candidate = m_document;
    candidate.entries[index] = entry;
    if (!candidate.validate(error)) {
        return false;
    }
    if (m_document.entries[index].toJson() == entry.toJson()) {
        return true;
    }
    pushHistory("Modifier entrée audio");
    m_document.entries[index] = entry;
    m_dirty = true;
    m_cachedWaveformKey.clear();
    refreshSelectedAudioInfo(true);
    if (m_audio && m_audio->isLoaded(entry.id)) {
        m_audio->unload(entry.id);
    }
    return true;
}

bool AudioConnectorWorkspace::removeEntry(std::size_t index) {
    if (index >= m_document.entries.size()) {
        return false;
    }
    const auto id = m_document.entries[index].id;
    stopPreview(id);
    if (m_audio && m_audio->isLoaded(id)) {
        m_audio->unload(id);
    }
    pushHistory("Supprimer entrée audio");
    m_document.entries.erase(m_document.entries.begin() +
                             static_cast<std::ptrdiff_t>(index));
    m_selectedIndex = m_document.entries.empty() ? -1 :
        std::min(static_cast<int>(index), static_cast<int>(m_document.entries.size()) - 1);
    m_dirty = true;
    syncBuffersFromSelection();
    return true;
}

bool AudioConnectorWorkspace::exportEditedAudio(const AudioBankEntry& entry,
                                                const std::filesystem::path& outputPath,
                                                std::string* error) const {
    if (outputPath.empty()) {
        return setErr(error, "Chemin d'export audio vide.");
    }
    const auto resolved = m_document.resolvePath(entry, m_bankPath);
    std::vector<float> samples;
    unsigned channels = 0;
    unsigned sampleRate = 0;
    std::uint64_t frames = 0;
    if (!decodeAudioFileFloat(resolved, samples, channels, sampleRate, frames, error)) {
        return false;
    }

    const float fullDuration = static_cast<float>(frames) / static_cast<float>(sampleRate);
    const float startSec = std::clamp(entry.trimStart, 0.0f, fullDuration);
    const float endSec = (entry.trimEnd > startSec && entry.trimEnd <= fullDuration)
        ? entry.trimEnd
        : fullDuration;
    const std::size_t startFrame = std::min<std::size_t>(
        static_cast<std::size_t>(frames > 0 ? frames - 1 : 0),
        static_cast<std::size_t>(startSec * sampleRate));
    const std::size_t endFrame = std::clamp<std::size_t>(
        static_cast<std::size_t>(endSec * sampleRate),
        startFrame + 1,
        static_cast<std::size_t>(frames));

    std::vector<float> edited(
        samples.begin() + static_cast<std::ptrdiff_t>(startFrame * channels),
        samples.begin() + static_cast<std::ptrdiff_t>(endFrame * channels));

    if (entry.reverse) {
        const std::size_t outFrames = edited.size() / channels;
        for (std::size_t f = 0; f < outFrames / 2; ++f) {
            const std::size_t o = outFrames - 1 - f;
            for (unsigned c = 0; c < channels; ++c) {
                std::swap(edited[f * channels + c], edited[o * channels + c]);
            }
        }
    }

    if (entry.bakePitch && std::abs(entry.pitch - 1.0f) > 0.001f) {
        edited = resampleInterleaved(edited, channels, std::clamp(entry.pitch, 0.25f, 2.5f));
    }

    if (entry.bakeEffect && entry.effect != win::AudioEffectType::None) {
        applyOfflineEffect(edited, channels, sampleRate, entry.effect, entry.effectMix);
    }

    // Fade in / out
    const std::size_t outFrames = edited.size() / channels;
    const std::size_t fadeInFrames = std::min(outFrames, static_cast<std::size_t>(std::max(0.0f, entry.fadeIn) * sampleRate));
    const std::size_t fadeOutFrames = std::min(outFrames, static_cast<std::size_t>(std::max(0.0f, entry.fadeOut) * sampleRate));
    for (std::size_t f = 0; f < fadeInFrames; ++f) {
        const float g = static_cast<float>(f) / static_cast<float>(std::max<std::size_t>(1, fadeInFrames));
        for (unsigned c = 0; c < channels; ++c) edited[f * channels + c] *= g;
    }
    for (std::size_t f = 0; f < fadeOutFrames; ++f) {
        const float g = static_cast<float>(fadeOutFrames - f) / static_cast<float>(std::max<std::size_t>(1, fadeOutFrames));
        const std::size_t idxF = outFrames - fadeOutFrames + f;
        for (unsigned c = 0; c < channels; ++c) edited[idxF * channels + c] *= g;
    }

    // Gain + Volume + Pan stéréo
    const float totalGain = std::max(0.0f, entry.gain * entry.volume);
    const float pan = std::clamp(entry.pan, -1.0f, 1.0f);
    const float leftPan = (channels >= 2) ? std::min(1.0f, 1.0f - pan) : 1.0f;
    const float rightPan = (channels >= 2) ? std::min(1.0f, 1.0f + pan) : 1.0f;
    for (std::size_t f = 0; f < outFrames; ++f) {
        for (unsigned c = 0; c < channels; ++c) {
            float g = totalGain;
            if (channels >= 2) g *= (c == 0 ? leftPan : (c == 1 ? rightPan : 1.0f));
            edited[f * channels + c] *= g;
        }
    }

    if (entry.normalize) {
        float peak = 0.0f;
        for (float s : edited) peak = std::max(peak, std::abs(s));
        if (peak > 0.0001f) {
            const float factor = 0.98f / peak;
            for (float& s : edited) s *= factor;
        }
    }

    return writeEncodedAudioFile(outputPath, edited, channels, sampleRate, error);
}

bool AudioConnectorWorkspace::applyAndReplaceSelected(const std::filesystem::path& outputPath,
                                                      std::string* error) {
    if (m_selectedIndex < 0 || m_selectedIndex >= static_cast<int>(m_document.entries.size())) {
        return setErr(error, "Aucune entrée audio sélectionnée.");
    }
    return applyAndReplaceEntry(static_cast<std::size_t>(m_selectedIndex),
                                outputPath, error);
}

bool AudioConnectorWorkspace::applyAndReplaceEntry(
    std::size_t index, const std::filesystem::path& outputPath,
    std::string* error) {
    if (index >= m_document.entries.size()) {
        return setErr(error, "Aucune entrée audio sélectionnée.");
    }
    const auto entryCopy = m_document.entries[index];
    if (!exportEditedAudio(entryCopy, outputPath, error)) {
        m_status = error ? *error : "Échec de l'export audio.";
        return false;
    }
    pushHistory("Appliquer édition audio");
    m_selectedIndex = static_cast<int>(index);
    auto& e = m_document.entries[index];
    if (!m_bankPath.empty()) {
        std::error_code ec;
        const auto rel = std::filesystem::relative(outputPath, m_bankPath.parent_path(), ec);
        e.filePath = (!ec && !rel.empty()) ? rel.u8string() : outputPath.u8string();
    } else {
        e.filePath = outputPath.u8string();
    }
    e.trimStart = 0.0f;
    e.trimEnd = 0.0f;
    e.fadeIn = 0.0f;
    e.fadeOut = 0.0f;
    e.gain = 1.0f;
    e.normalize = false;
    e.reverse = false;
    if (e.bakePitch) e.pitch = 1.0f;
    if (e.bakeEffect) e.effect = win::AudioEffectType::None;
    m_dirty = true;
    m_cachedWaveformKey.clear();
    m_lastSelected = m_selectedIndex;
    syncBuffersFromSelection();
    refreshSelectedAudioInfo(true);
    if (m_audio && m_audio->isLoaded(e.id)) {
        m_audio->unload(e.id);
    }
    m_status = "Audio édité et enregistré : " + outputPath.filename().u8string();
    return true;
}

bool AudioConnectorWorkspace::generateSynthWav(const std::filesystem::path& outputPath,
                                               int waveform,
                                               float frequencyHz,
                                               float endFrequencyHz,
                                               float durationSec,
                                               float amplitude,
                                               float decay,
                                               bool addToBank,
                                               std::string* error) {
    const unsigned sampleRate = 44100;
    const unsigned channels = 1;
    const float dur = std::clamp(durationSec, 0.03f, 10.0f);
    const std::size_t frames = std::max<std::size_t>(1, static_cast<std::size_t>(dur * sampleRate));
    const float f0 = std::clamp(frequencyHz, 20.0f, 16000.0f);
    const float f1 = std::clamp(endFrequencyHz, 20.0f, 16000.0f);
    const float amp = std::clamp(amplitude, 0.05f, 1.0f);
    const float dec = std::max(0.0f, decay);

    std::vector<float> samples(frames, 0.0f);
    std::mt19937 rng(static_cast<unsigned>(frames) ^ 0x9E3779B9u);
    std::uniform_real_distribution<float> noise(-1.0f, 1.0f);

    double phase = 0.0;
    for (std::size_t i = 0; i < frames; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(frames);
        const float freq = f0 + (f1 - f0) * t;
        phase += static_cast<double>(freq) / static_cast<double>(sampleRate);
        const double frac = phase - std::floor(phase);
        float s = 0.0f;
        switch (waveform) {
        case 0: s = static_cast<float>(std::sin(kTwoPi * frac)); break;
        case 1: s = (frac < 0.5) ? 1.0f : -1.0f; break;
        case 2: s = static_cast<float>(4.0 * std::abs(frac - 0.5) - 1.0); break;
        case 3: s = static_cast<float>(2.0 * frac - 1.0); break;
        case 4: s = noise(rng); break;
        default: s = static_cast<float>(std::sin(kTwoPi * frac)); break;
        }
        const float env = std::exp(-dec * t) * std::min(1.0f, static_cast<float>(i) / 128.0f);
        samples[i] = s * amp * env;
    }

    if (!writeEncodedAudioFile(outputPath, samples, channels, sampleRate, error)) {
        return false;
    }
    if (addToBank) {
        addReference(outputPath, win::SoundCategory::SFX, error);
    }
    m_status = "SFX créé : " + outputPath.filename().u8string();
    return true;
}

bool AudioConnectorWorkspace::ensureLoadedInManager(
    const AudioBankEntry& entry, std::string* error) {
    if (!m_audio) {
        return setErr(error, "AudioManager non initialisé.");
    }
    if (!m_audio->isInitialized() && !m_audio->initialize()) {
        return setErr(error, "Impossible d'initialiser AudioManager.");
    }
    const auto resolved = m_document.resolvePath(entry, m_bankPath);
    if (!std::filesystem::exists(resolved)) {
        return setErr(error, "Fichier audio introuvable : " + resolved.u8string());
    }
    if (m_audio->isLoaded(entry.id)) {
        m_audio->unload(entry.id);
    }
    const bool ok = (entry.category == win::SoundCategory::Music)
        ? m_audio->loadMusic(entry.id, resolved.u8string())
        : m_audio->loadSound(entry.id, resolved.u8string());
    if (!ok) {
        return setErr(error, "Échec de chargement audio via AudioManager : " + resolved.u8string());
    }
    applyRuntimeParams(entry);
    return true;
}

void AudioConnectorWorkspace::applyRuntimeParams(const AudioBankEntry& entry) {
    if (!m_audio || !m_audio->isLoaded(entry.id)) {
        return;
    }
    m_audio->setVolume(entry.id, entry.volume);
    m_audio->setPitch(entry.id, entry.pitch);
    m_audio->setPan(entry.id, entry.pan);
    m_audio->setLooping(entry.id, entry.loop);
    if (entry.hasLoopPoints && entry.loopEnd > entry.loopStart) {
        m_audio->setLoopPoints(entry.id, entry.loopStart, entry.loopEnd);
    }
    m_audio->clearEffects(entry.id);
    if (entry.effect != win::AudioEffectType::None) {
        m_audio->addEffect(entry.id, entry.effect, entry.effectMix);
    }
}

void AudioConnectorWorkspace::playPreview(const std::string& id) {
    const AudioBankEntry* entry = m_document.find(id);
    if (!entry) {
        m_status = "Son introuvable dans la banque : " + id;
        return;
    }
    std::string error;
    if (!ensureLoadedInManager(*entry, &error)) {
        m_status = error;
        return;
    }
    if (entry->category == win::SoundCategory::Music) {
        m_audio->playMusic(entry->id, entry->volume, entry->loop);
    } else {
        m_audio->play(entry->id, entry->volume, entry->loop);
    }
    m_status = "Lecture : " + entry->id;
}

void AudioConnectorWorkspace::stopPreview(const std::string& id) {
    if (m_audio && m_audio->isLoaded(id)) {
        m_audio->stop(id);
    }
}

void AudioConnectorWorkspace::stopAll() {
    if (m_audio && m_audio->isInitialized()) {
        m_audio->stopAll();
    }
}

void AudioConnectorWorkspace::update() {
    if (m_audio && m_audio->isInitialized()) {
        m_audio->update();
    }
}

void AudioConnectorWorkspace::syncBuffersFromSelection() {
    if (m_selectedIndex >= 0 &&
        m_selectedIndex < static_cast<int>(m_document.entries.size())) {
        const auto& e = m_document.entries[static_cast<std::size_t>(m_selectedIndex)];
        copyStr(m_editId, e.id);
        copyStr(m_editPath, e.filePath);
        m_lastSelected = m_selectedIndex;
        refreshSelectedAudioInfo(false);
    } else {
        m_editId.fill('\0');
        m_editPath.fill('\0');
        m_lastSelected = -1;
        m_selectedInfo = {};
        m_cachedWaveformKey.clear();
    }
}

void AudioConnectorWorkspace::refreshSelectedAudioInfo(bool force) {
    if (m_selectedIndex < 0 || m_selectedIndex >= static_cast<int>(m_document.entries.size())) {
        m_selectedInfo = {};
        m_cachedWaveformKey.clear();
        return;
    }
    const auto& e = m_document.entries[static_cast<std::size_t>(m_selectedIndex)];
    const auto resolved = m_document.resolvePath(e, m_bankPath);
    const std::string key = resolved.u8string();
    if (!force && key == m_cachedWaveformKey) {
        return;
    }
    m_cachedWaveformKey = key;
    m_selectedInfo = analyzeAudioFile(resolved);
}

void AudioConnectorWorkspace::renderVisualizerPanel(const AudioBankEntry* entry, float height) {
    ImGui::BeginChild("audio-visualizer", ImVec2(0.f, height), true, ImGuiWindowFlags_NoScrollbar);
    ImGui::TextUnformatted("VISUALISEUR & FORME D'ONDE");

    float sourceDur = m_selectedInfo.valid ? m_selectedInfo.durationSec : 0.0f;
    if (sourceDur <= 0.0f && entry && m_audio && m_audio->isLoaded(entry->id)) {
        sourceDur = m_audio->getSoundDuration(entry->id);
    }
    const bool playing = entry && m_audio && m_audio->isLoaded(entry->id) && m_audio->isPlaying(entry->id);
    const float rawPos = (entry && m_audio && m_audio->isLoaded(entry->id))
        ? m_audio->getSoundPosition(entry->id)
        : 0.0f;
    const float peak = (m_audio && m_audio->isInitialized()) ? std::clamp(m_audio->getPeakLevel(), 0.0f, 1.0f) : 0.0f;

    if (entry && sourceDur > 0.0f) {
        const float effDur = computeEffectiveDuration(*entry, sourceDur);
        ImGui::SameLine();
        ImGui::TextDisabled("  |  Source : %s  |  Finale : %s  |  Pos : %.2fs",
                            formatDurationMmSs(sourceDur).c_str(),
                            formatDurationMmSs(effDur).c_str(),
                            rawPos);
    }

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float meterWidth = 132.f;
    const float waveWidth = std::max(80.f, avail.x - meterWidth - 10.f);
    const float canvasH = std::max(54.f, avail.y - 4.f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    // Fond forme d'onde
    const ImVec2 waveEnd(origin.x + waveWidth, origin.y + canvasH);
    draw->AddRectFilled(origin, waveEnd, IM_COL32(18, 22, 30, 255), 4.0f);
    draw->AddRect(origin, waveEnd, IM_COL32(62, 74, 96, 255), 4.0f);

    const float midY = origin.y + canvasH * 0.5f;
    draw->AddLine(ImVec2(origin.x + 2.f, midY), ImVec2(waveEnd.x - 2.f, midY),
                  IM_COL32(70, 82, 102, 140), 1.0f);

    if (m_selectedInfo.valid && !m_selectedInfo.waveformMax.empty()) {
        const std::size_t n = m_selectedInfo.waveformMax.size();
        const float barW = (waveWidth - 8.f) / static_cast<float>(n);
        for (std::size_t i = 0; i < n; ++i) {
            const float x = origin.x + 4.f + static_cast<float>(i) * barW;
            const float yHi = midY - m_selectedInfo.waveformMax[i] * (canvasH * 0.44f);
            const float yLo = midY - m_selectedInfo.waveformMin[i] * (canvasH * 0.44f);
            draw->AddLine(ImVec2(x, yHi), ImVec2(x, yLo),
                          playing ? IM_COL32(84, 198, 255, 235) : IM_COL32(92, 148, 212, 210),
                          std::max(1.0f, barW * 0.8f));
        }
    } else if (entry && !m_selectedInfo.error.empty()) {
        draw->AddText(ImVec2(origin.x + 12.f, midY - 7.f),
                      IM_COL32(220, 120, 110, 255), m_selectedInfo.error.c_str());
    } else {
        draw->AddText(ImVec2(origin.x + 12.f, midY - 7.f),
                      IM_COL32(130, 142, 165, 220), "Aucune onde chargée.");
    }

    // Régions trim & loop + curseur de lecture
    if (entry && sourceDur > 0.0f) {
        const float trimS = std::clamp(entry->trimStart, 0.0f, sourceDur);
        const float trimE = (entry->trimEnd > trimS && entry->trimEnd <= sourceDur) ? entry->trimEnd : sourceDur;
        const float xTrimS = origin.x + 4.f + (trimS / sourceDur) * (waveWidth - 8.f);
        const float xTrimE = origin.x + 4.f + (trimE / sourceDur) * (waveWidth - 8.f);
        if (trimS > 0.001f) {
            draw->AddRectFilled(ImVec2(origin.x + 2.f, origin.y + 2.f),
                                ImVec2(xTrimS, waveEnd.y - 2.f),
                                IM_COL32(0, 0, 0, 145));
        }
        if (trimE < sourceDur - 0.001f) {
            draw->AddRectFilled(ImVec2(xTrimE, origin.y + 2.f),
                                ImVec2(waveEnd.x - 2.f, waveEnd.y - 2.f),
                                IM_COL32(0, 0, 0, 145));
        }
        draw->AddLine(ImVec2(xTrimS, origin.y + 2.f), ImVec2(xTrimS, waveEnd.y - 2.f),
                      IM_COL32(255, 190, 72, 230), 2.0f);
        draw->AddLine(ImVec2(xTrimE, origin.y + 2.f), ImVec2(xTrimE, waveEnd.y - 2.f),
                      IM_COL32(255, 190, 72, 230), 2.0f);

        if (entry->loop && entry->hasLoopPoints && entry->loopEnd > entry->loopStart) {
            const float lx0 = origin.x + 4.f + (std::clamp(entry->loopStart, 0.f, sourceDur) / sourceDur) * (waveWidth - 8.f);
            const float lx1 = origin.x + 4.f + (std::clamp(entry->loopEnd, 0.f, sourceDur) / sourceDur) * (waveWidth - 8.f);
            draw->AddRectFilled(ImVec2(lx0, origin.y + 2.f), ImVec2(lx1, waveEnd.y - 2.f),
                                IM_COL32(60, 210, 130, 38));
            draw->AddLine(ImVec2(lx0, origin.y + 2.f), ImVec2(lx0, waveEnd.y - 2.f),
                          IM_COL32(72, 230, 145, 220), 1.5f);
            draw->AddLine(ImVec2(lx1, origin.y + 2.f), ImVec2(lx1, waveEnd.y - 2.f),
                          IM_COL32(72, 230, 145, 220), 1.5f);
        }

        const float playT = std::clamp(rawPos / sourceDur, 0.0f, 1.0f);
        const float px = origin.x + 4.f + playT * (waveWidth - 8.f);
        draw->AddLine(ImVec2(px, origin.y + 1.f), ImVec2(px, waveEnd.y - 1.f),
                      IM_COL32(255, 92, 92, 255), 2.0f);
    }

    // Visualiseur barres + crête (en bas à droite)
    const ImVec2 meterOrigin(waveEnd.x + 10.f, origin.y);
    const ImVec2 meterEnd(meterOrigin.x + meterWidth, origin.y + canvasH);
    draw->AddRectFilled(meterOrigin, meterEnd, IM_COL32(18, 22, 30, 255), 4.0f);
    draw->AddRect(meterOrigin, meterEnd, IM_COL32(62, 74, 96, 255), 4.0f);

    m_vizPhase += ImGui::GetIO().DeltaTime * 9.0f;
    const std::size_t bars = m_vizBars.size();
    const float bStep = (meterWidth - 10.f) / static_cast<float>(bars);
    for (std::size_t i = 0; i < bars; ++i) {
        const float shape = 0.55f + 0.45f * std::sin(m_vizPhase + static_cast<float>(i) * 0.58f);
        const float target = playing ? std::clamp(peak * (0.35f + shape * 0.85f), 0.05f, 1.0f) : 0.02f;
        m_vizBars[i] += (target - m_vizBars[i]) * std::min(1.0f, ImGui::GetIO().DeltaTime * 14.0f);
        const float bh = std::max(2.0f, m_vizBars[i] * (canvasH - 18.f));
        const float bx = meterOrigin.x + 5.f + static_cast<float>(i) * bStep;
        const ImU32 col = m_vizBars[i] > 0.82f
            ? IM_COL32(255, 96, 86, 240)
            : (m_vizBars[i] > 0.55f ? IM_COL32(255, 200, 74, 235) : IM_COL32(72, 218, 162, 235));
        draw->AddRectFilled(ImVec2(bx, meterEnd.y - 4.f - bh),
                            ImVec2(bx + std::max(1.5f, bStep - 1.5f), meterEnd.y - 4.f),
                            col, 1.0f);
    }
    char peakLabel[24]{};
    std::snprintf(peakLabel, sizeof(peakLabel), "Peak %.0f%%", peak * 100.0f);
    draw->AddText(ImVec2(meterOrigin.x + 6.f, meterOrigin.y + 3.f),
                  IM_COL32(205, 218, 240, 230), peakLabel);

    ImGui::Dummy(ImVec2(avail.x, canvasH));
    ImGui::EndChild();
}

void AudioConnectorWorkspace::renderUi() {
    const float topInset = m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight();
    const ImVec2 avail = ImGui::GetIO().DisplaySize;
    const float barHeight = 42.f;

    ImGui::SetNextWindowPos(ImVec2(0.f, topInset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(avail.x, std::max(100.f, avail.y - topInset)), ImGuiCond_Always);
    if (!ImGui::Begin("Connecteur Audio (WinEngine AudioManager)", nullptr,
                      ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                      ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                      ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::End();
        return;
    }

    // Header bar
    ImGui::TextUnformatted("STUDIO AUDIO  |  Banque, Édition, Export WAV/OGG/FLAC & Synthé SFX");
    ImGui::SetNextItemWidth(180.f);
    if (ImGui::InputText("Nom banque", m_bankName.data(), m_bankName.size())) {
        if (ImGui::IsItemActivated()) beginEditTransaction();
        m_document.name = m_bankName.data();
        m_dirty = true;
        m_editTransactionDirty = true;
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) finishEditTransaction("Renommer banque audio");
    ImGui::SameLine();
    if (ImGui::Button("Nouvelle")) newBank();
    ImGui::SameLine();
    if (ImGui::Button("Ouvrir banque...") && m_filePicker) {
        std::string err;
        if (auto p = m_filePicker(false, "audiobank", m_bankPath, &err)) {
            loadBank(*p, &err);
        } else if (!err.empty()) {
            m_status = err;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Sauvegarder banque")) {
        std::string err;
        if (m_bankPath.empty() && m_filePicker) {
            if (auto p = m_filePicker(true, "audiobank",
                                      std::filesystem::path(m_document.name + ".audiobank.json"), &err)) {
                saveBankAs(*p, &err);
            }
        } else if (!saveBank(&err) && !err.empty()) {
            m_status = err;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Tout arrêter")) stopAll();
    ImGui::Separator();

    const float contentHeight = std::max(160.f, ImGui::GetContentRegionAvail().y - barHeight);
    const float leftWidth = std::clamp(avail.x * 0.30f, 250.f, 400.f);

    // Colonne gauche : liste + ajout + générateur SFX
    ImGui::BeginChild("audio-list", ImVec2(leftWidth, contentHeight), true);
    ImGui::SetNextItemWidth(-1.f);
    ImGui::InputTextWithHint("##search", "Filtrer par ID...", m_search.data(), m_search.size());
    ImGui::SetNextItemWidth(130.f);
    ImGui::Combo("Catégorie", &m_categoryFilter, kFilterLabels, 6);

    ImGui::Separator();
    ImGui::SetNextItemWidth(105.f);
    ImGui::Combo("##addcat", &m_addCategory, kCategoryLabels, 5);
    ImGui::SameLine();
    if (ImGui::Button("Ajouter audio...") && m_filePicker) {
        std::string err;
        if (auto p = m_filePicker(false, "audio", m_bankPath.parent_path(), &err)) {
            addReference(*p, kCategories[m_addCategory], &err);
        } else if (!err.empty()) {
            m_status = err;
        }
    }

    if (ImGui::CollapsingHeader("Créer un SFX (Synthé WAV)")) {
        ImGui::SetNextItemWidth(-1.f);
        ImGui::Combo("Onde", &m_synthWave, kSynthWaveLabels, 5);
        ImGui::SliderFloat("Fréq. début (Hz)", &m_synthFreq, 40.f, 3000.f, "%.0f");
        ImGui::SliderFloat("Fréq. fin (Hz)", &m_synthEndFreq, 40.f, 3000.f, "%.0f");
        ImGui::SliderFloat("Durée (s)", &m_synthDuration, 0.05f, 3.0f, "%.2f");
        ImGui::SliderFloat("Amplitude", &m_synthAmplitude, 0.05f, 1.0f, "%.2f");
        ImGui::SliderFloat("Décroissance", &m_synthDecay, 0.0f, 12.0f, "%.2f");
        ImGui::Checkbox("Ajouter à la banque", &m_synthAddToBank);
        if (ImGui::Button("Générer & sauvegarder .wav...") && m_filePicker) {
            std::string err;
            const auto suggested = m_bankPath.parent_path() / "sfx_genere.wav";
            if (auto p = m_filePicker(true, "audio_export", suggested, &err)) {
                if (!generateSynthWav(*p, m_synthWave, m_synthFreq, m_synthEndFreq,
                                      m_synthDuration, m_synthAmplitude, m_synthDecay,
                                      m_synthAddToBank, &err) && !err.empty()) {
                    m_status = err;
                }
            }
        }
    }

    ImGui::Separator();
    const std::string needle = toLower(m_search.data());
    if (m_document.entries.empty()) {
        ImGui::TextDisabled("Aucune référence audio.\nAjoutez un fichier ou créez un SFX.");
    }
    for (std::size_t i = 0; i < m_document.entries.size(); ++i) {
        const auto& e = m_document.entries[i];
        if (m_categoryFilter > 0 && e.category != kCategories[m_categoryFilter - 1]) {
            continue;
        }
        if (!needle.empty() && toLower(e.id).find(needle) == std::string::npos) {
            continue;
        }
        ImGui::PushID(static_cast<int>(i));
        const bool isPlaying = m_audio && m_audio->isLoaded(e.id) && m_audio->isPlaying(e.id);
        const std::string label = std::string(isPlaying ? "> " : "  ") + e.id +
                                  "  [" + soundCategoryName(e.category) + "]";
        if (ImGui::Selectable(label.c_str(), m_selectedIndex == static_cast<int>(i))) {
            m_selectedIndex = static_cast<int>(i);
            syncBuffersFromSelection();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();

    ImGui::SameLine();

    // Colonne droite : inspecteur + visualiseur en bas à droite
    const float vizHeight = std::clamp(contentHeight * 0.27f, 118.f, 175.f);
    const float inspectorHeight = std::max(80.f, contentHeight - vizHeight - 6.f);

    ImGui::BeginGroup();
    AudioBankEntry* selectedEntry = nullptr;

    ImGui::BeginChild("audio-inspector", ImVec2(0.f, inspectorHeight), true);
    if (m_selectedIndex >= 0 &&
        m_selectedIndex < static_cast<int>(m_document.entries.size())) {
        if (m_lastSelected != m_selectedIndex) {
            syncBuffersFromSelection();
        }
        auto& e = m_document.entries[static_cast<std::size_t>(m_selectedIndex)];
        selectedEntry = &e;
        const bool playing = m_audio && m_audio->isLoaded(e.id) && m_audio->isPlaying(e.id);

        if (ImGui::Button(playing ? "Rejouer" : "Lire")) playPreview(e.id);
        ImGui::SameLine();
        if (ImGui::Button("Stop")) stopPreview(e.id);
        ImGui::SameLine();
        if (ImGui::Button("Recharger infos")) refreshSelectedAudioInfo(true);
        ImGui::SameLine();
        if (ImGui::Button("Supprimer référence")) {
            stopPreview(e.id);
            pushHistory("Suppression référence audio");
            m_document.entries.erase(m_document.entries.begin() + m_selectedIndex);
            m_selectedIndex = m_document.entries.empty()
                ? -1
                : std::min(m_selectedIndex, static_cast<int>(m_document.entries.size()) - 1);
            m_lastSelected = -1;
            m_cachedWaveformKey.clear();
            m_dirty = true;
            syncBuffersFromSelection();
            selectedEntry = (m_selectedIndex >= 0 && m_selectedIndex < static_cast<int>(m_document.entries.size()))
                ? &m_document.entries[static_cast<std::size_t>(m_selectedIndex)]
                : nullptr;
        }

        if (selectedEntry) {
            auto& cur = *selectedEntry;
            const float sourceDur = m_selectedInfo.valid
                ? m_selectedInfo.durationSec
                : (m_audio && m_audio->isLoaded(cur.id) ? m_audio->getSoundDuration(cur.id) : 0.0f);
            if (m_selectedInfo.valid) {
                ImGui::Text("Durée réelle : %s   |   %u Hz, %u ch, %llu frames",
                            formatDurationMmSs(sourceDur).c_str(),
                            m_selectedInfo.sampleRate,
                            m_selectedInfo.channels,
                            static_cast<unsigned long long>(m_selectedInfo.frameCount));
            } else if (!m_selectedInfo.error.empty()) {
                ImGui::TextColored(ImVec4(1.f, 0.55f, 0.45f, 1.f), "%s", m_selectedInfo.error.c_str());
            }

            ImGui::Separator();
            if (ImGui::InputText("ID Audio", m_editId.data(), m_editId.size())) {
                if (ImGui::IsItemActivated()) beginEditTransaction();
                const std::string newId = m_editId.data();
                if (!newId.empty()) {
                    cur.id = newId;
                    m_dirty = true;
                    m_editTransactionDirty = true;
                }
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) finishEditTransaction("Modifier ID audio");
            if (ImGui::InputText("Chemin source", m_editPath.data(), m_editPath.size())) {
                if (ImGui::IsItemActivated()) beginEditTransaction();
                cur.filePath = m_editPath.data();
                m_dirty = true;
                m_editTransactionDirty = true;
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                finishEditTransaction("Modifier chemin audio");
                refreshSelectedAudioInfo(true);
            }
            int catIdx = categoryToCombo(cur.category);
            if (ImGui::Combo("Catégorie", &catIdx, kCategoryLabels, 5)) {
                pushHistory("Changer catégorie audio");
                cur.category = kCategories[catIdx];
                m_dirty = true;
            }

            ImGui::Separator();
            ImGui::TextUnformatted("Paramètres runtime WinEngine AudioManager");
            bool changed = false;
            auto trackSlider = [&](bool modified, const char* label) {
                if (ImGui::IsItemActivated()) beginEditTransaction();
                if (modified) {
                    changed = true;
                    m_editTransactionDirty = true;
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) finishEditTransaction(label);
            };
            bool m = ImGui::SliderFloat("Volume", &cur.volume, 0.0f, 1.5f, "%.2f");
            trackSlider(m, "Volume audio");
            m = ImGui::SliderFloat("Pitch", &cur.pitch, 0.25f, 2.5f, "%.2f");
            trackSlider(m, "Pitch audio");
            m = ImGui::SliderFloat("Pan (L/R)", &cur.pan, -1.0f, 1.0f, "%.2f");
            trackSlider(m, "Pan audio");
            if (ImGui::Checkbox("Boucler (loop)", &cur.loop)) {
                pushHistory("Basculer boucle audio");
                changed = true;
            }
            if (cur.loop) {
                if (ImGui::Checkbox("Utiliser points de boucle (secondes)", &cur.hasLoopPoints)) {
                    pushHistory("Points de boucle audio");
                    changed = true;
                }
                if (cur.hasLoopPoints) {
                    const float maxS = sourceDur > 0.f ? sourceDur : 3600.f;
                    m = ImGui::DragFloat("Loop start (s)", &cur.loopStart, 0.02f, 0.0f, maxS, "%.2f");
                    trackSlider(m, "Loop start");
                    m = ImGui::DragFloat("Loop end (s)", &cur.loopEnd, 0.02f, 0.0f, maxS, "%.2f");
                    trackSlider(m, "Loop end");
                }
            }
            int effIdx = static_cast<int>(cur.effect);
            if (ImGui::Combo("Effet", &effIdx, kEffectLabels, 17)) {
                pushHistory("Changer effet audio");
                cur.effect = static_cast<win::AudioEffectType>(effIdx);
                changed = true;
            }
            if (cur.effect != win::AudioEffectType::None) {
                m = ImGui::SliderFloat("Mix effet", &cur.effectMix, 0.0f, 1.0f, "%.2f");
                trackSlider(m, "Mix effet audio");
            }
            if (changed) {
                m_dirty = true;
                applyRuntimeParams(cur);
            }

            ImGui::Separator();
            ImGui::TextUnformatted("Montage & Export fichier audio (WAV / OGG / FLAC)");
            const float maxLen = sourceDur > 0.f ? sourceDur : 600.f;
            m = ImGui::SliderFloat("Début trim (s)", &cur.trimStart, 0.0f, maxLen, "%.2f");
            trackSlider(m, "Trim début audio");
            m = ImGui::SliderFloat("Fin trim (0 = fin)", &cur.trimEnd, 0.0f, maxLen, "%.2f");
            trackSlider(m, "Trim fin audio");
            m = ImGui::SliderFloat("Fade In (s)", &cur.fadeIn, 0.0f, std::max(0.1f, maxLen * 0.5f), "%.2f");
            trackSlider(m, "Fade in audio");
            m = ImGui::SliderFloat("Fade Out (s)", &cur.fadeOut, 0.0f, std::max(0.1f, maxLen * 0.5f), "%.2f");
            trackSlider(m, "Fade out audio");
            m = ImGui::SliderFloat("Gain export", &cur.gain, 0.05f, 4.0f, "%.2f");
            trackSlider(m, "Gain export audio");
            if (ImGui::Checkbox("Normaliser (-0.2 dB)", &cur.normalize)) {
                pushHistory("Normalisation audio");
                m_dirty = true;
            }
            ImGui::SameLine();
            if (ImGui::Checkbox("Inverser (Reverse)", &cur.reverse)) {
                pushHistory("Inversion audio");
                m_dirty = true;
            }
            if (ImGui::Checkbox("Cuire le Pitch", &cur.bakePitch)) {
                pushHistory("Option bake pitch");
                m_dirty = true;
            }
            ImGui::SameLine();
            if (ImGui::Checkbox("Cuire l'Effet", &cur.bakeEffect)) {
                pushHistory("Option bake effet");
                m_dirty = true;
            }

            if (ImGui::Button("Exporter audio édité...") && m_filePicker) {
                std::string err;
                const auto suggested = m_document.resolvePath(cur, m_bankPath).parent_path() /
                                       (cur.id + "_edit.wav");
                if (auto p = m_filePicker(true, "audio_export", suggested, &err)) {
                    if (exportEditedAudio(cur, *p, &err)) {
                        m_status = "Audio édité exporté : " + p->filename().u8string();
                    } else if (!err.empty()) {
                        m_status = err;
                    }
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Appliquer & remplacer l'entrée...") && m_filePicker) {
                std::string err;
                const auto suggested = m_document.resolvePath(cur, m_bankPath).parent_path() /
                                       (cur.id + "_edit.wav");
                if (auto p = m_filePicker(true, "audio_export", suggested, &err)) {
                    if (!applyAndReplaceSelected(*p, &err) && !err.empty()) {
                        m_status = err;
                    }
                }
            }
        }
    } else {
        ImGui::TextDisabled("Sélectionnez une référence audio pour l'écouter, l'éditer et "
                            "l'exporter en WAV / OGG / FLAC, ou créez un SFX avec le synthé.");
    }
    ImGui::EndChild();

    // VisualiseurWaveform + Peak meter en bas à droite
    renderVisualizerPanel(selectedEntry, vizHeight);
    ImGui::EndGroup();

    ImGui::Separator();
    ImGui::TextWrapped("%s", m_status.empty() ? "Prêt." : m_status.c_str());
    ImGui::End();
}

} // namespace win::tools
