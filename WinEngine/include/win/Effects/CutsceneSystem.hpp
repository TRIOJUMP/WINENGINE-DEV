// win/Effects/CutsceneSystem.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <unordered_map>
#include <queue>
#include <win/Graphics/Camera2D.hpp>
#include <win/Core/TimerManager.hpp>
#include <win/Audio/AudioManager.hpp>
#include <win/Gameplay/DialogueSystem.hpp>
#include <win/Effects/Transition.hpp>
#include <win/Entity/EntityManager.hpp>

namespace win {
namespace Effects {

// =========================================================
// TYPES
// =========================================================
enum class CutsceneState {
    Idle, Playing, Paused, Finished
};

// =========================================================
// ÉVÉNEMENT DE CUTSCENE
// =========================================================
struct CutsceneEvent {
    std::string type;           // "wait", "camera", "shake", "subtitle", "flash", "dialogue", "fadeIn", "fadeOut", "sound", "callback", "letterbox", "hideLetterbox"
    float duration = 0.f;
    bool waitForEnd = true;     // false = s'exécute en parallèle avec les événements suivants

    // Camera & Shake
    sf::Vector2f cameraTarget = {0.f, 0.f};
    float cameraZoom = 1.f;
    float shakeIntensity = 0.f;
    bool moveCamera = false;
    bool changeZoom = false;
    std::string easing = "linear";
    float letterboxHeight = 100.f;
    bool triggered = false;

    // Dialogue & Subtitle
    std::string dialogueId;
    std::string speaker;
    std::string text;

    // Flash
    sf::Color flashColor = sf::Color::White;

    // Sound
    std::string soundId;
    float volume = 1.f;

    // Callback
    std::function<void()> callback;
};

// =========================================================
// CUTSCENE
// =========================================================
struct Cutscene {
    std::string id;
    std::string name;
    std::vector<CutsceneEvent> events;
    bool skippable = true;

    std::function<void()> onStart;
    std::function<void()> onComplete;
};

// =========================================================
// CUTSCENE MANAGER
// =========================================================
class CutsceneManager {
public:
    enum class SkipMode {
        Instant, // Skip brutal : coupe immédiatement
        Smooth   // Skip doux : fondu de sortie + retour fluide de la caméra
    };

private:
    std::unordered_map<std::string, Cutscene> m_cutscenes;
    Cutscene* m_activeCutscene = nullptr;
    size_t m_currentEventIndex = 0;
    CutsceneState m_state = CutsceneState::Idle;
    float m_currentTime = 0.f;
    float m_playbackSpeed = 1.f;
    bool m_restoreCameraOnEnd = false;
    bool m_restoreCameraOnSkip = true;

    // Skip doux
    SkipMode m_skipMode = SkipMode::Smooth;
    float m_smoothSkipDuration = 0.45f;
    bool m_skippingOut = false;
    float m_skipOutElapsed = 0.f;
    sf::Vector2f m_skipStartCameraPos = {0.f, 0.f};
    float m_skipStartZoom = 1.f;
    float m_skipStartLetterboxProgress = 0.f;
    float m_skipStartSubtitleAlpha = 0.f;
    float m_skipStartFlashAlpha = 0.f;

    // Événements actifs
    struct ActiveEvent {
        CutsceneEvent event;
        float elapsed = 0.f;
        sf::Vector2f startCameraPos = {0.f, 0.f};
        float startZoom = 1.f;
    };
    std::vector<ActiveEvent> m_activeEvents;

    // Intégrations
    Camera2D* m_camera = nullptr;
    sf::Vector2f m_originalCameraPos = {0.f, 0.f};
    float m_originalZoom = 1.f;

    TimerManager* m_timer = nullptr;
    AudioManager* m_audio = nullptr;
    Dialogue::DialogueManager* m_dialogue = nullptr;
    Transition* m_transition = nullptr;
    EntityManager* m_entities = nullptr;

    // UI
    sf::RectangleShape m_letterboxTop;
    sf::RectangleShape m_letterboxBottom;
    bool m_letterboxActive = false;
    float m_letterboxProgress = 0.f;
    float m_letterboxHeight = 100.f;
    sf::Text m_skipText;
    sf::Text m_subtitleText;
    bool m_hasCustomSkipText = false;
    bool m_hasCustomSubtitleFont = false;
    std::string m_activeSubtitle;
    float m_subtitleAlpha = 0.f;
    sf::Color m_flashColor = sf::Color::White;
    float m_flashAlpha = 0.f;

    // Callbacks
    std::function<void(const std::string&)> m_onStart;
    std::function<void(const std::string&)> m_onComplete;

    std::queue<std::string> m_queue;

    void processEvent(CutsceneEvent& event, float dt);
    void updateCamera(const ActiveEvent& active, float progress);
    float getEased(float t, const std::string& easing);
    void updateLetterbox(float progress, float height = 100.f);
    void cleanup();
    void stopInternal(bool restoreCamera);

public:
    CutsceneManager();
    ~CutsceneManager();

    // =========================================================
    // INITIALISATION & OPTIONS
    // =========================================================
    void setCamera(Camera2D& camera);
    void setTimerManager(TimerManager& timer);
    void setAudioManager(AudioManager& audio);
    void setDialogueManager(Dialogue::DialogueManager& dialogue);
    void setTransition(Transition& transition);
    void setEntityManager(EntityManager& entities);

    void setRestoreCameraOnEnd(bool restore) { m_restoreCameraOnEnd = restore; }
    void setRestoreCameraOnSkip(bool restore) { m_restoreCameraOnSkip = restore; }
    void setSkipMode(SkipMode mode) { m_skipMode = mode; }
    SkipMode getSkipMode() const { return m_skipMode; }
    void setSmoothSkipDuration(float seconds) { m_smoothSkipDuration = std::max(0.05f, seconds); }
    void setPlaybackSpeed(float speed) { m_playbackSpeed = std::max(0.1f, std::min(4.f, speed)); }
    float getPlaybackSpeed() const { return m_playbackSpeed; }

    // =========================================================
    // GESTION
    // =========================================================
    void addCutscene(const Cutscene& cutscene);
    void removeCutscene(const std::string& id);
    bool hasCutscene(const std::string& id) const;
    Cutscene* getCutscene(const std::string& id);

    // =========================================================
    // CRÉATION RAPIDE
    // =========================================================
    Cutscene& createCutscene(const std::string& id, const std::string& name);
    void addWait(const std::string& cutsceneId, float duration);
    void addMoveCamera(const std::string& cutsceneId, const sf::Vector2f& target, float duration, const std::string& easing = "linear", bool waitForEnd = true);
    void addZoomCamera(const std::string& cutsceneId, float targetZoom, float duration, const std::string& easing = "linear", bool waitForEnd = true);
    void addShakeCamera(const std::string& cutsceneId, float intensity, float duration, bool waitForEnd = false);
    void addSubtitle(const std::string& cutsceneId, const std::string& text, float duration, bool waitForEnd = true);
    void addFlash(const std::string& cutsceneId, float duration, const sf::Color& color = sf::Color::White, bool waitForEnd = false);
    void addDialogue(const std::string& cutsceneId, const std::string& dialogueId);
    void addFadeIn(const std::string& cutsceneId, float duration);
    void addFadeOut(const std::string& cutsceneId, float duration);
    void addPlaySound(const std::string& cutsceneId, const std::string& soundId, float volume = 1.f);
    void addCallback(const std::string& cutsceneId, std::function<void()> callback);
    void addLetterbox(const std::string& cutsceneId, float height = 100.f, float duration = 0.5f, bool waitForEnd = true);
    void addHideLetterbox(const std::string& cutsceneId, float duration = 0.5f, bool waitForEnd = true);

    // =========================================================
    // LECTURE
    // =========================================================
    void play(const std::string& id, bool queue = false);
    void stop();
    void pause();
    void resume();
    void skip();
    void skip(SkipMode mode);

    bool isPlaying() const { return m_state == CutsceneState::Playing; }
    bool isPaused() const { return m_state == CutsceneState::Paused; }
    bool isSkipping() const { return m_skippingOut; }
    bool isActive() const { return m_state != CutsceneState::Idle; }
    float getProgress() const;
    std::string getCurrentId() const;

    void queue(const std::string& id);
    void clearQueue();
    void playNext();

    // =========================================================
    // UI
    // =========================================================
    void setSkipText(const std::string& text, const sf::Font& font, unsigned int size = 20);
    void setSubtitleStyle(const sf::Font& font, unsigned int size = 26, const sf::Color& color = sf::Color::White);
    void setLetterboxColor(const sf::Color& color);

    // =========================================================
    // UPDATE & RENDER
    // =========================================================
    void update(float dt);
    void render(sf::RenderWindow& window);

    // =========================================================
    // CALLBACKS
    // =========================================================
    void setOnStart(std::function<void(const std::string&)> cb) { m_onStart = cb; }
    void setOnComplete(std::function<void(const std::string&)> cb) { m_onComplete = cb; }
};

} // namespace Effects
} // namespace win