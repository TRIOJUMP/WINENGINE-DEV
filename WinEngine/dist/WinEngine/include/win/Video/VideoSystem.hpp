#pragma once
// ============================================================================
// VideoSystem.hpp - lecture video pour WinEngine
//
//   VideoPlayer   : lit UNE video (decodage FFmpeg : mp4, mkv, webm, mov, avi, mpg...)
//   VideoManager  : bibliotheque de videos + cinematiques plein ecran
//                   (file d'attente, skip, fondus, sous-titres, volume global)
//   SubtitleTrack : sous-titres .srt
//   IAudioSink    : sortie son abstraite (flux de win::AudioManager)
//
// Le son passe par l'AudioManager (volumes, pauseAll, visualiseur) et sert d'horloge
// pour la synchronisation. ResourceManager::loadVideo charge dans le VideoManager.
//
// Les classes ne sont pas thread-safe : tout est appele depuis le thread principal.
// ============================================================================

#include <win/Audio/AudioManager.hpp>
#include <SFML/Graphics.hpp>
#include <SFML/Window/Event.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace win::Video {

enum class VideoState { Idle, Playing, Paused, Finished, Error };

// Stretch  : remplit la zone en deformant ; Contain : bandes noires (ratio conserve)
// Cover    : remplit la zone en rognant   ; Original : taille native, centree
enum class VideoFit { Stretch, Contain, Cover, Original };

struct VideoInfo {
    unsigned int width = 0;
    unsigned int height = 0;
    double fps = 0.0;
    double duration = 0.0;       // secondes (0 si inconnue)
    bool hasAudio = false;
    bool hasAlpha = false;       // la video contient de la transparence
    unsigned int sampleRate = 0;
};

// Rectangle de destination + portion de texture a afficher.
struct VideoLayout {
    sf::FloatRect dest;
    sf::IntRect source;
};

// Calcule la mise en page d'une video de taille `src` dans `dest` (fonction pure).
VideoLayout computeVideoLayout(sf::Vector2u src, const sf::FloatRect& dest, VideoFit fit);

// ----------------------------------------------------------------------------
// Sortie audio
// ----------------------------------------------------------------------------
class IAudioSink {
public:
    virtual ~IAudioSink() = default;
    // Ouvre le flux (PCM entrelace 16 bits).
    virtual void start(unsigned int sampleRate, unsigned int channels) = 0;
    // `valueCount` = nombre total de valeurs (frames * channels).
    virtual void push(const std::int16_t* samples, std::size_t valueCount) = 0;
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void stop() = 0;
    virtual void clear() = 0;                 // vide les echantillons en attente
    virtual void setVolume(float volume) = 0; // 0..1

    // Facultatif.
    virtual void setCategory(win::SoundCategory) {}   // appele avant start()
    virtual bool ready() const { return true; }       // false apres start() : video muette
    virtual double playedSeconds() const { return -1.0; }  // < 0 : pas d'horloge audio
    virtual double queuedSeconds() const { return 0.0; }
    virtual bool suspended() const { return false; }  // pause globale : la video attend
};

using AudioSinkFactory = std::function<std::unique_ptr<IAudioSink>()>;

// Sortie par l'AudioManager du moteur (VideoAudioManager.cpp).
// L'AudioManager doit vivre plus longtemps que les lecteurs.
AudioSinkFactory audioManagerSinkFactory(win::AudioManager& audio);

// ----------------------------------------------------------------------------
// Sous-titres .srt
// ----------------------------------------------------------------------------
struct SubtitleCue {
    double start = 0.0;
    double end = 0.0;
    std::string text;   // lignes separees par '\n', balises <i>,<b>... retirees
};

class SubtitleTrack {
private:
    std::vector<SubtitleCue> m_cues;

public:
    bool parseSrt(const std::string& content, std::string* error = nullptr);
    bool loadSrt(const std::filesystem::path& path, std::string* error = nullptr);
    void add(SubtitleCue cue);
    void clear() { m_cues.clear(); }
    // Cue active a l'instant `time` (nullptr si aucune).
    const SubtitleCue* cueAt(double time) const;
    const std::vector<SubtitleCue>& cues() const { return m_cues; }
    bool empty() const { return m_cues.empty(); }
};

// ----------------------------------------------------------------------------
// Lecteur d'une video
// ----------------------------------------------------------------------------
struct VideoOptions {
    bool loop = false;
    bool audio = true;           // false : ignore la piste son
    float volume = 1.f;          // 0..1
    bool muted = false;
    double audioLeadTime = 0.2;  // secondes de son decodees a l'avance
    win::SoundCategory category = win::SoundCategory::SFX;   // groupe de volume de l'AudioManager
};

class VideoPlayer {
private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;

public:
    explicit VideoPlayer(AudioSinkFactory sinkFactory = {});
    ~VideoPlayer();
    VideoPlayer(VideoPlayer&&) noexcept;
    VideoPlayer& operator=(VideoPlayer&&) noexcept;
    VideoPlayer(const VideoPlayer&) = delete;
    VideoPlayer& operator=(const VideoPlayer&) = delete;

    // Ouverture (ferme la video precedente). Renvoie false + lastError() en cas d'echec.
    bool open(const std::filesystem::path& path, const VideoOptions& options = {});
    bool openMemory(std::vector<std::uint8_t> data, const VideoOptions& options = {});
    void close();
    bool isOpen() const;

    // Lecture. play() depuis Finished/Idle repart du debut ; depuis Paused reprend.
    void play();
    void pause();
    void resume();
    void stop();                                  // rembobine, etat Idle
    void seek(double seconds, bool exact = true);   // exact=false : saute a l'image-cle precedente (rapide, imprecis)
    void update(float dt);                        // a appeler chaque frame

    void setLoop(bool loop);
    bool isLoop() const;
    void setVolume(float volume);
    float volume() const;
    void setMuted(bool muted);
    bool isMuted() const;
    void setOnFinished(std::function<void()> callback);

    VideoState state() const;
    bool isPlaying() const { return state() == VideoState::Playing; }
    bool isFinished() const { return state() == VideoState::Finished; }
    double time() const;
    double duration() const;
    const VideoInfo& info() const;
    const std::string& lastError() const;

    // Image courante (valide tant que le lecteur existe). Utilisable sur un sprite
    // de decor (television, ecran...).
    const sf::Texture& texture() const;
    std::uint64_t frameCount() const;             // nombre d'images affichees depuis open()
    bool consumeNewFrame();                       // true si une nouvelle image est arrivee

    void draw(sf::RenderTarget& target, const sf::FloatRect& dest,
              VideoFit fit = VideoFit::Contain, sf::Color tint = sf::Color::White) const;
};

// ----------------------------------------------------------------------------
// Gestionnaire : bibliotheque + cinematiques
// ----------------------------------------------------------------------------
struct CutsceneOptions {
    bool skippable = true;
    float skipDelay = 0.5f;            // secondes avant que le skip soit accepte
    VideoFit fit = VideoFit::Contain;
    sf::Color background = sf::Color::Black;
    float fadeIn = 0.3f;               // secondes (0 = aucun)
    float fadeOut = 0.3f;
    float volume = 1.f;
    bool loop = false;                 // une cinematique en boucle ne se termine que par skip/stop
    std::function<void()> onStarted;
    std::function<void()> onFinished;  // fin naturelle
    std::function<void()> onSkipped;   // interrompue par le joueur ou par code
};

class VideoManager {
private:
    struct Entry {
        VideoPlayer player;
        SubtitleTrack subtitles;
        float baseVolume = 1.f;
        bool external = false;   // mise a jour par quelqu'un d'autre (Transition)
        explicit Entry(AudioSinkFactory f) : player(std::move(f)) {}
    };
    struct CutsceneRequest {
        std::string id;
        CutsceneOptions options;
    };
    struct ActiveCutscene {
        CutsceneRequest request;
        float elapsed = 0.f;
    };

    std::shared_ptr<int> m_alive = std::make_shared<int>(0);
    AudioSinkFactory m_sinkFactory;
    std::map<std::string, std::unique_ptr<Entry>> m_entries;
    std::deque<CutsceneRequest> m_queue;
    std::optional<ActiveCutscene> m_active;
    std::vector<std::function<void()>> m_pending;
    std::function<void(const std::string&)> m_onCutsceneStarted;
    std::function<void(const std::string&, bool)> m_onCutsceneEnded;
    const sf::Font* m_subtitleFont = nullptr;
    unsigned int m_subtitleSize = 28;
    float m_masterVolume = 1.f;
    std::string m_lastError;

    Entry* find(const std::string& id) const;
    void applyVolume(Entry& entry);
    bool beginCutscene(CutsceneRequest request);
    void endActiveCutscene(bool skipped, bool startNext);
    void startNextQueued();
    void flushPending();

public:
    explicit VideoManager(win::AudioManager& audio);          // usage normal
    explicit VideoManager(AudioSinkFactory sinkFactory = {});  // tests ; sans argument : muet

    // Permet au ResourceManager de savoir si ce gestionnaire existe encore.
    std::weak_ptr<int> lifetimeToken() const { return m_alive; }

    // ---- bibliotheque -----------------------------------------------------
    bool load(const std::string& id, const std::filesystem::path& path,
              const VideoOptions& options = {});
    bool loadFromMemory(const std::string& id, std::vector<std::uint8_t> data,
                        const VideoOptions& options = {});
    void unload(const std::string& id);
    // update() ne fait plus avancer cette video : son utilisateur appelle player->update().
    void setExternallyDriven(const std::string& id, bool external);
    void unloadAll();
    bool has(const std::string& id) const;
    VideoPlayer* get(const std::string& id);
    const VideoPlayer* get(const std::string& id) const;
    std::vector<std::string> ids() const;
    const std::string& lastError() const { return m_lastError; }

    void setMasterVolume(float volume);
    float masterVolume() const { return m_masterVolume; }
    void setVideoVolume(const std::string& id, float volume);

    // ---- sous-titres ------------------------------------------------------
    bool loadSubtitles(const std::string& id, const std::filesystem::path& srtPath);
    void setSubtitles(const std::string& id, SubtitleTrack track);
    // Texte du sous-titre actif pour la video `id` (chaine vide si aucun).
    std::string currentSubtitle(const std::string& id) const;
    void setSubtitleFont(const sf::Font* font, unsigned int characterSize = 28);

    // ---- cinematiques plein ecran ------------------------------------------
    // playCutscene : remplace la cinematique en cours (elle est marquee "skipped")
    //                et vide la file.
    // enqueueCutscene : joue la video a la suite ; demarre tout de suite si rien ne joue.
    bool playCutscene(const std::string& id, CutsceneOptions options = {});
    bool enqueueCutscene(const std::string& id, CutsceneOptions options = {});
    // Interrompt la cinematique courante (passe a la suivante de la file).
    void skipCutscene();
    // Arrete tout et vide la file (les callbacks onSkipped sont appeles).
    void stopCutscenes();
    bool isCutsceneActive() const { return m_active.has_value(); }
    std::string currentCutscene() const { return m_active ? m_active->request.id : std::string(); }
    std::size_t queuedCutscenes() const { return m_queue.size(); }

    void setOnCutsceneStarted(std::function<void(const std::string&)> cb) { m_onCutsceneStarted = std::move(cb); }
    // 2e parametre : true si interrompue.
    void setOnCutsceneEnded(std::function<void(const std::string&, bool)> cb) { m_onCutsceneEnded = std::move(cb); }

    // Entrees : Echap / Espace / Entree / clic gauche / bouton manette = skip.
    // Renvoie true si l'evenement a ete consomme (cinematique active et evenement
    // d'entree) : ignore-le dans ton jeu.
    bool handleEvent(const sf::Event& event);
    // Met a jour toutes les videos en lecture (televisions...) et les cinematiques.
    void update(float dt);
    // Dessine la cinematique active sur toute la vue courante (fond, video, fondus,
    // sous-titres). A appeler en dernier dans ta scene.
    void drawCutscene(sf::RenderTarget& target) const;
};

} // namespace win::Video
