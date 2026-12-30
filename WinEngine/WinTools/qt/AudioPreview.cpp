#include "AudioPreview.hpp"

#include <algorithm>
#include <cmath>

namespace win::tools::qt {
namespace {

bool setError(std::string* error, const std::string& message) {
    if (error) {
        *error = message;
    }
    return false;
}

} // namespace

AudioPreview::AudioPreview(win::AudioManager* manager)
    : m_manager(manager) {}

bool AudioPreview::load(const std::filesystem::path& path, std::string* error) {
    if (!m_manager || !m_manager->isInitialized()) {
        return setError(error, "WinEngine AudioManager is not initialized.");
    }
    sf::SoundBuffer source;
    if (!source.loadFromFile(path)) {
        return setError(error, "Unable to decode the selected audio file.");
    }
    const std::int16_t* samples = source.getSamples();
    const std::size_t sampleCount = source.getSampleCount();
    const unsigned channels = source.getChannelCount();
    const unsigned sampleRate = source.getSampleRate();
    if (!samples || sampleCount == 0 || channels == 0 || sampleRate == 0 ||
        sampleCount % channels != 0) {
        return setError(error, "The decoded audio has invalid sample metadata.");
    }

    m_manager->stop(SoundId);
    m_manager->unload(SoundId);
    m_source = std::move(source);
    m_path = path;
    m_channels = channels;
    m_sampleRate = sampleRate;
    m_duration = static_cast<float>(sampleCount / channels) /
                 static_cast<float>(sampleRate);
    m_seekPosition = 0.f;
    m_reverse = false;
    m_samples = convertSamples(m_source.getSamples(), m_source.getSampleCount(),
                               m_channels, false);
    m_waveform = makeWaveform(m_samples, m_channels);
    return reloadMemorySound(0.f, false, error);
}

bool AudioPreview::setReverse(bool enabled, std::string* error) {
    if (m_reverse == enabled || m_path.empty()) {
        return true;
    }
    const bool resume = m_manager && m_manager->isPlaying(SoundId);
    const float cursor = position();
    const bool previousReverse = m_reverse;
    m_reverse = enabled;
    m_samples = convertSamples(m_source.getSamples(), m_source.getSampleCount(),
                               m_channels, m_reverse);
    if (m_manager && m_manager->isInitialized()) {
        if (reloadMemorySound(cursor, resume, error)) {
            return true;
        }
    } else {
        setError(error, "WinEngine AudioManager is not initialized.");
    }
    m_reverse = previousReverse;
    m_samples = convertSamples(m_source.getSamples(), m_source.getSampleCount(),
                               m_channels, m_reverse);
    return false;
}

void AudioPreview::play() {
    if (!m_manager || !m_manager->isInitialized() || m_path.empty()) {
        return;
    }
    m_manager->play(SoundId);
    m_manager->setSoundPosition(SoundId, m_seekPosition);
}

void AudioPreview::stop() {
    if (m_manager && m_manager->isInitialized()) {
        m_manager->stop(SoundId);
    }
    m_seekPosition = 0.f;
}

void AudioPreview::seek(float seconds) {
    m_seekPosition = std::clamp(seconds, 0.f, m_duration);
    if (m_manager && m_manager->isInitialized() && !m_path.empty()) {
        m_manager->setSoundPosition(SoundId, m_seekPosition);
    }
}

float AudioPreview::position() const {
    if (m_manager && m_manager->isInitialized() &&
        m_manager->isLoaded(SoundId)) {
        return std::clamp(m_manager->getSoundPosition(SoundId), 0.f, m_duration);
    }
    return m_seekPosition;
}

float AudioPreview::seekTime(float normalizedX, float duration) noexcept {
    if (!std::isfinite(normalizedX) || !std::isfinite(duration) || duration <= 0.f) {
        return 0.f;
    }
    return std::clamp(normalizedX, 0.f, 1.f) * duration;
}

std::vector<float> AudioPreview::convertSamples(
    const std::int16_t* samples, std::size_t sampleCount, unsigned channels,
    bool reverse) {
    if (!samples || sampleCount == 0 || channels == 0 ||
        sampleCount % channels != 0) {
        return {};
    }
    std::vector<float> converted(sampleCount);
    const std::size_t frames = sampleCount / channels;
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const std::size_t sourceFrame = reverse ? frames - frame - 1 : frame;
        for (unsigned channel = 0; channel < channels; ++channel) {
            converted[frame * channels + channel] =
                static_cast<float>(samples[sourceFrame * channels + channel]) /
                32768.f;
        }
    }
    return converted;
}

std::vector<float> AudioPreview::makeWaveform(
    const std::vector<float>& interleaved, unsigned channels,
    std::size_t bucketCount) {
    if (channels == 0 || interleaved.empty() ||
        interleaved.size() % channels != 0 || bucketCount == 0) {
        return {};
    }
    const std::size_t frames = interleaved.size() / channels;
    std::vector<float> peaks(bucketCount, 0.f);
    for (std::size_t bucket = 0; bucket < bucketCount; ++bucket) {
        const std::size_t begin = bucket * frames / bucketCount;
        const std::size_t end = std::max(begin + 1, (bucket + 1) * frames / bucketCount);
        for (std::size_t frame = begin; frame < std::min(end, frames); ++frame) {
            float mono = 0.f;
            for (unsigned channel = 0; channel < channels; ++channel) {
                mono += std::abs(interleaved[frame * channels + channel]);
            }
            peaks[bucket] = std::max(peaks[bucket], mono / channels);
        }
    }
    return peaks;
}

bool AudioPreview::reloadMemorySound(float seekSeconds, bool resume,
                                     std::string* error) {
    if (!m_manager || !m_manager->isInitialized() || m_samples.empty() ||
        m_channels == 0 || m_sampleRate == 0) {
        return setError(error, "Audio preview data or AudioManager is unavailable.");
    }
    m_manager->stop(SoundId);
    m_manager->unload(SoundId);
    m_manager->loadSoundFromMemory(SoundId, m_samples.data(),
        m_samples.size() / m_channels, static_cast<int>(m_sampleRate),
        static_cast<int>(m_channels));
    if (!m_manager->isLoaded(SoundId)) {
        return setError(error, "AudioManager could not create the preview sound.");
    }
    m_seekPosition = std::clamp(seekSeconds, 0.f, m_duration);
    m_manager->setSoundPosition(SoundId, m_seekPosition);
    if (resume) {
        m_manager->play(SoundId);
        m_manager->setSoundPosition(SoundId, m_seekPosition);
    }
    return true;
}

} // namespace win::tools::qt
