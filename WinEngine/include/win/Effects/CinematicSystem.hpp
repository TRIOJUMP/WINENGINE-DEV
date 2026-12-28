// win/Effects/CinematicSystem.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <functional>
#include <memory>
#include <unordered_map>
#include <queue>
#include <mutex>
#include <fstream>
#include <nlohmann/json.hpp>
#include <win/Graphics/Camera2D.hpp>
#include <win/Core/TimerManager.hpp>
#include <win/Utils/EventBus.hpp>
#include <win/Audio/AudioManager.hpp>
#include <win/Gameplay/DialogueSystem.hpp>
#include <win/Resources/ResourceManager.hpp>

namespace win {
class EntityManager;
namespace Effects {

class EffectsManager;

struct CinematicVariableChanged : Event {
    std::string name;
    int value = 0;

    CinematicVariableChanged(const std::string& variableName, int variableValue)
        : name(variableName), value(variableValue) {}
    std::string getName() const override { return "CinematicVariableChanged"; }
};

struct CinematicCustomEvent : Event {
    std::string cinematicId;
    std::string eventId;
    std::string targetId;

    CinematicCustomEvent(const std::string& cinematic, const std::string& event,
                         const std::string& target)
        : cinematicId(cinematic), eventId(event), targetId(target) {}
    std::string getName() const override { return "CinematicCustomEvent"; }
};

enum class CinematicCameraType {
    Fixed, Follow, Path, Spline, Shake, Zoom, Pan, Custom
};

enum class CinematicEventType {
    None, Wait, Dialogue, MoveCamera, ZoomCamera, ShakeCamera,
    FadeIn, FadeOut, PlaySound, PlayMusic, StopMusic,
    ShowText, HideText, ShowImage, HideImage, SetVariable,
    Callback, SpawnEntity, MoveEntity, AnimateEntity,
    StartEffect, StopEffect, Letterbox, RemoveLetterbox, Subtitle, Custom
};

enum class ScreenEffectType {
    None,
    Fade,
    Shake,
    ChromaticAberration,
    Vignette,
    Pixelate,
    Blur,
    Bloom,
    Grayscale,
    Sepia,
    Invert,
    RadialBlur,
    Ripple,
    Dissolve,
    Shatter
};

struct Waypoint {
    sf::Vector2f position;
    float duration = 0.f;
    float delay = 0.f;
    std::function<float(float)> easing = nullptr;
    std::string easingName = "linear";
    std::string name;
};

struct CinematicEvent {
    std::string id;
    CinematicEventType type = CinematicEventType::None;
    float startTime = 0.f;
    float duration = 0.f;
    float endTime = 0.f;

    sf::Vector2f startValue = {0.f, 0.f};
    sf::Vector2f endValue = {0.f, 0.f};
    bool hasExplicitStart = false;
    std::function<float(float)> easing = nullptr;
    std::string easingName = "linear";
    bool relative = false;

    std::string targetId;
    sf::Vector2f offset = {0.f, 0.f};
    std::vector<Waypoint> waypoints;

    std::string dialogueId;
    std::string speaker;
    std::string text;

    std::string soundId;
    float volume = 1.f;
    float fadeTime = 0.f;

    std::string textContent;
    sf::Vector2f textPosition = {0.f, 0.f};
    unsigned int textSize = 24;
    sf::Color textColor = sf::Color::White;
    std::string imageId;
    std::string textureId;
    sf::Vector2f imagePosition = {0.f, 0.f};
    sf::Vector2f imageScale = {1.f, 1.f};

    float letterboxHeight = 100.f;
    sf::Color letterboxColor = sf::Color::Black;

    std::string variableName;
    int variableValue = 0;

    std::function<void()> callback;

    std::string entityTag;
    std::string entityType;
    sf::Vector2f spawnPosition = {0.f, 0.f};

    std::string animationName;
    bool loop = false;

    ScreenEffectType effectType = ScreenEffectType::None;
    float effectIntensity = 1.f;

    std::string subtitleText;
    float subtitleDuration = 2.f;

    bool completed = false;
    bool started = false;

    nlohmann::json toJson() const;
    static CinematicEvent fromJson(const nlohmann::json& j);
};

struct Cinematic {
    std::string id;
    std::string name;
    std::string description;
    std::vector<CinematicEvent> events;
    float totalDuration = 0.f;
    bool loop = false;
    bool autoStart = false;
    int priority = 0;
    bool skippable = true;
    std::function<bool()> canSkip;

    std::function<void()> onStart;
    std::function<void()> onComplete;
    std::function<void(float)> onProgress;
    std::function<void(const CinematicEvent&)> onEventStart;
    std::function<void(const CinematicEvent&)> onEventComplete;

    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j);
    bool saveToFile(const std::string& filePath) const;
    bool loadFromFile(const std::string& filePath);
};

class CinematicSystem {
public:
    enum class SkipMode {
        Instant, // Skip brutal : coupe immédiatement
        Smooth   // Skip doux : fondu de sortie + retour fluide de la caméra
    };

private:
    std::unordered_map<std::string, Cinematic> m_cinematics;
    Cinematic* m_activeCinematic = nullptr;
    size_t m_currentEventIndex = 0;
    float m_currentTime = 0.f;
    float m_playbackSpeed = 1.f;
    bool m_playing = false;
    bool m_paused = false;
    bool m_restoreCameraOnComplete = false;
    bool m_restoreCameraOnSkip = true;
    bool m_showProgressBar = false;

    // Skip doux
    SkipMode m_skipMode = SkipMode::Smooth;
    float m_smoothSkipDuration = 0.45f;
    bool m_skippingOut = false;
    float m_skipOutElapsed = 0.f;
    float m_skipOutAlpha = 1.f;
    sf::Vector2f m_skipStartCameraPos = {0.f, 0.f};
    float m_skipStartZoom = 1.f;
    float m_skipStartLetterboxProgress = 0.f;
    float m_skipStartFadeAlpha = 0.f;

    struct ActiveEvent {
        CinematicEvent* event = nullptr;
        float elapsed = 0.f;
        sf::Vector2f startCameraPos = {0.f, 0.f};
        float startZoom = 1.f;
        sf::Vector2f startEntityPos = {0.f, 0.f};
        std::unique_ptr<sf::Sprite> image;
        bool visible = true;
    };
    std::vector<ActiveEvent> m_activeEvents;
    std::vector<std::function<void()>> m_deferredActions;

    Camera2D* m_camera = nullptr;
    sf::Vector2f m_originalCameraPos = {0.f, 0.f};
    float m_originalZoom = 1.f;
    bool m_cameraLocked = false;

    sf::RectangleShape m_topLetterbox;
    sf::RectangleShape m_bottomLetterbox;
    bool m_letterboxActive = false;
    float m_letterboxProgress = 0.f;
    float m_letterboxHeight = 100.f;
    sf::RectangleShape m_fadeOverlay;
    float m_fadeAlpha = 0.f;
    sf::Color m_fadeColor = sf::Color::Black;

    sf::Text m_subtitleText;
    sf::Text m_skipText;
    bool m_hasCustomSkipText = false;
    float m_skipTimer = 0.f;
    float m_skipDelay = 0.25f;

    TimerManager* m_timerManager = nullptr;
    EventBus* m_eventBus = nullptr;
    AudioManager* m_audioManager = nullptr;
    Dialogue::DialogueManager* m_dialogueManager = nullptr;
    EntityManager* m_entityManager = nullptr;
    EffectsManager* m_effectsManager = nullptr;
    ResourceManager* m_resourceManager = nullptr;

    std::function<void(const std::string&)> m_onCinematicStart;
    std::function<void(const std::string&)> m_onCinematicComplete;
    std::function<void(float)> m_onProgress;
    std::function<void(const std::string&)> m_onSkip;

    std::queue<std::string> m_cinematicQueue;
    mutable std::mutex m_mutex;

    void processEvent(ActiveEvent& active, float dt);
    void updateCamera(const ActiveEvent& active, float progress);
    void updateLetterbox(float progress, float height = 100.f);
    void stopActive(bool startNext, bool restoreCamera);
    void calculateTotalDuration(Cinematic& cinematic);
    void sortEventsByTime(Cinematic& cinematic);
    void cleanup();
    static float applyNamedEasing(float t, const std::string& name);

public:
    CinematicSystem();
    ~CinematicSystem();

    void setCamera(Camera2D& camera);
    void setTimerManager(TimerManager& manager);
    void setEventBus(EventBus& bus);
    void setAudioManager(AudioManager& manager);
    void setDialogueManager(Dialogue::DialogueManager& manager);
    void setEntityManager(EntityManager& manager);
    void setEffectsManager(EffectsManager& manager);
    void setResourceManager(ResourceManager& manager);

    void setRestoreCameraOnComplete(bool restore) { m_restoreCameraOnComplete = restore; }
    void setRestoreCameraOnSkip(bool restore) { m_restoreCameraOnSkip = restore; }
    void setSkipMode(SkipMode mode) { m_skipMode = mode; }
    SkipMode getSkipMode() const { return m_skipMode; }
    void setSmoothSkipDuration(float seconds) { m_smoothSkipDuration = std::max(0.05f, seconds); }
    void setPlaybackSpeed(float speed) { m_playbackSpeed = std::max(0.1f, std::min(4.f, speed)); }
    float getPlaybackSpeed() const { return m_playbackSpeed; }
    void setShowProgressBar(bool show) { m_showProgressBar = show; }

    bool loadCinematic(const std::string& id, const std::string& filePath);
    bool loadCinematic(const Cinematic& cinematic);
    void unloadCinematic(const std::string& id);
    void unloadAll();
    bool hasCinematic(const std::string& id) const;
    Cinematic* getCinematic(const std::string& id);

    Cinematic& createCinematic(const std::string& id, const std::string& name);
    void addEvent(const std::string& cinematicId, const CinematicEvent& event);
    void removeEvent(const std::string& cinematicId, const std::string& eventId);

    void play(const std::string& id, bool queue = false);
    void stop();
    void pause();
    void resume();
    void skip();
    void skip(SkipMode mode);
    void setSkipDelay(float seconds) { m_skipDelay = seconds; }

    bool isPlaying() const { return m_playing && !m_paused; }
    bool isPaused() const { return m_paused; }
    bool isSkipping() const { return m_skippingOut; }
    bool isActive() const { return m_activeCinematic != nullptr; }
    float getProgress() const;
    std::string getCurrentCinematicId() const;

    void queueCinematic(const std::string& id);
    void clearQueue();
    bool hasQueue() const { return !m_cinematicQueue.empty(); }
    void playNext();

    static CinematicEvent createWait(float duration);
    static CinematicEvent createMoveCamera(const sf::Vector2f& target, float duration,
                                            std::function<float(float)> easing = nullptr);
    static CinematicEvent createZoomCamera(float targetZoom, float duration,
                                            std::function<float(float)> easing = nullptr);
    static CinematicEvent createShakeCamera(float intensity, float duration);
    static CinematicEvent createFadeIn(float duration);
    static CinematicEvent createFadeOut(float duration);
    static CinematicEvent createPlaySound(const std::string& soundId, float volume = 1.f);
    static CinematicEvent createPlayMusic(const std::string& musicId, float volume = 0.7f,
                                           bool loop = true);
    static CinematicEvent createStopMusic(float fadeTime = 0.f);
    static CinematicEvent createShowText(const std::string& text, float duration,
                                          const sf::Vector2f& position = {0.f, -300.f},
                                          unsigned int size = 36);
    static CinematicEvent createHideText(const std::string& textId = "");
    static CinematicEvent createShowImage(const std::string& imageId, const std::string& textureId,
                                           const sf::Vector2f& position, float duration = 0.f);
    static CinematicEvent createHideImage(const std::string& imageId = "");
    static CinematicEvent createSubtitle(const std::string& text, float duration = 2.f,
                                          const sf::Vector2f& position = {0.f, 0.f},
                                          unsigned int size = 24);
    static CinematicEvent createLetterbox(float height, float duration = 0.5f);
    static CinematicEvent createRemoveLetterbox(float duration = 0.5f);
    static CinematicEvent createCallback(std::function<void()> callback);
    static CinematicEvent createDialogue(const std::string& dialogueId);
    static CinematicEvent createSetVariable(const std::string& name, int value);
    static CinematicEvent createSpawnEntity(const std::string& tag,
                                              const std::string& entityType,
                                              const sf::Vector2f& position);
    static CinematicEvent createMoveEntity(const std::string& tag,
                                             const sf::Vector2f& target,
                                             float duration, bool relative = false,
                                             std::function<float(float)> easing = nullptr);
    static CinematicEvent createAnimateEntity(const std::string& tag,
                                                const std::string& animationName,
                                                bool loop = true);
    static CinematicEvent createStartEffect(ScreenEffectType type, float duration,
                                              float intensity = 1.f);
    static CinematicEvent createStopEffect(ScreenEffectType type);
    static CinematicEvent createCustom(const std::string& eventId,
                                        const std::string& targetId = "",
                                        std::function<void()> callback = nullptr);

    void setSkipText(const std::string& text, const sf::Font& font, unsigned int size = 20);
    void setSubtitleStyle(const sf::Font& font, unsigned int size = 24,
                          const sf::Color& color = sf::Color::White);
    void setLetterboxColor(const sf::Color& color) {
        m_topLetterbox.setFillColor(color);
        m_bottomLetterbox.setFillColor(color);
    }
    void setFadeColor(const sf::Color& color) { m_fadeColor = color; }

    void update(float dt);
    void render(sf::RenderWindow& window);

    void setOnCinematicStart(std::function<void(const std::string&)> cb) { m_onCinematicStart = cb; }
    void setOnCinematicComplete(std::function<void(const std::string&)> cb) { m_onCinematicComplete = cb; }
    void setOnProgress(std::function<void(float)> cb) { m_onProgress = cb; }
    void setOnSkip(std::function<void(const std::string&)> cb) { m_onSkip = cb; }
};

} // namespace Effects
} // namespace win