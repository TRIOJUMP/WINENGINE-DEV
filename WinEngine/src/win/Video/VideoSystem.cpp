#include <win/Video/VideoSystem.hpp>
#include <win/Utils/Logger.hpp>
#include "FFmpegDecoder.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>

namespace win::Video {

// ============================================================================
// Mise en page
// ============================================================================
VideoLayout computeVideoLayout(sf::Vector2u src, const sf::FloatRect& dest, VideoFit fit) {
    VideoLayout out;
    out.dest = dest;
    out.source = sf::IntRect({0, 0}, {static_cast<int>(src.x), static_cast<int>(src.y)});
    if (src.x == 0 || src.y == 0 || dest.size.x <= 0.f || dest.size.y <= 0.f) {
        return out;
    }
    const float w = static_cast<float>(src.x);
    const float h = static_cast<float>(src.y);
    switch (fit) {
        case VideoFit::Stretch:
            break;
        case VideoFit::Contain: {
            const float scale = std::min(dest.size.x / w, dest.size.y / h);
            const sf::Vector2f size{w * scale, h * scale};
            out.dest = sf::FloatRect({dest.position.x + (dest.size.x - size.x) * 0.5f,
                                      dest.position.y + (dest.size.y - size.y) * 0.5f}, size);
            break;
        }
        case VideoFit::Cover: {
            const float scale = std::max(dest.size.x / w, dest.size.y / h);
            const float visW = std::min(w, dest.size.x / scale);
            const float visH = std::min(h, dest.size.y / scale);
            out.source = sf::IntRect(
                {static_cast<int>(std::lround((w - visW) * 0.5f)), static_cast<int>(std::lround((h - visH) * 0.5f))},
                {std::max(1, static_cast<int>(std::lround(visW))), std::max(1, static_cast<int>(std::lround(visH)))});
            break;
        }
        case VideoFit::Original: {
            const float visW = std::min(w, dest.size.x);
            const float visH = std::min(h, dest.size.y);
            out.source = sf::IntRect(
                {static_cast<int>(std::lround((w - visW) * 0.5f)), static_cast<int>(std::lround((h - visH) * 0.5f))},
                {std::max(1, static_cast<int>(std::lround(visW))), std::max(1, static_cast<int>(std::lround(visH)))});
            out.dest = sf::FloatRect({dest.position.x + (dest.size.x - visW) * 0.5f,
                                      dest.position.y + (dest.size.y - visH) * 0.5f}, {visW, visH});
            break;
        }
    }
    return out;
}

// ============================================================================
// Sous-titres
// ============================================================================
namespace {

bool parseTimestamp(const std::string& raw, double& out) {
    std::string s;
    for (char c : raw) if (!std::isspace(static_cast<unsigned char>(c))) s += c;
    const auto c1 = s.find(':');
    const auto c2 = c1 == std::string::npos ? std::string::npos : s.find(':', c1 + 1);
    if (c2 == std::string::npos) return false;
    const auto sep = s.find_first_of(",.", c2 + 1);
    try {
        const int h = std::stoi(s.substr(0, c1));
        const int m = std::stoi(s.substr(c1 + 1, c2 - c1 - 1));
        const int sec = std::stoi(s.substr(c2 + 1, sep == std::string::npos ? std::string::npos : sep - c2 - 1));
        double frac = 0.0;
        if (sep != std::string::npos && sep + 1 < s.size()) {
            const std::string digits = s.substr(sep + 1);
            frac = std::stod("0." + digits);
        }
        if (h < 0 || m < 0 || m > 59 || sec < 0 || sec > 59) return false;
        out = h * 3600.0 + m * 60.0 + sec + frac;
        return true;
    } catch (...) {
        return false;
    }
}

std::string stripTags(const std::string& line) {
    std::string out;
    bool inTag = false;
    char close = 0;
    for (char c : line) {
        if (!inTag && (c == '<' || c == '{')) { inTag = true; close = c == '<' ? '>' : '}'; continue; }
        if (inTag) { if (c == close) inTag = false; continue; }
        out += c;
    }
    return out;
}

bool isAllDigits(const std::string& s) {
    if (s.empty()) return false;
    return std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
}

std::string trimmed(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

} // namespace

bool SubtitleTrack::parseSrt(const std::string& content, std::string* error) {
    std::vector<SubtitleCue> parsed;
    std::string text = content;
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);   // BOM UTF-8
    }
    std::vector<std::string> lines;
    {
        std::string cur;
        for (std::size_t i = 0; i < text.size(); ++i) {
            const char c = text[i];
            if (c == '\r') { if (i + 1 < text.size() && text[i + 1] == '\n') ++i; lines.push_back(cur); cur.clear(); }
            else if (c == '\n') { lines.push_back(cur); cur.clear(); }
            else cur += c;
        }
        lines.push_back(cur);
    }
    std::size_t i = 0;
    while (i < lines.size()) {
        if (trimmed(lines[i]).empty()) { ++i; continue; }
        if (isAllDigits(trimmed(lines[i])) && i + 1 < lines.size() &&
            lines[i + 1].find("-->") != std::string::npos) {
            ++i;   // numero de cue
        }
        const auto arrow = lines[i].find("-->");
        if (arrow == std::string::npos) { ++i; continue; }   // ligne parasite
        SubtitleCue cue;
        std::string endPart = lines[i].substr(arrow + 3);
        const auto space = trimmed(endPart).find(' ');
        if (space != std::string::npos) endPart = trimmed(endPart).substr(0, space);  // retire les positions "X1:.."
        if (!parseTimestamp(lines[i].substr(0, arrow), cue.start) || !parseTimestamp(endPart, cue.end) ||
            cue.end < cue.start) {
            ++i;
            continue;
        }
        ++i;
        while (i < lines.size() && !trimmed(lines[i]).empty()) {
            const std::string t = trimmed(stripTags(lines[i]));
            if (!t.empty()) {
                if (!cue.text.empty()) cue.text += '\n';
                cue.text += t;
            }
            ++i;
        }
        parsed.push_back(std::move(cue));
    }
    if (parsed.empty()) {
        if (error) *error = "no subtitle cue found";
        return false;
    }
    std::stable_sort(parsed.begin(), parsed.end(),
                     [](const SubtitleCue& a, const SubtitleCue& b) { return a.start < b.start; });
    m_cues = std::move(parsed);
    return true;
}

bool SubtitleTrack::loadSrt(const std::filesystem::path& path, std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open subtitle file: " + path.u8string();
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return parseSrt(ss.str(), error);
}

void SubtitleTrack::add(SubtitleCue cue) {
    const auto it = std::upper_bound(m_cues.begin(), m_cues.end(), cue.start,
        [](double t, const SubtitleCue& c) { return t < c.start; });
    m_cues.insert(it, std::move(cue));
}

const SubtitleCue* SubtitleTrack::cueAt(double time) const {
    auto it = std::upper_bound(m_cues.begin(), m_cues.end(), time,
        [](double t, const SubtitleCue& c) { return t < c.start; });
    int scanned = 0;
    while (it != m_cues.begin() && scanned < 16) {
        --it;
        ++scanned;
        if (time >= it->start && time < it->end) return &*it;
    }
    return nullptr;
}

// ============================================================================
// VideoPlayer
// ============================================================================
struct VideoPlayer::Impl {
    AudioSinkFactory sinkFactory;
    std::unique_ptr<FFmpegDecoder> decoder;
    VideoOptions options;
    VideoInfo info;
    sf::Texture texture;
    std::vector<std::uint8_t> rgba;
    bool newFrame = false;
    std::uint64_t frameCounter = 0;
    VideoState state = VideoState::Idle;
    std::string error;
    std::unique_ptr<IAudioSink> sink;
    std::vector<std::int16_t> pcm;
    float volume = 1.f;
    bool muted = false;
    bool loop = false;
    std::function<void()> onFinished;

    double clock = 0.0;       // position de lecture
    double nextPts = 0.0;     // image preparee mais pas encore affichee
    double shownEnd = 0.0;    // fin de l'image affichee
    double audioBase = 0.0;   // temps video correspondant a playedSeconds() == 0
    double audioPos = 0.0;    // temps video du prochain echantillon a envoyer
    double lastPlayed = 0.0;
    double stall = 0.0;       // duree pendant laquelle l'horloge audio n'avance pas
    bool hasNext = false;
    bool audioEnded = true;

    void applyVolume() {
        if (sink) sink->setVolume(muted ? 0.f : std::clamp(volume, 0.f, 1.f));
    }

    double frameDuration() const { return info.fps > 0.0 ? 1.0 / info.fps : 0.04; }

    // Affiche l'image preparee puis prepare la suivante.
    void advanceFrame() {
        decoder->take();
        shownEnd = nextPts + frameDuration();
        hasNext = decoder->decode(nextPts);
    }

    void upload() {
        decoder->convert(rgba.data());
        texture.update(rgba.data());
        newFrame = true;
        ++frameCounter;
    }

    void pumpAudio() {
        if (!sink) return;
        const double rate = info.sampleRate;
        while (!audioEnded && audioPos < clock + std::max(0.05, options.audioLeadTime)) {
            double pts = 0.0;
            if (!decoder->decodeAudio(pcm, pts)) { audioEnded = true; break; }
            const auto frames = pcm.size() / 2;
            if (frames == 0) continue;
            if (pts + frames / rate <= audioPos) continue;           // avant la cible d'un seek
            std::size_t skip = 0;
            if (pts < audioPos) skip = static_cast<std::size_t>((audioPos - pts) * rate);
            else if (pts - audioPos > 0.05) {                        // trou : silence
                const auto gap = static_cast<std::size_t>(std::min(pts - audioPos, 1.0) * rate);
                const std::vector<std::int16_t> silence(gap * 2, 0);
                sink->push(silence.data(), silence.size());
                audioPos += gap / rate;
            }
            skip = std::min(skip, static_cast<std::size_t>(frames));
            if (skip < frames) sink->push(pcm.data() + skip * 2, (frames - skip) * 2);
            audioPos += (frames - skip) / rate;
        }
    }

    // Repositionne tout sur "target". exact : avance jusqu'a l'image demandee.
    void restartAt(double target, bool exact, bool seekDecoder) {
        if (sink) sink->clear();
        if (seekDecoder) decoder->seek(target);
        hasNext = decoder->decode(nextPts);
        if (hasNext) {
            advanceFrame();
            while (exact && hasNext && nextPts <= target + 1e-6) advanceFrame();
            upload();
        }
        clock = exact ? target : std::max(0.0, shownEnd - frameDuration());
        audioBase = audioPos = clock;
        lastPlayed = stall = 0.0;
        audioEnded = !sink;
    }

    void advanceClock(double step) {
        const double played = sink ? sink->playedSeconds() : -1.0;
        const bool drained = !sink || (audioEnded && sink->queuedSeconds() <= 0.0);
        if (played < 0.0 || drained) { clock += step; return; }
        if (played > lastPlayed) {
            lastPlayed = played;
            stall = 0.0;
            clock = std::max(clock, audioBase + played);
        } else if ((stall += step) > 0.5) {
            clock += step;   // peripherique audio absent ou bloque : l'image continue
        }
    }

    void release() {
        if (sink) { sink->stop(); sink->clear(); sink.reset(); }
        decoder.reset();
        rgba.clear();
        newFrame = hasNext = false;
        audioEnded = true;
        clock = 0.0;
        frameCounter = 0;
        info = {};
        state = VideoState::Idle;
        texture = sf::Texture();
    }

    bool fail(const std::string& message) {
        release();
        error = message;
        state = VideoState::Error;
        return false;
    }

    bool finishOpen(const VideoOptions& opts) {
        options = opts;
        info.width = decoder->width();
        info.height = decoder->height();
        info.fps = decoder->fps();
        info.duration = decoder->duration();
        info.sampleRate = decoder->sampleRate();
        info.hasAudio = info.sampleRate > 0;
        if (!texture.resize({info.width, info.height})) return fail("cannot create video texture");
        texture.setSmooth(true);
        rgba.assign(static_cast<std::size_t>(info.width) * info.height * 4, 255);
        loop = opts.loop;
        volume = std::clamp(opts.volume, 0.f, 1.f);
        muted = opts.muted;
        if (info.hasAudio) {
            sink = sinkFactory ? sinkFactory() : nullptr;
            if (sink) {
                sink->setCategory(opts.category);
                sink->start(info.sampleRate, 2);
                if (!sink->ready()) sink.reset();
            }
            if (sink) applyVolume();
            else { info.hasAudio = false; info.sampleRate = 0; decoder->disableAudio(); }
        }
        restartAt(0.0, true, false);   // premiere image = affiche de la video
        if (frameCounter == 0) return fail("no decodable video frame");
        info.hasAlpha = decoder->hasAlpha();
        error.clear();
        state = VideoState::Idle;
        return true;
    }
};

VideoPlayer::VideoPlayer(AudioSinkFactory sinkFactory) : m_impl(std::make_unique<Impl>()) {
    m_impl->sinkFactory = std::move(sinkFactory);
}
VideoPlayer::~VideoPlayer() { if (m_impl) m_impl->release(); }
VideoPlayer::VideoPlayer(VideoPlayer&&) noexcept = default;
VideoPlayer& VideoPlayer::operator=(VideoPlayer&& other) noexcept {
    if (this != &other) {
        if (m_impl) m_impl->release();
        m_impl = std::move(other.m_impl);
    }
    return *this;
}

bool VideoPlayer::open(const std::filesystem::path& path, const VideoOptions& options) {
    close();
    auto decoder = std::make_unique<FFmpegDecoder>();
    std::string error;
    if (!decoder->openFile(path.u8string(), options.audio, error)) return m_impl->fail(error);
    m_impl->decoder = std::move(decoder);
    return m_impl->finishOpen(options);
}

bool VideoPlayer::openMemory(std::vector<std::uint8_t> data, const VideoOptions& options) {
    close();
    auto decoder = std::make_unique<FFmpegDecoder>();
    std::string error;
    if (!decoder->openMemory(std::move(data), options.audio, error)) return m_impl->fail(error);
    m_impl->decoder = std::move(decoder);
    return m_impl->finishOpen(options);
}

void VideoPlayer::close() {
    m_impl->release();
    m_impl->error.clear();
}

bool VideoPlayer::isOpen() const { return m_impl->decoder != nullptr; }

void VideoPlayer::play() {
    auto& m = *m_impl;
    if (!m.decoder) return;
    switch (m.state) {
        case VideoState::Playing:
        case VideoState::Error:
            return;
        case VideoState::Paused:
            resume();
            return;
        case VideoState::Finished:
            m.restartAt(0.0, true, true);
            break;
        case VideoState::Idle:
            break;
    }
    m.state = VideoState::Playing;
    m.pumpAudio();
    if (m.sink) m.sink->play();
}

void VideoPlayer::pause() {
    auto& m = *m_impl;
    if (m.state != VideoState::Playing) return;
    m.state = VideoState::Paused;
    if (m.sink) m.sink->pause();
}

void VideoPlayer::resume() {
    auto& m = *m_impl;
    if (m.state != VideoState::Paused) return;
    m.state = VideoState::Playing;
    if (m.sink) m.sink->play();
}

void VideoPlayer::stop() {
    auto& m = *m_impl;
    if (!m.decoder) return;
    if (m.sink) m.sink->stop();
    m.restartAt(0.0, true, true);
    m.state = VideoState::Idle;
}

void VideoPlayer::seek(double seconds, bool exact) {
    auto& m = *m_impl;
    if (!m.decoder) return;
    double t = std::max(0.0, seconds);
    if (m.info.duration > 0.0) t = std::min(t, std::max(0.0, m.info.duration - m.frameDuration()));
    m.restartAt(t, exact, true);
    if (m.state == VideoState::Finished) m.state = VideoState::Paused;
    if (m.state == VideoState::Playing) m.pumpAudio();
}

void VideoPlayer::update(float dt) {
    auto& m = *m_impl;
    if (!m.decoder || m.state != VideoState::Playing) return;
    if (m.sink && m.sink->suspended()) return;   // AudioManager::pauseAll()
    const double step = std::clamp(static_cast<double>(dt), 0.0, 0.25);   // evite un rattrapage geant
    m.pumpAudio();
    m.advanceClock(step);
    m.pumpAudio();

    bool changed = false;   // les images en retard sont decodees mais pas converties
    while (m.hasNext && m.nextPts <= m.clock + 1e-6) { m.advanceFrame(); changed = true; }
    if (changed) m.upload();

    const bool audioDone = !m.sink || (m.audioEnded && m.sink->queuedSeconds() <= 0.0);
    if (m.hasNext || m.clock < m.shownEnd || !audioDone) return;
    if (m.loop) {
        m.restartAt(0.0, true, true);
        m.pumpAudio();
        return;
    }
    m.state = VideoState::Finished;
    if (m.sink) m.sink->stop();
    auto callback = m.onFinished;   // copie : le callback peut modifier le lecteur
    if (callback) callback();
}

void VideoPlayer::setLoop(bool loop) {
    m_impl->loop = loop;
}
bool VideoPlayer::isLoop() const { return m_impl->loop; }
void VideoPlayer::setVolume(float volume) { m_impl->volume = std::clamp(volume, 0.f, 1.f); m_impl->applyVolume(); }
float VideoPlayer::volume() const { return m_impl->volume; }
void VideoPlayer::setMuted(bool muted) { m_impl->muted = muted; m_impl->applyVolume(); }
bool VideoPlayer::isMuted() const { return m_impl->muted; }
void VideoPlayer::setOnFinished(std::function<void()> callback) { m_impl->onFinished = std::move(callback); }

VideoState VideoPlayer::state() const { return m_impl->state; }
double VideoPlayer::time() const { return m_impl->decoder ? m_impl->clock : 0.0; }
double VideoPlayer::duration() const { return m_impl->info.duration; }
const VideoInfo& VideoPlayer::info() const { return m_impl->info; }
const std::string& VideoPlayer::lastError() const { return m_impl->error; }
const sf::Texture& VideoPlayer::texture() const { return m_impl->texture; }
std::uint64_t VideoPlayer::frameCount() const { return m_impl->frameCounter; }
bool VideoPlayer::consumeNewFrame() {
    const bool value = m_impl->newFrame;
    m_impl->newFrame = false;
    return value;
}

void VideoPlayer::draw(sf::RenderTarget& target, const sf::FloatRect& dest, VideoFit fit, sf::Color tint) const {
    const auto& m = *m_impl;
    if (!m.decoder || m.info.width == 0) return;
    const VideoLayout layout = computeVideoLayout({m.info.width, m.info.height}, dest, fit);
    if (layout.source.size.x <= 0 || layout.source.size.y <= 0) return;
    sf::Sprite sprite(m.texture);
    sprite.setTextureRect(layout.source);
    sprite.setPosition(layout.dest.position);
    sprite.setScale({layout.dest.size.x / static_cast<float>(layout.source.size.x),
                     layout.dest.size.y / static_cast<float>(layout.source.size.y)});
    sprite.setColor(tint);
    target.draw(sprite);
}

// ============================================================================
// VideoManager
// ============================================================================
VideoManager::VideoManager(win::AudioManager& audio) : m_sinkFactory(audioManagerSinkFactory(audio)) {}

VideoManager::VideoManager(AudioSinkFactory sinkFactory) : m_sinkFactory(std::move(sinkFactory)) {}

VideoManager::Entry* VideoManager::find(const std::string& id) const {
    const auto it = m_entries.find(id);
    return it == m_entries.end() ? nullptr : it->second.get();
}

void VideoManager::applyVolume(Entry& entry) {
    entry.player.setVolume(entry.baseVolume * m_masterVolume);
}

bool VideoManager::load(const std::string& id, const std::filesystem::path& path, const VideoOptions& options) {
    auto entry = std::make_unique<Entry>(m_sinkFactory);
    if (!entry->player.open(path, options)) {
        m_lastError = "Video '" + id + "': " + entry->player.lastError();
        WIN_LOG_ERROR(m_lastError);
        return false;
    }
    entry->baseVolume = options.volume;
    unload(id);   // remplace une video existante du meme id (arrete une cinematique eventuelle)
    Entry& ref = *m_entries.emplace(id, std::move(entry)).first->second;
    applyVolume(ref);
    return true;
}

bool VideoManager::loadFromMemory(const std::string& id, std::vector<std::uint8_t> data, const VideoOptions& options) {
    auto entry = std::make_unique<Entry>(m_sinkFactory);
    if (!entry->player.openMemory(std::move(data), options)) {
        m_lastError = "Video '" + id + "': " + entry->player.lastError();
        WIN_LOG_ERROR(m_lastError);
        return false;
    }
    entry->baseVolume = options.volume;
    unload(id);
    Entry& ref = *m_entries.emplace(id, std::move(entry)).first->second;
    applyVolume(ref);
    return true;
}

void VideoManager::unload(const std::string& id) {
    if (m_active && m_active->request.id == id) endActiveCutscene(true, false);
    m_queue.erase(std::remove_if(m_queue.begin(), m_queue.end(),
                                 [&](const CutsceneRequest& r) { return r.id == id; }), m_queue.end());
    m_entries.erase(id);
    if (!m_active) startNextQueued();
    flushPending();
}

void VideoManager::unloadAll() {
    m_queue.clear();
    if (m_active) endActiveCutscene(true, false);
    m_entries.clear();
    flushPending();
}

void VideoManager::setExternallyDriven(const std::string& id, bool external) {
    if (Entry* e = find(id)) e->external = external;
}

bool VideoManager::has(const std::string& id) const { return find(id) != nullptr; }
VideoPlayer* VideoManager::get(const std::string& id) { Entry* e = find(id); return e ? &e->player : nullptr; }
const VideoPlayer* VideoManager::get(const std::string& id) const { const Entry* e = find(id); return e ? &e->player : nullptr; }

std::vector<std::string> VideoManager::ids() const {
    std::vector<std::string> out;
    out.reserve(m_entries.size());
    for (const auto& [id, entry] : m_entries) { (void)entry; out.push_back(id); }
    return out;
}

void VideoManager::setMasterVolume(float volume) {
    m_masterVolume = std::clamp(volume, 0.f, 1.f);
    for (auto& [id, entry] : m_entries) { (void)id; applyVolume(*entry); }
    if (m_active) {   // la cinematique garde son facteur propre
        if (Entry* e = find(m_active->request.id)) {
            e->player.setVolume(e->baseVolume * m_masterVolume * m_active->request.options.volume);
        }
    }
}

void VideoManager::setVideoVolume(const std::string& id, float volume) {
    if (Entry* e = find(id)) {
        e->baseVolume = std::clamp(volume, 0.f, 1.f);
        applyVolume(*e);
    }
}

bool VideoManager::loadSubtitles(const std::string& id, const std::filesystem::path& srtPath) {
    Entry* e = find(id);
    if (!e) { m_lastError = "Video '" + id + "' not loaded"; return false; }
    SubtitleTrack track;
    std::string error;
    if (!track.loadSrt(srtPath, &error)) {
        m_lastError = "Subtitles for '" + id + "': " + error;
        WIN_LOG_WARNING(m_lastError);
        return false;
    }
    e->subtitles = std::move(track);
    return true;
}

void VideoManager::setSubtitles(const std::string& id, SubtitleTrack track) {
    if (Entry* e = find(id)) e->subtitles = std::move(track);
}

std::string VideoManager::currentSubtitle(const std::string& id) const {
    const Entry* e = find(id);
    if (!e) return {};
    const SubtitleCue* cue = e->subtitles.cueAt(e->player.time());
    return cue ? cue->text : std::string();
}

void VideoManager::setSubtitleFont(const sf::Font* font, unsigned int characterSize) {
    m_subtitleFont = font;
    m_subtitleSize = std::max(8u, characterSize);
}

bool VideoManager::beginCutscene(CutsceneRequest request) {
    Entry* e = find(request.id);
    if (!e) {
        m_lastError = "Cutscene '" + request.id + "' is not loaded";
        WIN_LOG_WARNING(m_lastError);
        return false;
    }
    e->player.stop();
    e->player.setLoop(request.options.loop);
    e->player.setVolume(e->baseVolume * m_masterVolume * request.options.volume);
    e->player.play();
    const std::string id = request.id;
    auto onStarted = request.options.onStarted;
    m_active = ActiveCutscene{std::move(request), 0.f};
    if (onStarted) m_pending.push_back(std::move(onStarted));
    if (m_onCutsceneStarted) {
        auto cb = m_onCutsceneStarted;
        m_pending.push_back([cb, id] { cb(id); });
    }
    return true;
}

void VideoManager::endActiveCutscene(bool skipped, bool startNext) {
    if (!m_active) return;
    ActiveCutscene finished = std::move(*m_active);
    m_active.reset();
    if (Entry* e = find(finished.request.id)) {
        e->player.stop();
        e->player.setLoop(false);
        applyVolume(*e);
    }
    auto specific = skipped ? finished.request.options.onSkipped : finished.request.options.onFinished;
    if (specific) m_pending.push_back(std::move(specific));
    if (m_onCutsceneEnded) {
        auto cb = m_onCutsceneEnded;
        const std::string id = finished.request.id;
        m_pending.push_back([cb, id, skipped] { cb(id, skipped); });
    }
    if (startNext) startNextQueued();
}

void VideoManager::startNextQueued() {
    while (!m_active && !m_queue.empty()) {
        CutsceneRequest next = std::move(m_queue.front());
        m_queue.pop_front();
        if (beginCutscene(std::move(next))) break;
    }
}

void VideoManager::flushPending() {
    while (!m_pending.empty()) {
        auto batch = std::move(m_pending);
        m_pending.clear();
        for (auto& callback : batch) {
            if (callback) callback();
        }
    }
}

bool VideoManager::playCutscene(const std::string& id, CutsceneOptions options) {
    if (!find(id)) {
        m_lastError = "Cutscene '" + id + "' is not loaded";
        WIN_LOG_WARNING(m_lastError);
        return false;
    }
    m_queue.clear();
    endActiveCutscene(true, false);
    const bool ok = beginCutscene({id, std::move(options)});
    flushPending();
    return ok;
}

bool VideoManager::enqueueCutscene(const std::string& id, CutsceneOptions options) {
    if (!find(id)) {
        m_lastError = "Cutscene '" + id + "' is not loaded";
        WIN_LOG_WARNING(m_lastError);
        return false;
    }
    if (m_active) {
        m_queue.push_back({id, std::move(options)});
    } else {
        beginCutscene({id, std::move(options)});
    }
    flushPending();
    return true;
}

void VideoManager::skipCutscene() {
    endActiveCutscene(true, true);
    flushPending();
}

void VideoManager::stopCutscenes() {
    m_queue.clear();
    endActiveCutscene(true, false);
    flushPending();
}

bool VideoManager::handleEvent(const sf::Event& event) {
    if (!m_active) return false;
    bool isSkipInput = false;
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        isSkipInput = key->code == sf::Keyboard::Key::Escape || key->code == sf::Keyboard::Key::Space ||
                      key->code == sf::Keyboard::Key::Enter;
    } else if (const auto* mouse = event.getIf<sf::Event::MouseButtonPressed>()) {
        isSkipInput = mouse->button == sf::Mouse::Button::Left;
    } else if (event.is<sf::Event::JoystickButtonPressed>()) {
        isSkipInput = true;
    } else {
        return false;
    }
    if (isSkipInput && m_active->request.options.skippable &&
        m_active->elapsed >= m_active->request.options.skipDelay) {
        skipCutscene();
    }
    return true;   // entree consommee tant qu'une cinematique est a l'ecran
}

void VideoManager::update(float dt) {
    // Copie des ids : un callback (onFinished...) peut decharger une video.
    for (const std::string& id : ids()) {
        if (Entry* e = find(id); e && !e->external) e->player.update(dt);
    }
    if (m_active) {
        m_active->elapsed += std::max(0.f, dt);
        Entry* e = find(m_active->request.id);
        if (!e) {
            endActiveCutscene(true, true);
        } else if (e->player.state() == VideoState::Finished) {
            endActiveCutscene(false, true);
        }
    }
    flushPending();
}

void VideoManager::drawCutscene(sf::RenderTarget& target) const {
    if (!m_active) return;
    const Entry* e = find(m_active->request.id);
    if (!e) return;
    const auto& opt = m_active->request.options;
    const sf::View& view = target.getView();
    const sf::FloatRect rect({view.getCenter().x - view.getSize().x * 0.5f,
                              view.getCenter().y - view.getSize().y * 0.5f}, view.getSize());

    sf::RectangleShape background(rect.size);
    background.setPosition(rect.position);
    background.setFillColor(opt.background);
    target.draw(background);

    e->player.draw(target, rect, opt.fit);

    const double t = e->player.time();
    const double d = e->player.duration();
    double fade = 0.0;
    if (opt.fadeIn > 0.f && t < opt.fadeIn) fade = 1.0 - t / opt.fadeIn;
    if (opt.fadeOut > 0.f && d > 0.0 && !opt.loop && d - t < opt.fadeOut) {
        fade = std::max(fade, 1.0 - (d - t) / opt.fadeOut);
    }
    if (fade > 0.0) {
        sf::RectangleShape overlay(rect.size);
        overlay.setPosition(rect.position);
        overlay.setFillColor(sf::Color(0, 0, 0, static_cast<std::uint8_t>(std::clamp(fade, 0.0, 1.0) * 255.0)));
        target.draw(overlay);
    }

    if (m_subtitleFont) {
        if (const SubtitleCue* cue = e->subtitles.cueAt(t)) {
            sf::Text text(*m_subtitleFont, sf::String::fromUtf8(cue->text.begin(), cue->text.end()), m_subtitleSize);
            text.setFillColor(sf::Color::White);
            text.setOutlineColor(sf::Color::Black);
            text.setOutlineThickness(2.f);
            const sf::FloatRect b = text.getLocalBounds();
            text.setOrigin({b.position.x + b.size.x * 0.5f, b.position.y + b.size.y});
            text.setPosition({rect.position.x + rect.size.x * 0.5f, rect.position.y + rect.size.y - 40.f});
            target.draw(text);
        }
    }
}

} // namespace win::Video
