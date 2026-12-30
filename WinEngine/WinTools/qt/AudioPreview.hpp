#pragma once

#include <win/Audio/AudioManager.hpp>
#include <SFML/Audio/SoundBuffer.hpp>

#include <filesystem>
#include <cstdint>
#include <string>
#include <vector>

namespace win::tools::qt {

class AudioPreview {
public:
    explicit AudioPreview(win::AudioManager* manager = nullptr);

    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool setReverse(bool enabled, std::string* error = nullptr);
    void play();
    void stop();
    void seek(float seconds);
    float position() const;
    float duration() const noexcept { return m_duration; }
    const std::filesystem::path& path() const noexcept { return m_path; }
    bool isReversed() const noexcept { return m_reverse; }
    const std::vector<float>& waveform() const noexcept { return m_waveform; }

    static float seekTime(float normalizedX, float duration) noexcept;
    static std::vector<float> convertSamples(const std::int16_t* samples,
                                             std::size_t sampleCount,
                                             unsigned channels,
                                             bool reverse);
    static std::vector<float> makeWaveform(const std::vector<float>& interleaved,
                                           unsigned channels,
                                           std::size_t bucketCount = 256);

private:
    bool reloadMemorySound(float seekSeconds, bool resume, std::string* error = nullptr);

    static constexpr const char* SoundId = "WinTools.QtAudioPreview";
    win::AudioManager* m_manager = nullptr;
    sf::SoundBuffer m_source;
    std::filesystem::path m_path;
    std::vector<float> m_samples;
    std::vector<float> m_waveform;
    unsigned m_channels = 0;
    unsigned m_sampleRate = 0;
    float m_duration = 0.f;
    float m_seekPosition = 0.f;
    bool m_reverse = false;
};

} // namespace win::tools::qt
