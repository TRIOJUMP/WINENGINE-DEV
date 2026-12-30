// win/Effects/CutsceneSystem.cpp
#include <win/Effects/CutsceneSystem.hpp>
#include <win/Utils/Logger.hpp>
#include <cmath>
#include <algorithm>
#include <random>

namespace win {
namespace Effects {

static float easeLinear(float t) { return t; }
static float easeInQuad(float t) { return t * t; }
static float easeOutQuad(float t) { return t * (2.f - t); }
static float easeInOutQuad(float t) { return t < 0.5f ? 2.f * t * t : 1.f - std::pow(-2.f * t + 2.f, 2.f) / 2.f; }
static float easeOutCubic(float t) { return 1.f - std::pow(1.f - t, 3.f); }
static float easeInOutCubic(float t) { return t < 0.5f ? 4.f * t * t * t : 1.f - std::pow(-2.f * t + 2.f, 3.f) / 2.f; }
static float easeOutElastic(float t) {
    if (t == 0.f || t == 1.f) return t;
    return std::pow(2.f, -10.f * t) * std::sin((t - 0.075f) * (2.f * 3.14159265f) / 0.3f) + 1.f;
}
static float easeOutBounce(float t) {
    if (t < 1.f / 2.75f) return 7.5625f * t * t;
    if (t < 2.f / 2.75f) { t -= 1.5f / 2.75f; return 7.5625f * t * t + 0.75f; }
    if (t < 2.5f / 2.75f) { t -= 2.25f / 2.75f; return 7.5625f * t * t + 0.9375f; }
    t -= 2.625f / 2.75f;
    return 7.5625f * t * t + 0.984375f;
}

float CutsceneManager::getEased(float t, const std::string& easing) {
    t = std::clamp(t, 0.f, 1.f);
    if (easing == "inQuad") return easeInQuad(t);
    if (easing == "outQuad") return easeOutQuad(t);
    if (easing == "inOutQuad") return easeInOutQuad(t);
    if (easing == "outCubic") return easeOutCubic(t);
    if (easing == "inOutCubic") return easeInOutCubic(t);
    if (easing == "outElastic") return easeOutElastic(t);
    if (easing == "outBounce") return easeOutBounce(t);
    return easeLinear(t);
}

static sf::Font& getDummyCutsceneFont() {
    static sf::Font font;
    return font;
}

CutsceneManager::CutsceneManager()
    : m_skipText(getDummyCutsceneFont(), "", 20)
    , m_subtitleText(getDummyCutsceneFont(), "", 26) {
    WIN_LOG_INFO("CutsceneManager created");
    m_letterboxActive = false;
    m_letterboxTop.setFillColor(sf::Color::Black);
    m_letterboxBottom.setFillColor(sf::Color::Black);
    m_skipText.setFillColor(sf::Color(200, 200, 200, 180));
    m_subtitleText.setFillColor(sf::Color::White);
}

CutsceneManager::~CutsceneManager() {
    WIN_LOG_INFO("CutsceneManager destroyed");
}

void CutsceneManager::setCamera(Camera2D& camera) {
    m_camera = &camera;
    m_originalCameraPos = camera.getPosition();
    m_originalZoom = camera.getZoom();
}

void CutsceneManager::setTimerManager(TimerManager& timer) { m_timer = &timer; }
void CutsceneManager::setAudioManager(AudioManager& audio) { m_audio = &audio; }
void CutsceneManager::setDialogueManager(Dialogue::DialogueManager& dialogue) { m_dialogue = &dialogue; }
void CutsceneManager::setTransition(Transition& transition) { m_transition = &transition; }
void CutsceneManager::setEntityManager(EntityManager& entities) { m_entities = &entities; }

void CutsceneManager::addCutscene(const Cutscene& cutscene) {
    m_cutscenes[cutscene.id] = cutscene;
    WIN_LOG_INFO("Added cutscene: " + cutscene.id);
}

void CutsceneManager::removeCutscene(const std::string& id) {
    m_cutscenes.erase(id);
}

bool CutsceneManager::hasCutscene(const std::string& id) const {
    return m_cutscenes.find(id) != m_cutscenes.end();
}

Cutscene* CutsceneManager::getCutscene(const std::string& id) {
    auto it = m_cutscenes.find(id);
    return it != m_cutscenes.end() ? &it->second : nullptr;
}

Cutscene& CutsceneManager::createCutscene(const std::string& id, const std::string& name) {
    Cutscene cutscene;
    cutscene.id = id;
    cutscene.name = name;
    m_cutscenes[id] = cutscene;
    return m_cutscenes[id];
}

void CutsceneManager::addWait(const std::string& cutsceneId, float duration) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "wait";
        event.duration = duration;
        event.waitForEnd = true;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addMoveCamera(const std::string& cutsceneId, const sf::Vector2f& target, float duration, const std::string& easing, bool waitForEnd) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "camera";
        event.cameraTarget = target;
        event.moveCamera = true;
        event.duration = duration;
        event.easing = easing;
        event.waitForEnd = waitForEnd;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addZoomCamera(const std::string& cutsceneId, float targetZoom, float duration, const std::string& easing, bool waitForEnd) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "camera";
        event.cameraZoom = targetZoom;
        event.changeZoom = true;
        event.duration = duration;
        event.easing = easing;
        event.waitForEnd = waitForEnd;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addShakeCamera(const std::string& cutsceneId, float intensity, float duration, bool waitForEnd) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "shake";
        event.shakeIntensity = intensity;
        event.duration = duration;
        event.waitForEnd = waitForEnd;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addSubtitle(const std::string& cutsceneId, const std::string& text, float duration, bool waitForEnd) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "subtitle";
        event.text = text;
        event.duration = duration;
        event.waitForEnd = waitForEnd;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addFlash(const std::string& cutsceneId, float duration, const sf::Color& color, bool waitForEnd) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "flash";
        event.duration = duration;
        event.flashColor = color;
        event.waitForEnd = waitForEnd;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addDialogue(const std::string& cutsceneId, const std::string& dialogueId) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "dialogue";
        event.dialogueId = dialogueId;
        event.duration = 0.f;
        event.waitForEnd = false;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addFadeIn(const std::string& cutsceneId, float duration) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "fadeIn";
        event.duration = duration;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addFadeOut(const std::string& cutsceneId, float duration) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "fadeOut";
        event.duration = duration;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addPlaySound(const std::string& cutsceneId, const std::string& soundId, float volume) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "sound";
        event.soundId = soundId;
        event.volume = volume;
        event.duration = 0.f;
        event.waitForEnd = false;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addCallback(const std::string& cutsceneId, std::function<void()> callback) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "callback";
        event.callback = std::move(callback);
        event.duration = 0.f;
        event.waitForEnd = false;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addLetterbox(const std::string& cutsceneId, float height, float duration, bool waitForEnd) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "letterbox";
        event.letterboxHeight = height;
        event.duration = duration;
        event.waitForEnd = waitForEnd;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::addHideLetterbox(const std::string& cutsceneId, float duration, bool waitForEnd) {
    auto it = m_cutscenes.find(cutsceneId);
    if (it != m_cutscenes.end()) {
        CutsceneEvent event;
        event.type = "hideLetterbox";
        event.duration = duration;
        event.waitForEnd = waitForEnd;
        it->second.events.push_back(event);
    }
}

void CutsceneManager::play(const std::string& id, bool queue) {
    auto it = m_cutscenes.find(id);
    if (it == m_cutscenes.end()) {
        WIN_LOG_ERROR("Cutscene not found: " + id);
        return;
    }

    if (queue && m_state == CutsceneState::Playing) {
        m_queue.push(id);
        WIN_LOG_INFO("Queued cutscene: " + id);
        return;
    }

    if (m_state == CutsceneState::Playing || m_state == CutsceneState::Paused) {
        stopInternal(false);
    }

    m_activeCutscene = &it->second;
    m_currentEventIndex = 0;
    m_currentTime = 0.f;
    m_state = CutsceneState::Playing;
    m_skippingOut = false;
    m_skipOutElapsed = 0.f;
    m_activeEvents.clear();
    m_activeSubtitle.clear();
    m_subtitleAlpha = 0.f;
    m_flashAlpha = 0.f;

    if (m_camera) {
        m_originalCameraPos = m_camera->getPosition();
        m_originalZoom = m_camera->getZoom();
    }

    if (m_activeCutscene->onStart) {
        m_activeCutscene->onStart();
    }
    if (m_onStart) {
        m_onStart(id);
    }

    WIN_LOG_INFO("Playing cutscene: " + id);
}

void CutsceneManager::stopInternal(bool restoreCamera) {
    if (!m_activeCutscene) return;

    cleanup();

    if (restoreCamera && m_camera) {
        m_camera->setPosition(m_originalCameraPos);
        m_camera->setZoom(m_originalZoom);
    }

    if (m_dialogue && m_dialogue->isActive()) {
        m_dialogue->stopDialogue();
    }

    std::string finishedId = m_activeCutscene->id;
    auto onCompleteLocal = m_activeCutscene->onComplete;

    m_activeCutscene = nullptr;
    m_state = CutsceneState::Finished;
    m_skippingOut = false;
    m_skipOutElapsed = 0.f;
    m_currentEventIndex = 0;
    m_currentTime = 0.f;
    m_activeEvents.clear();
    m_activeSubtitle.clear();
    m_subtitleAlpha = 0.f;
    m_flashAlpha = 0.f;

    if (onCompleteLocal) {
        onCompleteLocal();
    }
    if (m_onComplete) {
        m_onComplete(finishedId);
    }

    playNext();
}

void CutsceneManager::stop() {
    stopInternal(m_restoreCameraOnEnd);
}

void CutsceneManager::pause() {
    if (m_state == CutsceneState::Playing && !m_skippingOut) {
        m_state = CutsceneState::Paused;
        WIN_LOG_INFO("Cutscene paused");
    }
}

void CutsceneManager::resume() {
    if (m_state == CutsceneState::Paused) {
        m_state = CutsceneState::Playing;
        WIN_LOG_INFO("Cutscene resumed");
    }
}

void CutsceneManager::skip() {
    skip(m_skipMode);
}

void CutsceneManager::skip(SkipMode mode) {
    if (!m_activeCutscene || !m_activeCutscene->skippable) return;

    if (mode == SkipMode::Instant || m_skippingOut) {
        WIN_LOG_INFO("Skipping cutscene (instant): " + m_activeCutscene->id);
        stopInternal(m_restoreCameraOnSkip);
        return;
    }

    WIN_LOG_INFO("Skipping cutscene (smooth): " + m_activeCutscene->id);
    m_state = CutsceneState::Playing;
    m_skippingOut = true;
    m_skipOutElapsed = 0.f;
    if (m_camera) {
        m_skipStartCameraPos = m_camera->getPosition();
        m_skipStartZoom = m_camera->getZoom();
    }
    m_skipStartLetterboxProgress = m_letterboxActive ? m_letterboxProgress : 0.f;
    m_skipStartSubtitleAlpha = m_subtitleAlpha;
    m_skipStartFlashAlpha = m_flashAlpha;
    m_activeEvents.clear();
}

void CutsceneManager::playNext() {
    if (m_queue.empty()) {
        if (m_state == CutsceneState::Finished) {
            m_state = CutsceneState::Idle;
        }
        return;
    }

    std::string nextId = m_queue.front();
    m_queue.pop();
    play(nextId);
}

float CutsceneManager::getProgress() const {
    if (!m_activeCutscene || m_activeCutscene->events.empty()) return 0.f;
    return static_cast<float>(m_currentEventIndex) / static_cast<float>(m_activeCutscene->events.size());
}

std::string CutsceneManager::getCurrentId() const {
    return m_activeCutscene ? m_activeCutscene->id : "";
}

void CutsceneManager::queue(const std::string& id) {
    if (hasCutscene(id)) {
        m_queue.push(id);
    }
}

void CutsceneManager::clearQueue() {
    while (!m_queue.empty()) m_queue.pop();
}

void CutsceneManager::processEvent(CutsceneEvent& event, float dt) {
    (void)dt;

    if (event.type == "camera" || event.type == "wait" || event.type == "shake" ||
        event.type == "subtitle" || event.type == "flash") {
        // Gérés par ActiveEvent
    } else if (event.type == "dialogue") {
        if (!event.triggered && m_dialogue && !event.dialogueId.empty()) {
            m_dialogue->startDialogue(event.dialogueId);
            event.triggered = true;
        }
    } else if (event.type == "fadeIn") {
        if (!event.triggered && m_transition) {
            m_transition->playFadeIn(event.duration);
            event.triggered = true;
        }
    } else if (event.type == "fadeOut") {
        if (!event.triggered && m_transition) {
            m_transition->playFadeOut(event.duration);
            event.triggered = true;
        }
    } else if (event.type == "sound") {
        if (!event.triggered && m_audio && !event.soundId.empty()) {
            m_audio->playSFX(event.soundId, event.volume);
            event.triggered = true;
        }
    } else if (event.type == "callback") {
        if (!event.triggered && event.callback) {
            event.callback();
            event.triggered = true;
        }
    }
}

void CutsceneManager::updateCamera(const ActiveEvent& active, float progress) {
    if (!m_camera) return;

    float eased = getEased(progress, active.event.easing);

    if (active.event.moveCamera) {
        sf::Vector2f newPos = active.startCameraPos + (active.event.cameraTarget - active.startCameraPos) * eased;
        m_camera->setPosition(newPos);
    }

    if (active.event.changeZoom) {
        float newZoom = active.startZoom + (active.event.cameraZoom - active.startZoom) * eased;
        m_camera->setZoom(newZoom);
    }
}

void CutsceneManager::updateLetterbox(float progress, float height) {
    m_letterboxProgress = std::clamp(progress, 0.f, 1.f);
    m_letterboxHeight = std::max(0.f, height);
}

void CutsceneManager::cleanup() {
    m_letterboxActive = false;
    m_letterboxProgress = 0.f;
    m_letterboxTop.setSize({0.f, 0.f});
    m_letterboxBottom.setSize({0.f, 0.f});

    if (m_transition && m_transition->isPlaying()) {
        m_transition->stop();
    }
}

void CutsceneManager::update(float dt) {
    if (m_state != CutsceneState::Playing) return;
    if (!m_activeCutscene) return;

    if (m_skippingOut) {
        m_skipOutElapsed += dt;
        float t = std::clamp(m_skipOutElapsed / m_smoothSkipDuration, 0.f, 1.f);
        float eased = easeOutCubic(t);

        if (m_restoreCameraOnSkip && m_camera) {
            m_camera->setPosition(m_skipStartCameraPos + (m_originalCameraPos - m_skipStartCameraPos) * eased);
            m_camera->setZoom(m_skipStartZoom + (m_originalZoom - m_skipStartZoom) * eased);
        }
        m_letterboxProgress = m_skipStartLetterboxProgress * (1.f - eased);
        if (m_letterboxProgress <= 0.001f) m_letterboxActive = false;
        m_subtitleAlpha = m_skipStartSubtitleAlpha * (1.f - eased);
        m_flashAlpha = m_skipStartFlashAlpha * (1.f - eased);

        if (t >= 1.f) {
            stopInternal(m_restoreCameraOnSkip);
        }
        return;
    }

    float scaledDt = dt * m_playbackSpeed;
    m_currentTime += scaledDt;

    bool blockingActive = false;

    for (auto it = m_activeEvents.begin(); it != m_activeEvents.end();) {
        it->elapsed += scaledDt;
        const float progress = it->event.duration > 0.f
            ? std::min(1.f, it->elapsed / it->event.duration) : 1.f;

        if (it->event.type == "camera") {
            updateCamera(*it, progress);
        } else if (it->event.type == "shake") {
            if (m_camera) {
                float mag = it->event.shakeIntensity * (1.f - progress);
                static std::mt19937 rng{std::random_device{}()};
                std::uniform_real_distribution<float> angDist(0.f, 6.2831853f);
                float a = angDist(rng);
                m_camera->setPosition({it->startCameraPos.x + std::cos(a) * mag,
                                       it->startCameraPos.y + std::sin(a) * mag});
                if (progress >= 1.f) {
                    m_camera->setPosition(it->startCameraPos);
                }
            }
        } else if (it->event.type == "subtitle") {
            m_activeSubtitle = it->event.text;
            float fadeDur = std::min(0.25f, it->event.duration * 0.2f);
            float a = 1.f;
            if (fadeDur > 0.f) {
                if (it->elapsed < fadeDur) a = it->elapsed / fadeDur;
                else if (it->elapsed > it->event.duration - fadeDur) a = (it->event.duration - it->elapsed) / fadeDur;
            }
            m_subtitleAlpha = std::clamp(a, 0.f, 1.f);
            if (progress >= 1.f) {
                m_activeSubtitle.clear();
                m_subtitleAlpha = 0.f;
            }
        } else if (it->event.type == "flash") {
            m_flashColor = it->event.flashColor;
            m_flashAlpha = 1.f - progress;
        } else if (it->event.type == "letterbox") {
            m_letterboxActive = true;
            updateLetterbox(progress, it->event.letterboxHeight);
        } else if (it->event.type == "hideLetterbox") {
            updateLetterbox(1.f - progress, m_letterboxHeight);
            if (progress >= 1.f) m_letterboxActive = false;
        } else {
            processEvent(it->event, scaledDt);
        }

        if (progress >= 1.f) {
            it = m_activeEvents.erase(it);
        } else {
            if (it->event.waitForEnd) blockingActive = true;
            ++it;
        }
    }

    while (!blockingActive && m_currentEventIndex < m_activeCutscene->events.size()) {
        const auto& event = m_activeCutscene->events[m_currentEventIndex];

        ActiveEvent active;
        active.event = event;
        active.elapsed = 0.f;
        if (m_camera) {
            active.startCameraPos = m_camera->getPosition();
            active.startZoom = m_camera->getZoom();
        }

        if (event.type == "camera") {
            updateCamera(active, event.duration > 0.f ? 0.f : 1.f);
        } else if (event.type == "subtitle") {
            m_activeSubtitle = event.text;
            m_subtitleAlpha = event.duration > 0.f ? 0.f : 1.f;
        } else if (event.type == "flash") {
            m_flashColor = event.flashColor;
            m_flashAlpha = 1.f;
        } else if (event.type == "letterbox") {
            m_letterboxActive = true;
            updateLetterbox(event.duration > 0.f ? 0.f : 1.f, event.letterboxHeight);
        } else if (event.type == "hideLetterbox") {
            updateLetterbox(event.duration > 0.f ? 1.f : 0.f, m_letterboxHeight);
            if (event.duration <= 0.f) m_letterboxActive = false;
        } else {
            processEvent(active.event, 0.f);
        }

        if (event.duration > 0.f) {
            bool shouldBlock = event.waitForEnd;
            m_activeEvents.push_back(std::move(active));
            m_currentEventIndex++;
            if (shouldBlock) {
                blockingActive = true;
                break;
            }
        } else {
            m_currentEventIndex++;
        }
    }

    if (m_currentEventIndex >= m_activeCutscene->events.size() && m_activeEvents.empty()) {
        stop();
    }
}

void CutsceneManager::render(sf::RenderWindow& window) {
    if (m_state != CutsceneState::Playing && m_state != CutsceneState::Paused) return;

    const sf::Vector2u size = window.getSize();
    if (size.x == 0 || size.y == 0) return;

    sf::View savedView = window.getView();
    sf::View screenView(sf::FloatRect({0.f, 0.f}, {static_cast<float>(size.x), static_cast<float>(size.y)}));
    window.setView(screenView);

    if (m_flashAlpha > 0.001f) {
        sf::RectangleShape flash({static_cast<float>(size.x), static_cast<float>(size.y)});
        sf::Color fc = m_flashColor;
        fc.a = static_cast<uint8_t>(std::clamp(m_flashAlpha, 0.f, 1.f) * 255.f);
        flash.setFillColor(fc);
        window.draw(flash);
    }

    const float height = std::min(m_letterboxHeight * m_letterboxProgress,
                                  static_cast<float>(size.y) * 0.5f);
    if (m_letterboxActive && height > 0.5f) {
        m_letterboxTop.setSize({static_cast<float>(size.x), height});
        m_letterboxTop.setPosition({0.f, 0.f});
        m_letterboxBottom.setSize({static_cast<float>(size.x), height});
        m_letterboxBottom.setPosition({0.f, static_cast<float>(size.y) - height});
        window.draw(m_letterboxTop);
        window.draw(m_letterboxBottom);
    }

    if (m_hasCustomSubtitleFont && !m_activeSubtitle.empty() && m_subtitleAlpha > 0.01f) {
        m_subtitleText.setString(sf::String::fromUtf8(m_activeSubtitle.begin(), m_activeSubtitle.end()));
        sf::FloatRect tb = m_subtitleText.getLocalBounds();
        m_subtitleText.setOrigin({tb.position.x + tb.size.x * 0.5f, tb.position.y + tb.size.y * 0.5f});
        m_subtitleText.setPosition({static_cast<float>(size.x) * 0.5f, static_cast<float>(size.y) - 72.f});
        sf::Color c = m_subtitleText.getFillColor();
        c.a = static_cast<uint8_t>(m_subtitleAlpha * 255.f);
        m_subtitleText.setFillColor(c);
        window.draw(m_subtitleText);
    }

    if (!m_skippingOut && m_activeCutscene && m_activeCutscene->skippable && m_hasCustomSkipText) {
        m_skipText.setPosition({static_cast<float>(size.x) * 0.5f,
                                static_cast<float>(size.y) - 34.f});
        window.draw(m_skipText);
    }
    window.setView(savedView);
}

void CutsceneManager::setSkipText(const std::string& text, const sf::Font& font, unsigned int size) {
    m_skipText.setFont(font);
    m_skipText.setString(sf::String::fromUtf8(text.begin(), text.end()));
    m_skipText.setCharacterSize(size);
    sf::FloatRect bounds = m_skipText.getLocalBounds();
    m_skipText.setOrigin({bounds.position.x + bounds.size.x * 0.5f, bounds.position.y + bounds.size.y * 0.5f});
    m_hasCustomSkipText = !text.empty();
}

void CutsceneManager::setSubtitleStyle(const sf::Font& font, unsigned int size, const sf::Color& color) {
    m_subtitleText.setFont(font);
    m_subtitleText.setCharacterSize(size);
    m_subtitleText.setFillColor(color);
    m_hasCustomSubtitleFont = true;
}

void CutsceneManager::setLetterboxColor(const sf::Color& color) {
    m_letterboxTop.setFillColor(color);
    m_letterboxBottom.setFillColor(color);
}

} // namespace Effects
} // namespace win