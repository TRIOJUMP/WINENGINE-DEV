// Interne au module video : demultiplexage et decodage FFmpeg (non installe, non public).
#pragma once
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

struct AVFormatContext;
struct AVCodecContext;
struct AVIOContext;
struct AVPacket;
struct AVFrame;
struct SwsContext;
struct SwrContext;

namespace win::Video {

class FFmpegDecoder {
public:
    FFmpegDecoder() = default;
    ~FFmpegDecoder() { close(); }
    FFmpegDecoder(const FFmpegDecoder&) = delete;
    FFmpegDecoder& operator=(const FFmpegDecoder&) = delete;

    bool openFile(const std::string& utf8Path, bool wantAudio, std::string& error);
    bool openMemory(std::vector<std::uint8_t> data, bool wantAudio, std::string& error);
    void close();

    unsigned int width() const { return m_width; }
    unsigned int height() const { return m_height; }
    double fps() const { return m_fps; }
    double duration() const { return m_duration; }
    bool hasAlpha() const;                    // d'apres l'image courante
    unsigned int sampleRate() const { return m_sampleRate; }   // 0 : pas de son

    // Video en deux temps : decode() prepare l'image suivante, take() la rend courante.
    bool decode(double& pts);                 // false : fin du flux
    void take();
    void convert(std::uint8_t* rgba);         // image courante -> RGBA width*height*4

    // Son suivant en stereo 16 bits entrelace. false : fin du flux.
    bool decodeAudio(std::vector<std::int16_t>& out, double& pts);
    void disableAudio();

    bool seek(double seconds);                // image-cle precedente

private:
    struct Stream {
        int index = -1;
        AVCodecContext* codec = nullptr;
        std::deque<AVPacket*> packets;
        double nextPts = 0.0;
        bool draining = false;
    };

    bool finishOpen(bool wantAudio, std::string& error);
    bool openStream(Stream& stream, int mediaType);
    bool readPacket();
    bool receive(Stream& stream, AVFrame* frame, double& pts);
    void flushPackets(Stream& stream);

    AVFormatContext* m_format = nullptr;
    AVIOContext* m_io = nullptr;
    std::vector<std::uint8_t> m_memory;
    std::size_t m_memoryPos = 0;
    Stream m_video, m_audio;
    AVFrame* m_pending = nullptr;
    AVFrame* m_current = nullptr;
    AVFrame* m_audioFrame = nullptr;
    SwsContext* m_sws = nullptr;
    SwrContext* m_swr = nullptr;
    unsigned int m_width = 0, m_height = 0, m_sampleRate = 0;
    double m_fps = 0.0, m_duration = 0.0, m_start = 0.0;
    bool m_eof = false;

    static int readMemory(void* opaque, std::uint8_t* buffer, int size);
    static std::int64_t seekMemory(void* opaque, std::int64_t offset, int whence);
};

}  // namespace win::Video
