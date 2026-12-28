// win/Effects/CinematicSystem.cpp
#include <win/Effects/CinematicSystem.hpp>
#include <win/Utils/Logger.hpp>
#include <cmath>
#include <algorithm>
#include <random>

namespace win {
namespace Effects {

static sf::Font& getDummyCinematicFont() {
    static sf::Font font;
    return font;
}

static float easeLinear(float t) { return t; }
static float easeInQuad(float t) { return t * t; }
static float easeOutQuad(float t) { return t * (2.f - t); }
static float easeInOutQuad(float t) { return t < 0.5f ? 2.f * t * t : 1.f - std::pow(-2.f * t + 2.f, 2.f) / 2.f; }
static float easeInCubic(float t) { return t * t * t; }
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

float CinematicSystem::applyNamedEasing(float t, const std::string& name) {
    t = std::clamp(t, 0.f, 1.f);
    if (name == "inQuad") return easeInQuad(t);
    if (name == "outQuad") return easeOutQuad(t);
    if (name == "inOutQuad") return easeInOutQuad(t);
    if (name == "inCubic") return easeInCubic(t);
    if (name == "outCubic") return easeOutCubic(t);
    if (name == "inOutCubic") return easeInOutCubic(t);
    if (name == "outElastic") return easeOutElastic(t);
    if (name == "outBounce") return easeOutBounce(t);
    return easeLinear(t);
}

nlohmann::json CinematicEvent::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["type"] = static_cast<int>(type);
    j["startTime"] = startTime;
    j["duration"] = duration;
    j["easingName"] = easingName;

    if (type == CinematicEventType::MoveCamera || type == CinematicEventType::ZoomCamera) {
        j["startValue"] = {{"x", startValue.x}, {"y", startValue.y}};
        j["endValue"] = {{"x", endValue.x}, {"y", endValue.y}};
    }
    if (type == CinematicEventType::Dialogue) j["dialogueId"] = dialogueId;
    if (type == CinematicEventType::PlaySound || type == CinematicEventType::PlayMusic) {
        j["soundId"] = soundId;
        j["volume"] = volume;
        j["loop"] = loop;
    }
    if (type == CinematicEventType::ShowText || type == CinematicEventType::Subtitle) {
        j["text"] = textContent;
        j["textPosition"] = {{"x", textPosition.x}, {"y", textPosition.y}};
        j["textSize"] = textSize;
    }
    if (type == CinematicEventType::SetVariable) {
        j["variableName"] = variableName;
        j["variableValue"] = variableValue;
    }
    if (type == CinematicEventType::Letterbox) j["letterboxHeight"] = letterboxHeight;
    return j;
}

CinematicEvent CinematicEvent::fromJson(const nlohmann::json& j) {
    CinematicEvent e;
    e.id = j.value("id", "");
    e.type = static_cast<CinematicEventType>(j.value("type", 0));
    e.startTime = j.value("startTime", 0.f);
    e.duration = j.value("duration", 0.f);
    e.endTime = e.startTime + e.duration;
    e.easingName = j.value("easingName", "linear");

    if (j.contains("startValue")) {
        e.startValue.x = j["startValue"].value("x", 0.f);
        e.startValue.y = j["startValue"].value("y", 0.f);
        e.hasExplicitStart = true;
    }
    if (j.contains("endValue")) {
        e.endValue.x = j["endValue"].value("x", 0.f);
        e.endValue.y = j["endValue"].value("y", 0.f);
    }

    e.dialogueId = j.value("dialogueId", "");
    e.soundId = j.value("soundId", "");
    e.volume = j.value("volume", 1.f);
    e.loop = j.value("loop", false);
    e.textContent = j.value("text", "");
    e.subtitleText = e.textContent;
    e.variableName = j.value("variableName", "");
    e.variableValue = j.value("variableValue", 0);
    e.letterboxHeight = j.value("letterboxHeight", 100.f);

    if (j.contains("textPosition")) {
        e.textPosition.x = j["textPosition"].value("x", 0.f);
        e.textPosition.y = j["textPosition"].value("y", -300.f);
    }
    e.textSize = j.value("textSize", 36u);
    return e;
}

nlohmann::json Cinematic::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["name"] = name;
    j["description"] = description;
    j["loop"] = loop;
    j["autoStart"] = autoStart;
    j["priority"] = priority;
    j["skippable"] = skippable;
    for (const auto& event : events) j["events"].push_back(event.toJson());
    return j;
}

bool Cinematic::fromJson(const nlohmann::json& j) {
    try {
        id = j.value("id", "");
        name = j.value("name", "");
        description = j.value("description", "");
        loop = j.value("loop", false);
        autoStart = j.value("autoStart", false);
        priority = j.value("priority", 0);
        skippable = j.value("skippable", true);
        events.clear();
        if (j.contains("events")) {
            for (const auto& e : j["events"]) events.push_back(CinematicEvent::fromJson(e));
        }
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to parse cinematic JSON: " + std::string(e.what()));
        return false;
    }
}

bool Cinematic::saveToFile(const std::string& filePath) const {
    try {
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to save cinematic: " + std::string(e.what()));
        return false;
    }
}

bool Cinematic::loadFromFile(const std::string& filePath) {
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        return fromJson(j);
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to load cinematic: " + std::string(e.what()));
        return false;
    }
}

CinematicSystem::CinematicSystem()
    : m_subtitleText(getDummyCinematicFont(), "", 24)
    , m_skipText(getDummyCinematicFont(), "", 20) {
    WIN_LOG_INFO("CinematicSystem created");
    m_topLetterbox.setFillColor(sf::Color::Black);
    m_bottomLetterbox.setFillColor(sf::Color::Black);
    m_subtitleText.setFillColor(sf::Color::White);
    m_skipText.setFillColor(sf::Color(200, 200, 200, 180));
}

CinematicSystem::~CinematicSystem() {
    WIN_LOG_INFO("CinematicSystem destroyed");
}

void CinematicSystem::setCamera(Camera2D& camera) {
    m_camera = &camera;
    m_originalCameraPos = camera.getPosition();
    m_originalZoom = camera.getZoom();
}

void CinematicSystem::setTimerManager(TimerManager& manager) { m_timerManager = &manager; }
void CinematicSystem::setEventBus(EventBus& bus) { m_eventBus = &bus; }
void CinematicSystem::setAudioManager(AudioManager& manager) { m_audioManager = &manager; }
void CinematicSystem::setDialogueManager(Dialogue::DialogueManager& manager) { m_dialogueManager = &manager; }
void CinematicSystem::setEntityManager(EntityManager& manager) { m_entityManager = &manager; }
void CinematicSystem::setEffectsManager(EffectsManager& manager) { m_effectsManager = &manager; }
void CinematicSystem::setResourceManager(ResourceManager& manager) { m_resourceManager = &manager; }

bool CinematicSystem::loadCinematic(const std::string& id, const std::string& filePath) {
    Cinematic cinematic;
    if (!cinematic.loadFromFile(filePath)) return false;
    if (cinematic.id.empty()) cinematic.id = id;
    return loadCinematic(cinematic);
}

bool CinematicSystem::loadCinematic(const Cinematic& cinematic) {
    if (cinematic.id.empty()) {
        WIN_LOG_ERROR("Cannot load cinematic without ID");
        return false;
    }
    Cinematic loaded = cinematic;
    calculateTotalDuration(loaded);
    sortEventsByTime(loaded);
    m_cinematics[loaded.id] = std::move(loaded);
    WIN_LOG_INFO("Loaded cinematic: " + cinematic.id);
    return true;
}

void CinematicSystem::unloadCinematic(const std::string& id) {
    if (m_activeCinematic && m_activeCinematic->id == id) stop();
    m_cinematics.erase(id);
}

void CinematicSystem::unloadAll() {
    stop();
    m_cinematics.clear();
    m_cinematicQueue = std::queue<std::string>();
}

bool CinematicSystem::hasCinematic(const std::string& id) const {
    return m_cinematics.find(id) != m_cinematics.end();
}

Cinematic* CinematicSystem::getCinematic(const std::string& id) {
    auto it = m_cinematics.find(id);
    return it != m_cinematics.end() ? &it->second : nullptr;
}

Cinematic& CinematicSystem::createCinematic(const std::string& id, const std::string& name) {
    Cinematic cinematic;
    cinematic.id = id;
    cinematic.name = name;
    m_cinematics[id] = cinematic;
    return m_cinematics[id];
}

void CinematicSystem::addEvent(const std::string& cinematicId, const CinematicEvent& event) {
    auto it = m_cinematics.find(cinematicId);
    if (it != m_cinematics.end()) {
        it->second.events.push_back(event);
        calculateTotalDuration(it->second);
        sortEventsByTime(it->second);
    }
}

void CinematicSystem::removeEvent(const std::string& cinematicId, const std::string& eventId) {
    auto it = m_cinematics.find(cinematicId);
    if (it != m_cinematics.end()) {
        auto& events = it->second.events;
        events.erase(std::remove_if(events.begin(), events.end(),
            [&eventId](const CinematicEvent& e) { return e.id == eventId; }),
            events.end());
        calculateTotalDuration(it->second);
        sortEventsByTime(it->second);
    }
}

void CinematicSystem::play(const std::string& id, bool queue) {
    auto it = m_cinematics.find(id);
    if (it == m_cinematics.end()) {
        WIN_LOG_ERROR("Cinematic not found: " + id);
        return;
    }

    if (queue && m_playing) {
        m_cinematicQueue.push(id);
        WIN_LOG_INFO("Queued cinematic: " + id);
        return;
    }

    if (m_playing) {
        stopActive(false, false);
    }

    m_activeCinematic = &it->second;
    for (auto& ev : m_activeCinematic->events) {
        ev.started = false;
        ev.completed = false;
    }
    calculateTotalDuration(*m_activeCinematic);

    m_currentEventIndex = 0;
    m_currentTime = 0.f;
    m_playing = true;
    m_paused = false;
    m_skippingOut = false;
    m_skipOutElapsed = 0.f;
    m_skipOutAlpha = 1.f;
    m_skipTimer = 0.f;
    m_fadeAlpha = 0.f;
    m_letterboxActive = false;
    m_letterboxProgress = 0.f;
    m_activeEvents.clear();

    if (m_camera) {
        m_originalCameraPos = m_camera->getPosition();
        m_originalZoom = m_camera->getZoom();
        m_cameraLocked = true;
    }

    while (m_currentEventIndex < m_activeCinematic->events.size() &&
           m_activeCinematic->events[m_currentEventIndex].startTime <= 0.f) {
        auto& event = m_activeCinematic->events[m_currentEventIndex];
        event.started = true;
        event.completed = false;

        ActiveEvent active;
        active.event = &event;
        active.elapsed = 0.f;
        if (m_camera) {
            active.startCameraPos = m_camera->getPosition();
            active.startZoom = m_camera->getZoom();
        }
        if (event.type == CinematicEventType::ShowImage && m_resourceManager && m_resourceManager->hasTexture(event.textureId)) {
            active.image = std::make_unique<sf::Sprite>(m_resourceManager->getTexture(event.textureId));
            auto sz = m_resourceManager->getTexture(event.textureId).getSize();
            active.image->setOrigin({sz.x * 0.5f, sz.y * 0.5f});
            active.image->setScale(event.imageScale);
        }
        if (m_activeCinematic->onEventStart) m_activeCinematic->onEventStart(event);
        processEvent(active, 0.f);
        if (event.duration > 0.f) {
            m_activeEvents.push_back(std::move(active));
        } else if (m_activeCinematic->onEventComplete) {
            m_activeCinematic->onEventComplete(event);
        }

        m_currentEventIndex++;
    }

    if (m_activeCinematic->onStart) m_activeCinematic->onStart();
    if (m_onCinematicStart) m_onCinematicStart(id);

    WIN_LOG_INFO("Playing cinematic: " + id);
}

void CinematicSystem::stopActive(bool startNext, bool restoreCamera) {
    if (!m_activeCinematic) return;

    cleanup();

    if (restoreCamera && m_camera && m_cameraLocked) {
        m_camera->setPosition(m_originalCameraPos);
        m_camera->setZoom(m_originalZoom);
    }
    m_cameraLocked = false;

    m_letterboxActive = false;
    m_letterboxProgress = 0.f;
    m_fadeAlpha = 0.f;
    m_skippingOut = false;
    m_skipOutElapsed = 0.f;
    m_skipOutAlpha = 1.f;
    m_topLetterbox.setSize({0.f, 0.f});
    m_bottomLetterbox.setSize({0.f, 0.f});

    if (m_dialogueManager && m_dialogueManager->isActive()) {
        m_dialogueManager->stopDialogue();
    }

    std::string finishedId = m_activeCinematic->id;
    auto onCompleteLocal = m_activeCinematic->onComplete;

    m_activeCinematic = nullptr;
    m_playing = false;
    m_paused = false;
    m_currentEventIndex = 0;
    m_currentTime = 0.f;
    m_activeEvents.clear();

    if (onCompleteLocal) onCompleteLocal();
    if (m_onCinematicComplete) m_onCinematicComplete(finishedId);

    WIN_LOG_INFO("Stopped cinematic: " + finishedId);

    if (startNext) playNext();
}

void CinematicSystem::stop() {
    stopActive(true, m_restoreCameraOnComplete);
}

void CinematicSystem::pause() {
    if (m_playing && !m_paused && !m_skippingOut) {
        m_paused = true;
        if (m_dialogueManager) m_dialogueManager->pauseDialogue();
        WIN_LOG_INFO("Cinematic paused");
    }
}

void CinematicSystem::resume() {
    if (m_playing && m_paused) {
        m_paused = false;
        if (m_dialogueManager) m_dialogueManager->resumeDialogue();
        WIN_LOG_INFO("Cinematic resumed");
    }
}

void CinematicSystem::skip() {
    skip(m_skipMode);
}

void CinematicSystem::skip(SkipMode mode) {
    if (!m_activeCinematic || !m_activeCinematic->skippable) return;
    if (m_activeCinematic->canSkip && !m_activeCinematic->canSkip()) return;
    if (m_skipTimer < m_skipDelay) return;

    if (mode == SkipMode::Instant || m_skippingOut) {
        if (!m_skippingOut && m_onSkip) m_onSkip(m_activeCinematic->id);
        WIN_LOG_INFO("Skipping cinematic (instant): " + m_activeCinematic->id);
        stopActive(true, m_restoreCameraOnSkip);
        return;
    }

    if (m_onSkip) m_onSkip(m_activeCinematic->id);
    WIN_LOG_INFO("Skipping cinematic (smooth): " + m_activeCinematic->id);
    m_paused = false;
    m_skippingOut = true;
    m_skipOutElapsed = 0.f;
    m_skipOutAlpha = 1.f;
    if (m_camera) {
        m_skipStartCameraPos = m_camera->getPosition();
        m_skipStartZoom = m_camera->getZoom();
    }
    m_skipStartLetterboxProgress = m_letterboxActive ? m_letterboxProgress : 0.f;
    m_skipStartFadeAlpha = m_fadeAlpha;
}

void CinematicSystem::playNext() {
    if (m_cinematicQueue.empty()) return;
    std::string nextId = m_cinematicQueue.front();
    m_cinematicQueue.pop();
    play(nextId);
}

float CinematicSystem::getProgress() const {
    if (!m_activeCinematic || m_activeCinematic->totalDuration <= 0.f) return 0.f;
    return std::min(1.f, m_currentTime / m_activeCinematic->totalDuration);
}

std::string CinematicSystem::getCurrentCinematicId() const {
    return m_activeCinematic ? m_activeCinematic->id : "";
}

void CinematicSystem::queueCinematic(const std::string& id) {
    if (hasCinematic(id)) m_cinematicQueue.push(id);
}

void CinematicSystem::clearQueue() {
    m_cinematicQueue = std::queue<std::string>();
}

void CinematicSystem::processEvent(ActiveEvent& active, float /*dt*/) {
    if (!active.event) return;
    CinematicEvent& event = *active.event;
    float progress = (event.duration > 0.f)
        ? std::clamp(active.elapsed / event.duration, 0.f, 1.f)
        : 1.f;

    switch (event.type) {
        case CinematicEventType::MoveCamera:
        case CinematicEventType::ZoomCamera:
            updateCamera(active, progress);
            break;

        case CinematicEventType::ShakeCamera:
            if (m_camera) {
                float intensity = event.endValue.x * (1.f - progress);
                static std::mt19937 gen{std::random_device{}()};
                std::uniform_real_distribution<float> dist(0.f, 6.2831853f);
                float angle = dist(gen);
                m_camera->setPosition({
                    active.startCameraPos.x + std::cos(angle) * intensity,
                    active.startCameraPos.y + std::sin(angle) * intensity
                });
                if (progress >= 1.f) {
                    m_camera->setPosition(active.startCameraPos);
                }
            }
            break;

        case CinematicEventType::FadeIn:
            m_fadeAlpha = 1.f - progress;
            break;

        case CinematicEventType::FadeOut:
            m_fadeAlpha = progress;
            break;

        case CinematicEventType::PlaySound:
            if (!event.completed && m_audioManager && !event.soundId.empty()) {
                m_audioManager->playSFX(event.soundId, event.volume);
            }
            event.completed = true;
            break;

        case CinematicEventType::PlayMusic:
            if (!event.completed && m_audioManager && !event.soundId.empty()) {
                m_audioManager->playMusic(event.soundId, event.volume);
            }
            event.completed = true;
            break;

        case CinematicEventType::StopMusic:
            if (!event.completed && m_audioManager) m_audioManager->stopMusic();
            event.completed = true;
            break;

        case CinematicEventType::Letterbox:
            m_letterboxActive = true;
            updateLetterbox(progress, event.letterboxHeight);
            break;

        case CinematicEventType::RemoveLetterbox:
            updateLetterbox(1.f - progress, m_letterboxHeight);
            if (progress >= 1.f) m_letterboxActive = false;
            break;

        case CinematicEventType::SetVariable:
            if (!event.completed && m_eventBus) {
                m_eventBus->publish(CinematicVariableChanged(event.variableName, event.variableValue));
            }
            event.completed = true;
            break;

        case CinematicEventType::Callback:
            if (event.callback && !event.completed) event.callback();
            event.completed = true;
            break;

        case CinematicEventType::Custom:
            if (!event.completed) {
                if (event.callback) event.callback();
                if (m_eventBus && m_activeCinematic) {
                    m_eventBus->publish(CinematicCustomEvent(m_activeCinematic->id, event.id, event.targetId));
                }
            }
            event.completed = true;
            break;

        case CinematicEventType::Dialogue:
            if (m_dialogueManager && !event.completed) {
                m_dialogueManager->startDialogue(event.dialogueId);
            }
            event.completed = true;
            break;

        default:
            break;
    }
}

void CinematicSystem::updateCamera(const ActiveEvent& active, float progress) {
    if (!m_camera || !active.event) return;
    const CinematicEvent& event = *active.event;

    float eased = std::clamp(progress, 0.f, 1.f);
    if (event.easing) {
        eased = event.easing(eased);
    } else if (!event.easingName.empty() && event.easingName != "linear") {
        eased = applyNamedEasing(eased, event.easingName);
    }

    if (event.type == CinematicEventType::MoveCamera) {
        sf::Vector2f startPos = event.hasExplicitStart ? event.startValue : active.startCameraPos;
        sf::Vector2f targetPos = event.relative ? (startPos + event.endValue) : event.endValue;
        m_camera->setPosition(startPos + (targetPos - startPos) * eased);
    } else if (event.type == CinematicEventType::ZoomCamera) {
        float startZ = event.hasExplicitStart ? event.startValue.x : active.startZoom;
        m_camera->setZoom(startZ + (event.endValue.x - startZ) * eased);
    }
}

void CinematicSystem::updateLetterbox(float progress, float height) {
    m_letterboxProgress = std::clamp(progress, 0.f, 1.f);
    m_letterboxHeight = std::max(0.f, height);
}

void CinematicSystem::cleanup() {
    for (auto& active : m_activeEvents) {
        if (active.event && active.event->type == CinematicEventType::ShakeCamera && m_camera) {
            m_camera->setPosition(active.startCameraPos);
        }
    }
}

void CinematicSystem::update(float dt) {
    if (!m_playing || m_paused || !m_activeCinematic) return;

    if (m_skippingOut) {
        m_skipOutElapsed += dt;
        float t = std::clamp(m_skipOutElapsed / m_smoothSkipDuration, 0.f, 1.f);
        float eased = easeOutCubic(t);

        if (m_restoreCameraOnSkip && m_camera && m_cameraLocked) {
            m_camera->setPosition(m_skipStartCameraPos + (m_originalCameraPos - m_skipStartCameraPos) * eased);
            m_camera->setZoom(m_skipStartZoom + (m_originalZoom - m_skipStartZoom) * eased);
        }
        m_letterboxProgress = m_skipStartLetterboxProgress * (1.f - eased);
        if (m_letterboxProgress <= 0.001f) m_letterboxActive = false;
        m_fadeAlpha = m_skipStartFadeAlpha * (1.f - eased);
        m_skipOutAlpha = 1.f - eased;

        if (t >= 1.f) {
            stopActive(true, m_restoreCameraOnSkip);
        }
        return;
    }

    float scaledDt = dt * m_playbackSpeed;
    if (m_skipTimer < m_skipDelay) m_skipTimer += dt;
    m_currentTime += scaledDt;

    for (auto it = m_activeEvents.begin(); it != m_activeEvents.end();) {
        it->elapsed += scaledDt;
        processEvent(*it, scaledDt);

        if (it->elapsed >= it->event->duration) {
            it->event->completed = true;
            if (m_activeCinematic && m_activeCinematic->onEventComplete) {
                m_activeCinematic->onEventComplete(*it->event);
            }
            it = m_activeEvents.erase(it);
        } else {
            ++it;
        }
    }

    while (m_activeCinematic &&
           m_currentEventIndex < m_activeCinematic->events.size() &&
           m_activeCinematic->events[m_currentEventIndex].startTime <= m_currentTime) {
        auto& event = m_activeCinematic->events[m_currentEventIndex];
        event.started = true;
        event.completed = false;

        ActiveEvent active;
        active.event = &event;
        active.elapsed = 0.f;
        if (m_camera) {
            active.startCameraPos = m_camera->getPosition();
            active.startZoom = m_camera->getZoom();
        }
        if (event.type == CinematicEventType::ShowImage && m_resourceManager && m_resourceManager->hasTexture(event.textureId)) {
            active.image = std::make_unique<sf::Sprite>(m_resourceManager->getTexture(event.textureId));
            auto sz = m_resourceManager->getTexture(event.textureId).getSize();
            active.image->setOrigin({sz.x * 0.5f, sz.y * 0.5f});
            active.image->setScale(event.imageScale);
        }

        if (m_activeCinematic->onEventStart) m_activeCinematic->onEventStart(event);
        processEvent(active, scaledDt);

        if (event.duration > 0.f) {
            m_activeEvents.push_back(std::move(active));
        } else if (m_activeCinematic->onEventComplete) {
            m_activeCinematic->onEventComplete(event);
        }

        m_currentEventIndex++;
    }

    if (m_activeCinematic && m_currentEventIndex >= m_activeCinematic->events.size() && m_activeEvents.empty()) {
        if (m_activeCinematic->loop) {
            m_currentTime = 0.f;
            m_currentEventIndex = 0;
            m_activeEvents.clear();
            for (auto& ev : m_activeCinematic->events) {
                ev.started = false;
                ev.completed = false;
            }
        } else {
            stop();
            return;
        }
    }

    if (m_activeCinematic && m_activeCinematic->onProgress) m_activeCinematic->onProgress(getProgress());
    if (m_onProgress) m_onProgress(getProgress());
    if (m_dialogueManager && m_dialogueManager->isActive()) m_dialogueManager->update(scaledDt);
}

void CinematicSystem::render(sf::RenderWindow& window) {
    if (!m_playing) return;

    sf::Vector2u winSize = window.getSize();
    if (winSize.x == 0 || winSize.y == 0) return;

    sf::View savedView = window.getView();
    sf::View screenView(sf::FloatRect({0.f, 0.f}, {static_cast<float>(winSize.x), static_cast<float>(winSize.y)}));
    window.setView(screenView);

    if (m_fadeAlpha > 0.001f) {
        m_fadeOverlay.setSize({static_cast<float>(winSize.x), static_cast<float>(winSize.y)});
        sf::Color fc = m_fadeColor;
        fc.a = static_cast<uint8_t>(std::clamp(m_fadeAlpha, 0.f, 1.f) * 255.f);
        m_fadeOverlay.setFillColor(fc);
        window.draw(m_fadeOverlay);
    }

    for (auto& active : m_activeEvents) {
        if (active.event->type == CinematicEventType::ShowImage && active.image && active.visible) {
            active.image->setPosition({winSize.x * 0.5f + active.event->imagePosition.x,
                                       winSize.y * 0.5f + active.event->imagePosition.y});
            sf::Color imgColor = active.image->getColor();
            imgColor.a = static_cast<uint8_t>(std::clamp(m_skipOutAlpha, 0.f, 1.f) * 255.f);
            active.image->setColor(imgColor);
            window.draw(*active.image);
        }
    }

    if (m_letterboxActive && m_letterboxProgress > 0.001f) {
        float h = std::min(m_letterboxHeight * m_letterboxProgress, static_cast<float>(winSize.y) * 0.5f);
        m_topLetterbox.setSize({static_cast<float>(winSize.x), h});
        m_topLetterbox.setPosition({0.f, 0.f});
        m_bottomLetterbox.setSize({static_cast<float>(winSize.x), h});
        m_bottomLetterbox.setPosition({0.f, static_cast<float>(winSize.y) - h});
        window.draw(m_topLetterbox);
        window.draw(m_bottomLetterbox);
    }

    for (auto& active : m_activeEvents) {
        if ((active.event->type == CinematicEventType::ShowText ||
             active.event->type == CinematicEventType::Subtitle) &&
            active.event->duration > 0.f) {
            const std::string& txt = (active.event->type == CinematicEventType::Subtitle && !active.event->subtitleText.empty())
                ? active.event->subtitleText
                : active.event->textContent;
            m_subtitleText.setString(sf::String::fromUtf8(txt.begin(), txt.end()));
            m_subtitleText.setCharacterSize(active.event->textSize);
            sf::FloatRect tb = m_subtitleText.getLocalBounds();
            m_subtitleText.setOrigin({tb.position.x + tb.size.x * 0.5f, tb.position.y + tb.size.y * 0.5f});

            if (active.event->type == CinematicEventType::Subtitle) {
                m_subtitleText.setPosition({winSize.x * 0.5f, static_cast<float>(winSize.y) - 70.f});
            } else {
                m_subtitleText.setPosition({winSize.x * 0.5f + active.event->textPosition.x,
                                            winSize.y * 0.5f + active.event->textPosition.y});
            }

            float alpha = 1.f;
            float fadeDur = std::min(0.4f, active.event->duration * 0.25f);
            if (fadeDur > 0.f) {
                if (active.elapsed < fadeDur) alpha = active.elapsed / fadeDur;
                else if (active.elapsed > active.event->duration - fadeDur) alpha = (active.event->duration - active.elapsed) / fadeDur;
            }
            alpha *= m_skipOutAlpha;
            sf::Color color = active.event->textColor;
            color.a = static_cast<uint8_t>(std::clamp(alpha, 0.f, 1.f) * 255.f);
            m_subtitleText.setFillColor(color);
            window.draw(m_subtitleText);
        }
    }

    if (m_showProgressBar && m_activeCinematic && m_activeCinematic->totalDuration > 0.f) {
        float prog = getProgress();
        sf::RectangleShape barBg({static_cast<float>(winSize.x), 4.f});
        barBg.setPosition({0.f, static_cast<float>(winSize.y) - 4.f});
        barBg.setFillColor(sf::Color(255, 255, 255, static_cast<uint8_t>(45.f * m_skipOutAlpha)));
        sf::RectangleShape barFg({static_cast<float>(winSize.x) * prog, 4.f});
        barFg.setPosition({0.f, static_cast<float>(winSize.y) - 4.f});
        barFg.setFillColor(sf::Color(90, 220, 255, static_cast<uint8_t>(220.f * m_skipOutAlpha)));
        window.draw(barBg);
        window.draw(barFg);
    }

    if (!m_skippingOut && m_activeCinematic && m_activeCinematic->skippable && m_skipTimer >= m_skipDelay && m_hasCustomSkipText) {
        m_skipText.setPosition({static_cast<float>(winSize.x) * 0.5f, static_cast<float>(winSize.y) - 36.f});
        window.draw(m_skipText);
    }

    window.setView(savedView);
}

void CinematicSystem::calculateTotalDuration(Cinematic& cinematic) {
    float maxEnd = 0.f;
    for (auto& event : cinematic.events) {
        event.endTime = event.startTime + event.duration;
        if (event.endTime > maxEnd) maxEnd = event.endTime;
    }
    cinematic.totalDuration = maxEnd;
}

void CinematicSystem::sortEventsByTime(Cinematic& cinematic) {
    std::sort(cinematic.events.begin(), cinematic.events.end(),
        [](const CinematicEvent& a, const CinematicEvent& b) {
            if (a.startTime != b.startTime) return a.startTime < b.startTime;
            return a.duration < b.duration;
        });
}

void CinematicSystem::setSkipText(const std::string& text, const sf::Font& font, unsigned int size) {
    m_skipText.setFont(font);
    m_skipText.setString(sf::String::fromUtf8(text.begin(), text.end()));
    m_skipText.setCharacterSize(size);
    sf::FloatRect bounds = m_skipText.getLocalBounds();
    m_skipText.setOrigin({bounds.position.x + bounds.size.x * 0.5f, bounds.position.y + bounds.size.y * 0.5f});
    m_hasCustomSkipText = !text.empty();
}

void CinematicSystem::setSubtitleStyle(const sf::Font& font, unsigned int size, const sf::Color& color) {
    m_subtitleText.setFont(font);
    m_subtitleText.setCharacterSize(size);
    m_subtitleText.setFillColor(color);
    m_subtitleText.setOrigin({0.f, 0.f});
}

CinematicEvent CinematicSystem::createWait(float duration) {
    CinematicEvent e; e.type = CinematicEventType::Wait; e.duration = duration; return e;
}
CinematicEvent CinematicSystem::createMoveCamera(const sf::Vector2f& target, float duration, std::function<float(float)> easing) {
    CinematicEvent e; e.type = CinematicEventType::MoveCamera; e.endValue = target; e.duration = duration; e.easing = easing ? easing : easeOutQuad; return e;
}
CinematicEvent CinematicSystem::createZoomCamera(float targetZoom, float duration, std::function<float(float)> easing) {
    CinematicEvent e; e.type = CinematicEventType::ZoomCamera; e.endValue = {targetZoom, 0.f}; e.duration = duration; e.easing = easing ? easing : easeOutQuad; return e;
}
CinematicEvent CinematicSystem::createShakeCamera(float intensity, float duration) {
    CinematicEvent e; e.type = CinematicEventType::ShakeCamera; e.endValue = {intensity, 0.f}; e.duration = duration; return e;
}
CinematicEvent CinematicSystem::createFadeIn(float duration) {
    CinematicEvent e; e.type = CinematicEventType::FadeIn; e.duration = duration; return e;
}
CinematicEvent CinematicSystem::createFadeOut(float duration) {
    CinematicEvent e; e.type = CinematicEventType::FadeOut; e.duration = duration; return e;
}
CinematicEvent CinematicSystem::createPlaySound(const std::string& soundId, float volume) {
    CinematicEvent e; e.type = CinematicEventType::PlaySound; e.soundId = soundId; e.volume = volume; return e;
}
CinematicEvent CinematicSystem::createPlayMusic(const std::string& musicId, float volume, bool loop) {
    CinematicEvent e; e.type = CinematicEventType::PlayMusic; e.soundId = musicId; e.volume = volume; e.loop = loop; return e;
}
CinematicEvent CinematicSystem::createStopMusic(float fadeTime) {
    CinematicEvent e; e.type = CinematicEventType::StopMusic; e.fadeTime = fadeTime; return e;
}
CinematicEvent CinematicSystem::createShowText(const std::string& text, float duration, const sf::Vector2f& position, unsigned int size) {
    CinematicEvent e; e.type = CinematicEventType::ShowText; e.textContent = text; e.duration = duration; e.textPosition = position; e.textSize = size; return e;
}
CinematicEvent CinematicSystem::createHideText(const std::string& textId) {
    CinematicEvent e; e.type = CinematicEventType::HideText; e.id = textId; return e;
}
CinematicEvent CinematicSystem::createShowImage(const std::string& imageId, const std::string& textureId, const sf::Vector2f& position, float duration) {
    CinematicEvent e; e.type = CinematicEventType::ShowImage; e.id = imageId; e.imageId = imageId; e.textureId = textureId; e.imagePosition = position; e.duration = duration; return e;
}
CinematicEvent CinematicSystem::createHideImage(const std::string& imageId) {
    CinematicEvent e; e.type = CinematicEventType::HideImage; e.imageId = imageId; return e;
}
CinematicEvent CinematicSystem::createSubtitle(const std::string& text, float duration, const sf::Vector2f& position, unsigned int size) {
    CinematicEvent e; e.type = CinematicEventType::Subtitle; e.subtitleText = text; e.textContent = text; e.duration = duration; e.subtitleDuration = duration; e.textPosition = position; e.textSize = size; return e;
}
CinematicEvent CinematicSystem::createLetterbox(float height, float duration) {
    CinematicEvent e; e.type = CinematicEventType::Letterbox; e.letterboxHeight = height; e.duration = duration; return e;
}
CinematicEvent CinematicSystem::createRemoveLetterbox(float duration) {
    CinematicEvent e; e.type = CinematicEventType::RemoveLetterbox; e.duration = duration; return e;
}
CinematicEvent CinematicSystem::createCallback(std::function<void()> callback) {
    CinematicEvent e; e.type = CinematicEventType::Callback; e.callback = std::move(callback); return e;
}
CinematicEvent CinematicSystem::createDialogue(const std::string& dialogueId) {
    CinematicEvent e; e.type = CinematicEventType::Dialogue; e.dialogueId = dialogueId; return e;
}
CinematicEvent CinematicSystem::createSetVariable(const std::string& name, int value) {
    CinematicEvent e; e.type = CinematicEventType::SetVariable; e.variableName = name; e.variableValue = value; return e;
}
CinematicEvent CinematicSystem::createSpawnEntity(const std::string& tag, const std::string& entityType, const sf::Vector2f& position) {
    CinematicEvent e; e.type = CinematicEventType::SpawnEntity; e.entityTag = tag; e.entityType = entityType; e.spawnPosition = position; return e;
}
CinematicEvent CinematicSystem::createMoveEntity(const std::string& tag, const sf::Vector2f& target, float duration, bool relative, std::function<float(float)> easing) {
    CinematicEvent e; e.type = CinematicEventType::MoveEntity; e.entityTag = tag; e.endValue = target; e.duration = duration; e.relative = relative; e.easing = easing ? easing : easeOutQuad; return e;
}
CinematicEvent CinematicSystem::createAnimateEntity(const std::string& tag, const std::string& animationName, bool loop) {
    CinematicEvent e; e.type = CinematicEventType::AnimateEntity; e.entityTag = tag; e.animationName = animationName; e.loop = loop; return e;
}
CinematicEvent CinematicSystem::createStartEffect(ScreenEffectType type, float duration, float intensity) {
    CinematicEvent e; e.type = CinematicEventType::StartEffect; e.effectType = type; e.duration = duration; e.effectIntensity = intensity; return e;
}
CinematicEvent CinematicSystem::createStopEffect(ScreenEffectType type) {
    CinematicEvent e; e.type = CinematicEventType::StopEffect; e.effectType = type; return e;
}
CinematicEvent CinematicSystem::createCustom(const std::string& eventId, const std::string& targetId, std::function<void()> callback) {
    CinematicEvent e; e.type = CinematicEventType::Custom; e.id = eventId; e.targetId = targetId; e.callback = std::move(callback); return e;
}

} // namespace Effects
} // namespace win