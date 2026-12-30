#include "FFmpegDecoder.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>
}

namespace win::Video {
namespace {

std::string ffmpegError(const char* what, int code) {
    char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(code, buffer, sizeof(buffer));
    return std::string(what) + ": " + buffer;
}

constexpr std::size_t kMaxQueuedPackets = 4096;

}  // namespace

int FFmpegDecoder::readMemory(void* opaque, std::uint8_t* buffer, int size) {
    auto* self = static_cast<FFmpegDecoder*>(opaque);
    const std::size_t left = self->m_memory.size() - self->m_memoryPos;
    if (left == 0) return AVERROR_EOF;
    const std::size_t n = std::min(left, static_cast<std::size_t>(size));
    std::memcpy(buffer, self->m_memory.data() + self->m_memoryPos, n);
    self->m_memoryPos += n;
    return static_cast<int>(n);
}

std::int64_t FFmpegDecoder::seekMemory(void* opaque, std::int64_t offset, int whence) {
    auto* self = static_cast<FFmpegDecoder*>(opaque);
    const auto size = static_cast<std::int64_t>(self->m_memory.size());
    if (whence & AVSEEK_SIZE) return size;
    whence &= ~AVSEEK_FORCE;
    std::int64_t target = offset;
    if (whence == SEEK_CUR) target += static_cast<std::int64_t>(self->m_memoryPos);
    else if (whence == SEEK_END) target += size;
    if (target < 0 || target > size) return -1;
    self->m_memoryPos = static_cast<std::size_t>(target);
    return target;
}

bool FFmpegDecoder::openFile(const std::string& utf8Path, bool wantAudio, std::string& error) {
    close();
    const int result = avformat_open_input(&m_format, utf8Path.c_str(), nullptr, nullptr);
    if (result < 0) {
        error = ffmpegError(("cannot open video file " + utf8Path).c_str(), result);
        return false;
    }
    return finishOpen(wantAudio, error);
}

bool FFmpegDecoder::openMemory(std::vector<std::uint8_t> data, bool wantAudio, std::string& error) {
    close();
    if (data.empty()) { error = "empty video buffer"; return false; }
    m_memory = std::move(data);
    constexpr int kBuffer = 32 * 1024;
    auto* buffer = static_cast<std::uint8_t*>(av_malloc(kBuffer));
    m_io = avio_alloc_context(buffer, kBuffer, 0, this, &FFmpegDecoder::readMemory, nullptr,
                              &FFmpegDecoder::seekMemory);
    m_format = avformat_alloc_context();
    if (!buffer || !m_io || !m_format) { error = "out of memory"; close(); return false; }
    m_format->pb = m_io;
    const int result = avformat_open_input(&m_format, nullptr, nullptr, nullptr);
    if (result < 0) { error = ffmpegError("cannot read video buffer", result); close(); return false; }
    return finishOpen(wantAudio, error);
}

bool FFmpegDecoder::openStream(Stream& stream, int mediaType) {
    const AVCodec* decoder = nullptr;
    const int index = av_find_best_stream(m_format, static_cast<AVMediaType>(mediaType), -1, -1, &decoder, 0);
    if (index < 0 || !decoder) return false;
    AVStream* av = m_format->streams[index];
    if (av->disposition & AV_DISPOSITION_ATTACHED_PIC) return false;   // pochette d'un mp3
    // WebM transparent : le decodeur VP8/VP9 integre ignore le canal alpha, libvpx le lit.
    const AVDictionaryEntry* alpha = av_dict_get(av->metadata, "alpha_mode", nullptr, 0);
    if (alpha && std::strcmp(alpha->value, "1") == 0) {
        const char* name = av->codecpar->codec_id == AV_CODEC_ID_VP9 ? "libvpx-vp9"
                         : av->codecpar->codec_id == AV_CODEC_ID_VP8 ? "libvpx" : nullptr;
        if (name)
            if (const AVCodec* vpx = avcodec_find_decoder_by_name(name)) decoder = vpx;
    }
    stream.codec = avcodec_alloc_context3(decoder);
    if (!stream.codec || avcodec_parameters_to_context(stream.codec, av->codecpar) < 0) return false;
    stream.codec->pkt_timebase = av->time_base;
    stream.codec->thread_count = 0;   // autant de threads que de coeurs
    if (avcodec_open2(stream.codec, decoder, nullptr) < 0) return false;
    stream.index = index;
    return true;
}

bool FFmpegDecoder::finishOpen(bool wantAudio, std::string& error) {
    const int result = avformat_find_stream_info(m_format, nullptr);
    if (result < 0) { error = ffmpegError("cannot read stream information", result); close(); return false; }
    if (!openStream(m_video, AVMEDIA_TYPE_VIDEO)) { error = "no decodable video stream"; close(); return false; }
    m_width = static_cast<unsigned int>(std::max(0, m_video.codec->width));
    m_height = static_cast<unsigned int>(std::max(0, m_video.codec->height));
    if (!m_width || !m_height) { error = "invalid video size"; close(); return false; }

    AVStream* video = m_format->streams[m_video.index];
    AVRational rate = av_guess_frame_rate(m_format, video, nullptr);
    m_fps = rate.num && rate.den ? av_q2d(rate) : 25.0;
    m_duration = m_format->duration > 0 ? m_format->duration / static_cast<double>(AV_TIME_BASE) : 0.0;
    m_start = m_format->start_time != AV_NOPTS_VALUE ? m_format->start_time / static_cast<double>(AV_TIME_BASE) : 0.0;

    if (wantAudio && openStream(m_audio, AVMEDIA_TYPE_AUDIO) && m_audio.codec->sample_rate > 0) {
        AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
        AVChannelLayout input{};
        if (m_audio.codec->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC)
            av_channel_layout_default(&input, m_audio.codec->ch_layout.nb_channels);
        else
            av_channel_layout_copy(&input, &m_audio.codec->ch_layout);
        const int rateHz = m_audio.codec->sample_rate;
        if (swr_alloc_set_opts2(&m_swr, &stereo, AV_SAMPLE_FMT_S16, rateHz, &input,
                                m_audio.codec->sample_fmt, rateHz, 0, nullptr) >= 0 &&
            swr_init(m_swr) >= 0) {
            m_sampleRate = static_cast<unsigned int>(rateHz);
        }
        av_channel_layout_uninit(&input);
    }
    if (!m_sampleRate) disableAudio();

    m_pending = av_frame_alloc();
    m_current = av_frame_alloc();
    m_audioFrame = av_frame_alloc();
    if (!m_pending || !m_current || !m_audioFrame) { error = "out of memory"; close(); return false; }
    return true;
}

void FFmpegDecoder::flushPackets(Stream& stream) {
    for (AVPacket* p : stream.packets) av_packet_free(&p);
    stream.packets.clear();
}

void FFmpegDecoder::disableAudio() {
    flushPackets(m_audio);
    if (m_audio.codec) avcodec_free_context(&m_audio.codec);
    if (m_swr) swr_free(&m_swr);
    m_audio.index = -1;
    m_sampleRate = 0;
}

void FFmpegDecoder::close() {
    disableAudio();
    flushPackets(m_video);
    if (m_video.codec) avcodec_free_context(&m_video.codec);
    if (m_sws) { sws_freeContext(m_sws); m_sws = nullptr; }
    av_frame_free(&m_pending);
    av_frame_free(&m_current);
    av_frame_free(&m_audioFrame);
    if (m_format) avformat_close_input(&m_format);
    if (m_io) {
        av_freep(&m_io->buffer);
        avio_context_free(&m_io);
    }
    m_video = {};
    m_audio = {};
    m_memory.clear();
    m_memory.shrink_to_fit();
    m_memoryPos = 0;
    m_width = m_height = 0;
    m_fps = m_duration = m_start = 0.0;
    m_eof = false;
}

bool FFmpegDecoder::readPacket() {
    if (m_eof) return false;
    AVPacket* packet = av_packet_alloc();
    if (!packet || av_read_frame(m_format, packet) < 0) {
        av_packet_free(&packet);
        m_eof = true;
        return false;
    }
    Stream* target = packet->stream_index == m_video.index ? &m_video
                   : packet->stream_index == m_audio.index ? &m_audio : nullptr;
    if (!target) { av_packet_free(&packet); return true; }
    target->packets.push_back(packet);
    if (target->packets.size() > kMaxQueuedPackets) {   // fichier tres mal entrelace
        av_packet_free(&target->packets.front());
        target->packets.pop_front();
    }
    return true;
}

bool FFmpegDecoder::receive(Stream& stream, AVFrame* frame, double& pts) {
    if (!stream.codec) return false;
    for (;;) {
        const int result = avcodec_receive_frame(stream.codec, frame);
        if (result == 0) break;
        if (result != AVERROR(EAGAIN)) return false;   // fin ou erreur
        while (stream.packets.empty() && readPacket()) {}
        if (stream.packets.empty()) {
            if (stream.draining) return false;
            stream.draining = true;
            avcodec_send_packet(stream.codec, nullptr);
            continue;
        }
        AVPacket* packet = stream.packets.front();
        stream.packets.pop_front();
        avcodec_send_packet(stream.codec, packet);   // un paquet corrompu est ignore
        av_packet_free(&packet);
    }
    const AVRational base = m_format->streams[stream.index]->time_base;
    pts = frame->best_effort_timestamp != AV_NOPTS_VALUE
              ? frame->best_effort_timestamp * av_q2d(base) - m_start
              : stream.nextPts;
    return true;
}

bool FFmpegDecoder::decode(double& pts) {
    if (!receive(m_video, m_pending, pts)) return false;
    m_video.nextPts = pts + 1.0 / m_fps;
    return true;
}

void FFmpegDecoder::take() {
    std::swap(m_pending, m_current);
    av_frame_unref(m_pending);
}

bool FFmpegDecoder::hasAlpha() const {
    if (!m_current || m_current->format < 0) return false;
    const AVPixFmtDescriptor* d = av_pix_fmt_desc_get(static_cast<AVPixelFormat>(m_current->format));
    return d && (d->flags & AV_PIX_FMT_FLAG_ALPHA);
}

void FFmpegDecoder::convert(std::uint8_t* rgba) {
    if (!m_current || !m_current->data[0]) return;
    m_sws = sws_getCachedContext(m_sws, m_current->width, m_current->height,
                                 static_cast<AVPixelFormat>(m_current->format),
                                 static_cast<int>(m_width), static_cast<int>(m_height), AV_PIX_FMT_RGBA,
                                 SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!m_sws) return;
    // HD : matrice BT.709, sinon BT.601 (evite les couleurs delavees)
    const bool hd = m_current->colorspace == AVCOL_SPC_BT709 ||
                    (m_current->colorspace == AVCOL_SPC_UNSPECIFIED && m_current->height >= 720);
    const int* matrix = sws_getCoefficients(hd ? SWS_CS_ITU709 : SWS_CS_ITU601);
    sws_setColorspaceDetails(m_sws, matrix, m_current->color_range == AVCOL_RANGE_JPEG,
                             sws_getCoefficients(SWS_CS_DEFAULT), 1, 0, 1 << 16, 1 << 16);
    std::uint8_t* out[4] = {rgba, nullptr, nullptr, nullptr};
    const int stride[4] = {static_cast<int>(m_width) * 4, 0, 0, 0};
    sws_scale(m_sws, m_current->data, m_current->linesize, 0, m_current->height, out, stride);
}

bool FFmpegDecoder::decodeAudio(std::vector<std::int16_t>& out, double& pts) {
    out.clear();
    if (!m_swr || !receive(m_audio, m_audioFrame, pts)) return false;
    const int capacity = swr_get_out_samples(m_swr, m_audioFrame->nb_samples);
    out.resize(static_cast<std::size_t>(std::max(0, capacity)) * 2);
    std::uint8_t* dst = reinterpret_cast<std::uint8_t*>(out.data());
    const int frames = swr_convert(m_swr, &dst, capacity,
                                   const_cast<const std::uint8_t**>(m_audioFrame->extended_data),
                                   m_audioFrame->nb_samples);
    out.resize(static_cast<std::size_t>(std::max(0, frames)) * 2);
    m_audio.nextPts = pts + static_cast<double>(m_audioFrame->nb_samples) / m_sampleRate;
    return true;
}

bool FFmpegDecoder::seek(double seconds) {
    if (!m_format) return false;
    const auto target = static_cast<std::int64_t>((seconds + m_start) * AV_TIME_BASE);
    int result = av_seek_frame(m_format, -1, target, AVSEEK_FLAG_BACKWARD);
    if (result < 0 && seconds <= 0.0) result = av_seek_frame(m_format, -1, 0, AVSEEK_FLAG_BYTE);
    if (result < 0) return false;
    for (Stream* s : {&m_video, &m_audio}) {
        flushPackets(*s);
        if (s->codec) avcodec_flush_buffers(s->codec);
        s->draining = false;
        s->nextPts = seconds;
    }
    m_eof = false;
    return true;
}

}  // namespace win::Video
