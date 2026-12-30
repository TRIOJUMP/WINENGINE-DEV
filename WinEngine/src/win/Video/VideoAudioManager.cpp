// Sortie son des videos : un flux de l'AudioManager du moteur.
#include <win/Video/VideoSystem.hpp>

namespace win::Video {
namespace {

class AudioManagerSink final : public IAudioSink {
private:
    win::AudioManager& m_audio;
    std::shared_ptr<win::AudioStream> m_stream;
    win::SoundCategory m_category = win::SoundCategory::SFX;

    bool valid() const { return m_stream && m_stream->isValid(); }

public:
    explicit AudioManagerSink(win::AudioManager& audio) : m_audio(audio) {}

    void setCategory(win::SoundCategory category) override { m_category = category; }
    void start(unsigned int sampleRate, unsigned int channels) override {
        m_stream = m_audio.createStream(sampleRate, channels, m_category);
    }
    bool ready() const override { return valid(); }
    void push(const std::int16_t* samples, std::size_t count) override { if (valid()) m_stream->push(samples, count); }
    void play() override { if (valid()) m_stream->play(); }
    void pause() override { if (valid()) m_stream->pause(); }
    void stop() override { if (valid()) { m_stream->pause(); m_stream->clear(); } }
    void clear() override { if (m_stream) m_stream->clear(); }
    void setVolume(float volume) override { if (valid()) m_stream->setVolume(volume); }
    double playedSeconds() const override { return valid() ? m_stream->playedSeconds() : -1.0; }
    double queuedSeconds() const override { return valid() ? m_stream->queuedSeconds() : 0.0; }
    bool suspended() const override { return valid() && m_stream->isSuspended(); }
};

}  // namespace

AudioSinkFactory audioManagerSinkFactory(win::AudioManager& audio) {
    return [&audio]() -> std::unique_ptr<IAudioSink> { return std::make_unique<AudioManagerSink>(audio); };
}

}  // namespace win::Video
