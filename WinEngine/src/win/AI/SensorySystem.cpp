// win/AI/SensorySystem.cpp
#include <win/AI/SensorySystem.hpp>
#include <win/Graphics/MapLoader.hpp>
#include <win/Physics/CollisionSystem.hpp>
#include <cmath>
#include <algorithm>
#include <fstream>

namespace win {
namespace AI {

// =========================================================
// Stimulus Serialization
// =========================================================

nlohmann::json Stimulus::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["sourceId"] = sourceId;
    j["type"] = static_cast<int>(type);
    j["position"] = {{"x", position.x}, {"y", position.y}};
    j["intensity"] = intensity;
    j["radius"] = radius;
    j["lifetime"] = lifetime;
    j["age"] = age;
    j["active"] = active;
    j["tags"] = tags;
    j["properties"] = properties;
    return j;
}

Stimulus Stimulus::fromJson(const nlohmann::json& j) {
    Stimulus s;
    s.id = j.value("id", "");
    s.sourceId = j.value("sourceId", "");
    s.type = static_cast<SenseType>(j.value("type", 0));
    if (j.contains("position")) {
        s.position.x = j["position"].value("x", 0.f);
        s.position.y = j["position"].value("y", 0.f);
    }
    s.intensity = j.value("intensity", 1.f);
    s.radius = j.value("radius", 100.f);
    s.lifetime = j.value("lifetime", 1.f);
    s.age = j.value("age", 0.f);
    s.active = j.value("active", true);
    if (j.contains("tags")) s.tags = j["tags"].get<std::vector<std::string>>();
    if (j.contains("properties")) {
        for (auto& [key, val] : j["properties"].items()) {
            s.properties[key] = val.get<float>();
        }
    }
    return s;
}

// =========================================================
// Perception Serialization
// =========================================================

std::string Perception::toString() const {
    std::string levelStr;
    switch (level) {
        case PerceptionLevel::None: levelStr = "None"; break;
        case PerceptionLevel::Faint: levelStr = "Faint"; break;
        case PerceptionLevel::Low: levelStr = "Low"; break;
        case PerceptionLevel::Medium: levelStr = "Medium"; break;
        case PerceptionLevel::High: levelStr = "High"; break;
        case PerceptionLevel::Full: levelStr = "Full"; break;
        default: levelStr = "Unknown"; break;
    }
    return "Perception{id=" + stimulusId + ", type=" + std::to_string(static_cast<int>(type)) +
           ", intensity=" + std::to_string(intensity) + ", level=" + levelStr + "}";
}

nlohmann::json Perception::toJson() const {
    nlohmann::json j;
    j["stimulusId"] = stimulusId;
    j["sourceId"] = sourceId;
    j["type"] = static_cast<int>(type);
    j["position"] = {{"x", position.x}, {"y", position.y}};
    j["intensity"] = intensity;
    j["confidence"] = confidence;
    j["level"] = static_cast<int>(level);
    j["timestamp"] = timestamp;
    j["memoryDuration"] = memoryDuration;
    j["memoryAge"] = memoryAge;
    j["isImportant"] = isImportant;
    j["tags"] = tags;
    j["properties"] = properties;
    return j;
}

void Perception::fromJson(const nlohmann::json& j) {
    stimulusId = j.value("stimulusId", "");
    sourceId = j.value("sourceId", "");
    type = static_cast<SenseType>(j.value("type", 0));
    if (j.contains("position")) {
        position.x = j["position"].value("x", 0.f);
        position.y = j["position"].value("y", 0.f);
    }
    intensity = j.value("intensity", 0.f);
    confidence = j.value("confidence", 1.f);
    level = static_cast<PerceptionLevel>(j.value("level", 0));
    timestamp = j.value("timestamp", 0.f);
    memoryDuration = j.value("memoryDuration", 5.f);
    memoryAge = j.value("memoryAge", 0.f);
    isImportant = j.value("isImportant", false);
    if (j.contains("tags")) tags = j["tags"].get<std::vector<std::string>>();
    if (j.contains("properties")) {
        for (auto& [key, val] : j["properties"].items()) {
            properties[key] = val.get<float>();
        }
    }
}

// =========================================================
// SenseConfig Serialization
// =========================================================

nlohmann::json SenseConfig::toJson() const {
    nlohmann::json j;
    j["enabled"] = enabled;
    j["dualDirection"] = dualDirection;
    j["shape"] = static_cast<int>(shape);
    j["range"] = range;
    j["shapeWidth"] = shapeWidth;
    j["angle"] = angle;
    j["intensityThreshold"] = intensityThreshold;
    j["updateRate"] = updateRate;
    j["memoryDuration"] = memoryDuration;
    j["useLineOfSight"] = useLineOfSight;
    j["occlusionPenalty"] = occlusionPenalty;
    j["distanceFalloff"] = distanceFalloff;
    j["acceptedTags"] = acceptedTags;
    j["ignoredTags"] = ignoredTags;
    return j;
}

void SenseConfig::fromJson(const nlohmann::json& j) {
    enabled = j.value("enabled", true);
    dualDirection = j.value("dualDirection", false);
    shape = static_cast<SenseShape>(j.value("shape", static_cast<int>(SenseShape::Cone)));
    range = j.value("range", 100.f);
    shapeWidth = j.value("shapeWidth", 140.f);
    angle = j.value("angle", 360.f);
    intensityThreshold = j.value("intensityThreshold", 0.1f);
    updateRate = j.value("updateRate", 0.1f);
    memoryDuration = j.value("memoryDuration", 5.f);
    useLineOfSight = j.value("useLineOfSight", true);
    occlusionPenalty = j.value("occlusionPenalty", 0.5f);
    distanceFalloff = j.value("distanceFalloff", 1.f);
    if (j.contains("acceptedTags")) acceptedTags = j["acceptedTags"].get<std::vector<std::string>>();
    if (j.contains("ignoredTags")) ignoredTags = j["ignoredTags"].get<std::vector<std::string>>();
}

// =========================================================
// SensorySystemConfig Serialization
// =========================================================

nlohmann::json SensorySystemConfig::toJson() const {
    nlohmann::json j;
    j["globalUpdateRate"] = globalUpdateRate;
    j["globalTimeScale"] = globalTimeScale;
    j["autoUpdate"] = autoUpdate;
    j["useParallelProcessing"] = useParallelProcessing;
    j["maxStimuli"] = maxStimuli;
    j["enableMemoryCompression"] = enableMemoryCompression;
    j["debugMode"] = debugMode;
    return j;
}

void SensorySystemConfig::fromJson(const nlohmann::json& j) {
    globalUpdateRate = j.value("globalUpdateRate", 0.1f);
    globalTimeScale = j.value("globalTimeScale", 1.f);
    autoUpdate = j.value("autoUpdate", true);
    useParallelProcessing = j.value("useParallelProcessing", false);
    maxStimuli = j.value("maxStimuli", 1000);
    enableMemoryCompression = j.value("enableMemoryCompression", true);
    debugMode = j.value("debugMode", false);
}

// =========================================================
// SensoryAgent Implementation
// =========================================================

SensoryAgent::SensoryAgent(const std::string& id) : m_id(id), m_entityId(id) {
    // Configurations par d�faut
    SenseConfig visionConfig;
    visionConfig.shape = SenseShape::Cone;
    visionConfig.range = 200.f;
    visionConfig.shapeWidth = 140.f;
    visionConfig.angle = 90.f;
    visionConfig.useLineOfSight = true;
    visionConfig.occlusionPenalty = 0.f;
    m_senseConfigs[SenseType::Vision] = visionConfig;

    SenseConfig hearingConfig;
    hearingConfig.shape = SenseShape::Circle;
    hearingConfig.range = 300.f;
    hearingConfig.angle = 360.f;
    hearingConfig.useLineOfSight = false;
    hearingConfig.occlusionPenalty = 0.35f;
    m_senseConfigs[SenseType::Hearing] = hearingConfig;

    SenseConfig smellConfig;
    smellConfig.shape = SenseShape::Circle;
    smellConfig.range = 150.f;
    smellConfig.angle = 360.f;
    smellConfig.useLineOfSight = false;
    m_senseConfigs[SenseType::Smell] = smellConfig;

    SenseConfig touchConfig;
    touchConfig.shape = SenseShape::Circle;
    touchConfig.range = 20.f;
    touchConfig.angle = 360.f;
    touchConfig.useLineOfSight = true;
    touchConfig.occlusionPenalty = 0.f;
    m_senseConfigs[SenseType::Touch] = touchConfig;

    SenseConfig painConfig;
    painConfig.range = 0.f;
    m_senseConfigs[SenseType::Pain] = painConfig;

    WIN_LOG_INFO("SensoryAgent created: " + id);
}

SensoryAgent::SensoryAgent(const std::string& id, const std::string& entityId)
    : m_id(id), m_entityId(entityId) {
    // Configurations par d�faut
    SenseConfig visionConfig;
    visionConfig.shape = SenseShape::Cone;
    visionConfig.range = 200.f;
    visionConfig.shapeWidth = 140.f;
    visionConfig.angle = 90.f;
    visionConfig.useLineOfSight = true;
    visionConfig.occlusionPenalty = 0.f;
    m_senseConfigs[SenseType::Vision] = visionConfig;

    SenseConfig hearingConfig;
    hearingConfig.shape = SenseShape::Circle;
    hearingConfig.range = 300.f;
    hearingConfig.angle = 360.f;
    hearingConfig.useLineOfSight = false;
    hearingConfig.occlusionPenalty = 0.35f;
    m_senseConfigs[SenseType::Hearing] = hearingConfig;

    SenseConfig smellConfig;
    smellConfig.shape = SenseShape::Circle;
    smellConfig.range = 150.f;
    smellConfig.angle = 360.f;
    smellConfig.useLineOfSight = false;
    m_senseConfigs[SenseType::Smell] = smellConfig;

    SenseConfig touchConfig;
    touchConfig.shape = SenseShape::Circle;
    touchConfig.range = 20.f;
    touchConfig.angle = 360.f;
    touchConfig.useLineOfSight = true;
    touchConfig.occlusionPenalty = 0.f;
    m_senseConfigs[SenseType::Touch] = touchConfig;

    SenseConfig painConfig;
    painConfig.range = 0.f;
    m_senseConfigs[SenseType::Pain] = painConfig;

    WIN_LOG_INFO("SensoryAgent created: " + id + " (entity: " + entityId + ")");
}

void SensoryAgent::setPosition(const sf::Vector2f& pos) {
    std::unique_lock lock(m_mutex);
    m_position = pos;
}

void SensoryAgent::setRotation(float rot) {
    std::unique_lock lock(m_mutex);
    m_rotation = rot;
}

sf::Vector2f SensoryAgent::getPosition() const {
    std::shared_lock lock(m_mutex);
    return m_position;
}

float SensoryAgent::getRotation() const {
    std::shared_lock lock(m_mutex);
    return m_rotation;
}

static float normalizeAngleDeg(float a) {
    a = std::fmod(a + 180.f, 360.f);
    if (a < 0.f) a += 360.f;
    return a - 180.f;
}

void SensoryAgent::rotateToward(float targetAngleDeg, float maxDeltaDeg, TurnMode mode) {
    std::unique_lock lock(m_mutex);
    float diff = normalizeAngleDeg(targetAngleDeg - m_rotation);
    if (std::abs(diff) <= maxDeltaDeg || mode == TurnMode::Direct) {
        m_rotation = targetAngleDeg;
        return;
    }
    if (std::abs(diff) > 150.f) {
        if (mode == TurnMode::ViaBottom) {
            if (targetAngleDeg > 90.f || targetAngleDeg < -90.f)
                m_rotation = normalizeAngleDeg(m_rotation + maxDeltaDeg);
            else
                m_rotation = normalizeAngleDeg(m_rotation - maxDeltaDeg);
        } else {
            if (targetAngleDeg > 90.f || targetAngleDeg < -90.f)
                m_rotation = normalizeAngleDeg(m_rotation - maxDeltaDeg);
            else
                m_rotation = normalizeAngleDeg(m_rotation + maxDeltaDeg);
        }
        return;
    }
    m_rotation = normalizeAngleDeg(m_rotation + (diff > 0.f ? maxDeltaDeg : -maxDeltaDeg));
}

void SensoryAgent::setSenseConfig(SenseType type, const SenseConfig& config) {
    std::unique_lock lock(m_mutex);
    m_senseConfigs[type] = config;
}

SenseConfig& SensoryAgent::getSenseConfig(SenseType type) {
    std::unique_lock lock(m_mutex);
    return m_senseConfigs[type];
}

bool SensoryAgent::isSenseEnabled(SenseType type) const {
    std::shared_lock lock(m_mutex);
    auto it = m_senseConfigs.find(type);
    return it != m_senseConfigs.end() && it->second.enabled;
}

void SensoryAgent::setAllSensesEnabled(bool enabled) {
    std::unique_lock lock(m_mutex);
    for (auto& [type, config] : m_senseConfigs) {
        config.enabled = enabled;
    }
}

void SensoryAgent::setObstacleRecognition(SenseType type, bool enabled, float occlusionPenalty) {
    std::unique_lock lock(m_mutex);
    auto& cfg = m_senseConfigs[type];
    cfg.useLineOfSight = enabled;
    cfg.occlusionPenalty = std::clamp(occlusionPenalty, 0.f, 1.f);
}

bool SensoryAgent::isObstacleRecognitionEnabled(SenseType type) const {
    std::shared_lock lock(m_mutex);
    auto it = m_senseConfigs.find(type);
    return it != m_senseConfigs.end() && it->second.useLineOfSight;
}

void SensoryAgent::setInternalState(const std::string& name, float value) {
    std::function<void(const std::string&, float)> callback;
    float newValue;
    bool changed;
    {
        std::unique_lock lock(m_mutex);
        float oldValue = m_internalStates[name];
        newValue = std::clamp(value, 0.f, 1.f);
        m_internalStates[name] = newValue;
        changed = oldValue != newValue;
        callback = m_onStateChange;
    }
    if (changed && callback) callback(name, newValue);
}

float SensoryAgent::getInternalState(const std::string& name, float defaultValue) const {
    std::shared_lock lock(m_mutex);
    auto it = m_internalStates.find(name);
    return it != m_internalStates.end() ? it->second : defaultValue;
}

void SensoryAgent::modifyInternalState(const std::string& name, float delta) {
    setInternalState(name, getInternalState(name) + delta);
}

void SensoryAgent::updateInternalStates(float dt) {
    std::vector<std::pair<std::string, float>> changedStates;
    std::function<void(const std::string&, float)> callback;
    {
        std::unique_lock lock(m_mutex);
        for (auto& [name, value] : m_internalStates) {
            if (name != "hunger" && name != "thirst" && name != "fatigue") continue;
            float newValue = std::max(0.f, value - dt * 0.05f);
            if (value != newValue) {
                value = newValue;
                changedStates.emplace_back(name, newValue);
            }
        }
        callback = m_onStateChange;
    }
    if (callback) for (const auto& [name, value] : changedStates) callback(name, value);
}

void SensoryAgent::addPerception(const Perception& p) {
    std::function<void(const Perception&)> callback;
    {
        std::unique_lock lock(m_mutex);
        bool existed = (m_perceptionMap.find(p.stimulusId) != m_perceptionMap.end());
        m_perceptionMap[p.stimulusId] = p;
        if (existed) {
            for (auto& existing : m_perceptions) {
                if (existing.stimulusId == p.stimulusId) {
                    existing = p;
                    break;
                }
            }
        } else {
            m_perceptions.push_back(p);
        }
        callback = m_onPerception;
    }
    if (callback) callback(p);
    WIN_LOG_DEBUG("Agent " + m_id + " perceived: " + p.toString());
}

void SensoryAgent::forget(const std::string& stimulusId) {
    std::unique_lock lock(m_mutex);
    m_perceptionMap.erase(stimulusId);
    m_perceptions.erase(std::remove_if(m_perceptions.begin(), m_perceptions.end(),
        [&stimulusId](const Perception& p) { return p.stimulusId == stimulusId; }),
        m_perceptions.end());
}

void SensoryAgent::clearPerceptions() {
    std::unique_lock lock(m_mutex);
    m_perceptions.clear();
    m_perceptionMap.clear();
}

void SensoryAgent::setMaxLastKnownPoints(size_t maxPoints) {
    std::unique_lock lock(m_mutex);
    m_maxLastKnownPoints = std::max<size_t>(1, maxPoints);
    while (m_lastKnownPoints.size() > m_maxLastKnownPoints) {
        m_lastKnownPoints.erase(m_lastKnownPoints.begin());
    }
}

size_t SensoryAgent::getMaxLastKnownPoints() const {
    std::shared_lock lock(m_mutex);
    return m_maxLastKnownPoints;
}

void SensoryAgent::recordLastKnown(const sf::Vector2f& pos, SenseType type, float duration) {
    std::unique_lock lock(m_mutex);
    if (!m_lastKnownPoints.empty()) {
        sf::Vector2f d = m_lastKnownPoints.back().position - pos;
        if (d.x * d.x + d.y * d.y < 35.f * 35.f && m_lastKnownPoints.back().type == type) {
            m_lastKnownPoints.back().position = pos;
            m_lastKnownPoints.back().life = duration;
            return;
        }
    }
    m_lastKnownPoints.push_back({pos, type, duration});
    while (m_lastKnownPoints.size() > m_maxLastKnownPoints) {
        m_lastKnownPoints.erase(m_lastKnownPoints.begin());
    }
}

std::vector<LastKnownPoint> SensoryAgent::getLastKnownHistory() const {
    std::shared_lock lock(m_mutex);
    return m_lastKnownPoints;
}

std::optional<LastKnownPoint> SensoryAgent::getLatestLastKnown(SenseType type) const {
    std::shared_lock lock(m_mutex);
    for (auto it = m_lastKnownPoints.rbegin(); it != m_lastKnownPoints.rend(); ++it) {
        if (it->type == type) return *it;
    }
    return std::nullopt;
}

void SensoryAgent::clearLastKnown() {
    std::unique_lock lock(m_mutex);
    m_lastKnownPoints.clear();
}

void SensoryAgent::updateMemory(float dt) {
    std::unique_lock lock(m_mutex);
    for (auto it = m_perceptions.begin(); it != m_perceptions.end();) {
        it->memoryAge += dt;
        if (it->isForgotten()) {
            m_perceptionMap.erase(it->stimulusId);
            it = m_perceptions.erase(it);
        } else {
            ++it;
        }
    }
    for (auto it = m_lastKnownPoints.begin(); it != m_lastKnownPoints.end();) {
        it->life -= dt;
        if (it->life <= 0.f) it = m_lastKnownPoints.erase(it);
        else ++it;
    }
}

const std::vector<Perception>& SensoryAgent::getPerceptions() const {
    std::shared_lock lock(m_mutex);
    return m_perceptions;
}

const Perception* SensoryAgent::getPerception(const std::string& stimulusId) const {
    std::shared_lock lock(m_mutex);
    auto it = m_perceptionMap.find(stimulusId);
    return it != m_perceptionMap.end() ? &it->second : nullptr;
}

std::vector<Perception> SensoryAgent::getPerceptionsByType(SenseType type) const {
    std::shared_lock lock(m_mutex);
    std::vector<Perception> result;
    for (const auto& p : m_perceptions) {
        if (p.type == type) result.push_back(p);
    }
    return result;
}

std::vector<Perception> SensoryAgent::getPerceptionsByTag(const std::string& tag) const {
    std::shared_lock lock(m_mutex);
    std::vector<Perception> result;
    for (const auto& p : m_perceptions) {
        if (std::find(p.tags.begin(), p.tags.end(), tag) != p.tags.end()) {
            result.push_back(p);
        }
    }
    return result;
}

std::vector<Perception> SensoryAgent::getRecentPerceptions(float seconds) const {
    std::shared_lock lock(m_mutex);
    float now = std::chrono::duration<float>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    float cutoff = now - seconds;
    std::vector<Perception> result;
    for (const auto& p : m_perceptions) {
        if (p.timestamp >= cutoff) result.push_back(p);
    }
    return result;
}

Perception* SensoryAgent::getStrongestPerception(SenseType type) {
    std::unique_lock lock(m_mutex);
    Perception* best = nullptr;
    for (auto& p : m_perceptions) {
        if (p.type == type && (!best || p.intensity > best->intensity)) {
            best = &p;
        }
    }
    return best;
}

const Perception* SensoryAgent::getStrongestPerception(SenseType type) const {
    std::shared_lock lock(m_mutex);
    const Perception* best = nullptr;
    for (const auto& p : m_perceptions) {
        if (p.type == type && (!best || p.intensity > best->intensity)) {
            best = &p;
        }
    }
    return best;
}

nlohmann::json SensoryAgent::toJson() const {
    std::shared_lock lock(m_mutex);
    nlohmann::json j;
    j["id"] = m_id;
    j["entityId"] = m_entityId;
    j["position"] = {{"x", m_position.x}, {"y", m_position.y}};
    j["rotation"] = m_rotation;
    j["active"] = m_active;
    j["internalStates"] = m_internalStates;

    for (const auto& [type, config] : m_senseConfigs) {
        j["senseConfigs"][std::to_string(static_cast<int>(type))] = config.toJson();
    }

    for (const auto& p : m_perceptions) {
        j["perceptions"].push_back(p.toJson());
    }

    return j;
}

bool SensoryAgent::fromJson(const nlohmann::json& j) {
    SensoryAgent parsed("", "");
    try {
        parsed.m_id = j.value("id", "");
        parsed.m_entityId = j.value("entityId", "");
        if (j.contains("position")) {
            parsed.m_position.x = j["position"].value("x", 0.f);
            parsed.m_position.y = j["position"].value("y", 0.f);
        }
        parsed.m_rotation = j.value("rotation", 0.f);
        parsed.m_active = j.value("active", true);

        if (j.contains("internalStates")) {
            for (auto& [key, val] : j["internalStates"].items()) {
                parsed.m_internalStates[key] = val.get<float>();
            }
        }

        if (j.contains("senseConfigs")) {
            for (auto& [key, val] : j["senseConfigs"].items()) {
                SenseType type = static_cast<SenseType>(std::stoi(key));
                parsed.m_senseConfigs[type].fromJson(val);
            }
        }

        if (j.contains("perceptions")) {
            for (const auto& pj : j["perceptions"]) {
                Perception p;
                p.fromJson(pj);
                parsed.m_perceptions.push_back(p);
                parsed.m_perceptionMap[p.stimulusId] = p;
            }
        }
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to deserialize SensoryAgent: " + std::string(e.what()));
        return false;
    }

    std::unique_lock lock(m_mutex);
    m_id = std::move(parsed.m_id);
    m_entityId = std::move(parsed.m_entityId);
    m_position = parsed.m_position;
    m_rotation = parsed.m_rotation;
    m_active = parsed.m_active;
    m_senseConfigs = std::move(parsed.m_senseConfigs);
    m_perceptions = std::move(parsed.m_perceptions);
    m_perceptionMap = std::move(parsed.m_perceptionMap);
    m_internalStates = std::move(parsed.m_internalStates);
    return true;
}

// =========================================================
// SensorySystem Implementation
// =========================================================

SensorySystem::SensorySystem() {
    WIN_LOG_INFO("SensorySystem initialized");
}

SensorySystem::~SensorySystem() {
    reset();
}

void SensorySystem::setEntityManager(EntityManager& em) {
    std::unique_lock lock(m_mutex);
    m_entityManager = &em;
}

void SensorySystem::setEventBus(EventBus& bus) {
    m_eventBus = &bus;
}

void SensorySystem::setTimerManager(TimerManager& tm) {
    m_timerManager = &tm;
}

void SensorySystem::setConfig(const SensorySystemConfig& config) {
    m_config = config;
}

SensorySystemConfig& SensorySystem::getConfig() {
    return m_config;
}

std::string SensorySystem::getLosCacheKey(const sf::Vector2f& from, const sf::Vector2f& to) const {
    auto hash = [](float f) -> size_t {
        return std::hash<float>{}(std::round(f * 10.f));
    };
    return std::to_string(hash(from.x)) + "_" + std::to_string(hash(from.y)) +
           "_" + std::to_string(hash(to.x)) + "_" + std::to_string(hash(to.y));
}

bool SensorySystem::hasLineOfSight(const sf::Vector2f& from, const sf::Vector2f& to) {
    std::string key = getLosCacheKey(from, to);
    float now = std::chrono::steady_clock::now().time_since_epoch().count() / 1e9f;

    std::vector<sf::FloatRect> obstaclesCopy;
    std::function<bool(const sf::Vector2f&, const sf::Vector2f&)> lineOfSightCallback;
    {
        std::shared_lock lock(m_mutex);
        auto it = m_losCache.find(key);
        if (it != m_losCache.end() && now - it->second.timestamp < m_losCacheDuration) {
            return it->second.result;
        }
        obstaclesCopy = m_obstacles;
        lineOfSightCallback = m_lineOfSightCallback;
    }

    if (lineOfSightCallback) {
        bool result = lineOfSightCallback(from, to);
        std::unique_lock lock(m_mutex);
        m_losCache[key] = {result, now};
        return result;
    }

    sf::Vector2f dir = to - from;
    float distSq = dir.x * dir.x + dir.y * dir.y;
    if (distSq < 1e-4f) return true;

    auto segmentIntersectsRect = [](const sf::Vector2f& p0, const sf::Vector2f& d, const sf::FloatRect& r) -> bool {
        float tmin = 0.f;
        float tmax = 1.f;
        const float minX = r.position.x, maxX = r.position.x + r.size.x;
        const float minY = r.position.y, maxY = r.position.y + r.size.y;

        if (std::abs(d.x) < 1e-6f) {
            if (p0.x < minX || p0.x > maxX) return false;
        } else {
            float invD = 1.f / d.x;
            float t1 = (minX - p0.x) * invD;
            float t2 = (maxX - p0.x) * invD;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }

        if (std::abs(d.y) < 1e-6f) {
            if (p0.y < minY || p0.y > maxY) return false;
        } else {
            float invD = 1.f / d.y;
            float t1 = (minY - p0.y) * invD;
            float t2 = (maxY - p0.y) * invD;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
        return true;
    };

    for (const auto& obs : obstaclesCopy) {
        if (segmentIntersectsRect(from, dir, obs)) {
            std::unique_lock lock(m_mutex);
            m_losCache[key] = {false, now};
            return false;
        }
    }

    std::unique_lock lock(m_mutex);
    m_losCache[key] = {true, now};
    return true;
}

bool SensorySystem::isInCone(const sf::Vector2f& from, float fromAngle, float coneAngle, const sf::Vector2f& to) {
    sf::Vector2f dir = to - from;
    if (dir.x * dir.x + dir.y * dir.y < 1e-6f) return true;
    float angle = std::atan2(dir.y, dir.x) * 180.f / 3.14159265f;
    float diff = std::fmod(angle - fromAngle + 540.f, 360.f) - 180.f;
    return std::abs(diff) <= coneAngle * 0.5f;
}

void SensorySystem::processStimulusForAgent(SensoryAgent& agent, const Stimulus& stimulus, SenseType type) {
    SenseConfig config = agent.getSenseConfig(type);
    if (!config.enabled) return;

    if (!config.acceptedTags.empty()) {
        bool accepted = false;
        for (const auto& tag : stimulus.tags) {
            if (std::find(config.acceptedTags.begin(), config.acceptedTags.end(), tag) != config.acceptedTags.end()) {
                accepted = true;
                break;
            }
        }
        if (!accepted) return;
    }

    for (const auto& tag : config.ignoredTags) {
        if (std::find(stimulus.tags.begin(), stimulus.tags.end(), tag) != stimulus.tags.end()) {
            return;
        }
    }

    sf::Vector2f agentPos = agent.getPosition();
    sf::Vector2f delta = stimulus.position - agentPos;
    float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);

    auto testShapeAtAngle = [&](float rotDeg) -> bool {
        switch (config.shape) {
            case SenseShape::Cone:
                if (distance <= config.range) {
                    return (config.angle >= 360.f) ||
                           isInCone(agentPos, rotDeg, config.angle, stimulus.position);
                }
                return false;
            case SenseShape::Circle: {
                float extra = (type == SenseType::Hearing) ? std::max(0.f, stimulus.radius) : 0.f;
                return (distance <= config.range + extra);
            }
            case SenseShape::Box: {
                float rad = -rotDeg * 3.14159265f / 180.f;
                float c = std::cos(rad), s = std::sin(rad);
                float localX = delta.x * c - delta.y * s;
                float localY = delta.x * s + delta.y * c;
                return (localX >= 0.f && localX <= config.range &&
                        std::abs(localY) <= config.shapeWidth * 0.5f);
            }
            case SenseShape::Ellipse: {
                float rad = -rotDeg * 3.14159265f / 180.f;
                float c = std::cos(rad), s = std::sin(rad);
                float localX = delta.x * c - delta.y * s;
                float localY = delta.x * s + delta.y * c;
                float rx = std::max(1.f, config.range);
                float ry = std::max(1.f, config.shapeWidth);
                float norm = (localX * localX) / (rx * rx) + (localY * localY) / (ry * ry);
                return (norm <= 1.f);
            }
        }
        return false;
    };

    float agentRot = agent.getRotation();
    bool inShape = testShapeAtAngle(agentRot);
    if (!inShape && config.dualDirection && config.shape != SenseShape::Circle) {
        inShape = testShapeAtAngle(agentRot + 180.f);
    }
    if (!inShape) return;

    bool hasLos = true;
    if (config.useLineOfSight) {
        hasLos = hasLineOfSight(agentPos, stimulus.position);
    }

    float intensity = stimulus.getIntensityAt(distance);
    if (intensity <= 0.f && config.intensityThreshold <= 0.f) {
        intensity = stimulus.intensity;
    }
    if (!hasLos) {
        if (config.occlusionPenalty <= 0.f) return;
        intensity *= config.occlusionPenalty;
    }

    if (config.intensityModifier) {
        intensity = config.intensityModifier(stimulus.position, agentPos);
    }

    if (intensity < config.intensityThreshold) return;

    Perception perception;
    perception.stimulusId = stimulus.id;
    perception.sourceId = stimulus.sourceId;
    perception.type = stimulus.type;
    perception.position = stimulus.position;
    perception.intensity = intensity;
    perception.confidence = hasLos ? 1.f : 0.5f;
    perception.timestamp = m_globalTime;
    perception.memoryDuration = config.memoryDuration;
    perception.tags = stimulus.tags;
    perception.properties = stimulus.properties;

    if (intensity >= 0.8f) perception.level = PerceptionLevel::Full;
    else if (intensity >= 0.6f) perception.level = PerceptionLevel::High;
    else if (intensity >= 0.4f) perception.level = PerceptionLevel::Medium;
    else if (intensity >= 0.2f) perception.level = PerceptionLevel::Low;
    else if (intensity >= 0.05f) perception.level = PerceptionLevel::Faint;
    else perception.level = PerceptionLevel::None;

    agent.addPerception(perception);
    if (m_onPerception) m_onPerception(agent, perception);
}

void SensorySystem::updateStimuli(float dt) {
    std::vector<Stimulus> expired;
    std::function<void(const std::string&)> onRemoved;
    {
        std::unique_lock lock(m_mutex);
        for (auto it = m_stimuli.begin(); it != m_stimuli.end();) {
            it->age += dt;
            if (it->isExpired()) {
                expired.push_back(*it);
                m_stimulusMap.erase(it->id);
                it = m_stimuli.erase(it);
            } else {
                ++it;
            }
        }
        onRemoved = m_onStimulusRemoved;
    }
    for (auto& stimulus : expired) {
        if (stimulus.onExpire) stimulus.onExpire(stimulus);
        if (onRemoved) onRemoved(stimulus.id);
    }
}

void SensorySystem::cleanExpiredStimuli() {
    updateStimuli(0.f);
}

void SensorySystem::updateAgentsMemory(float dt) {
    std::vector<std::shared_ptr<SensoryAgent>> agents;
    {
        std::shared_lock lock(m_mutex);
        agents.reserve(m_agents.size());
        for (const auto& [id, agent] : m_agents) agents.push_back(agent);
    }
    for (const auto& agent : agents) {
        agent->updateMemory(dt);
        agent->updateInternalStates(dt);
    }
}

void SensorySystem::publishEvent(const std::string& eventName, const nlohmann::json& data) {
    if (m_eventBus) {
        WIN_LOG_DEBUG("SensorySystem Event: " + eventName);
    }
}

void SensorySystem::checkEntityCollisions(Entity& entity, SensoryAgent& agent) {
    (void)entity;
    (void)agent;
}

// =========================================================
// GESTION DES AGENTS
// =========================================================

SensoryAgent* SensorySystem::addAgent(const std::string& id) {
    std::unique_lock lock(m_mutex);
    for (auto it = m_entityToAgent.begin(); it != m_entityToAgent.end();) {
        if (it->second == id) it = m_entityToAgent.erase(it);
        else ++it;
    }
    auto agent = std::make_shared<SensoryAgent>(id);
    SensoryAgent* ptr = agent.get();
    m_agents[id] = std::move(agent);
    WIN_LOG_INFO("Sensory agent added: " + id);
    return ptr;
}

SensoryAgent* SensorySystem::addAgent(const std::string& id, Entity& entity) {
    std::unique_lock lock(m_mutex);
    for (auto it = m_entityToAgent.begin(); it != m_entityToAgent.end();) {
        if (it->second == id) it = m_entityToAgent.erase(it);
        else ++it;
    }
    auto agent = std::make_shared<SensoryAgent>(id, entity.getTag());
    agent->setPosition(entity.getPosition());
    SensoryAgent* ptr = agent.get();
    m_agents[id] = std::move(agent);
    m_entityToAgent[entity.getTag()] = id;
    WIN_LOG_INFO("Sensory agent added for entity: " + entity.getTag());
    return ptr;
}

SensoryAgent* SensorySystem::getAgent(const std::string& id) {
    std::shared_lock lock(m_mutex);
    auto it = m_agents.find(id);
    return it != m_agents.end() ? it->second.get() : nullptr;
}

SensoryAgent* SensorySystem::getAgentByEntity(const std::string& entityId) {
    std::shared_lock lock(m_mutex);
    auto it = m_entityToAgent.find(entityId);
    if (it != m_entityToAgent.end()) {
        auto ait = m_agents.find(it->second);
        return ait != m_agents.end() ? ait->second.get() : nullptr;
    }
    return nullptr;
}

SensoryAgent* SensorySystem::getAgentByEntity(Entity& entity) {
    return getAgentByEntity(entity.getTag());
}

void SensorySystem::removeAgent(const std::string& id) {
    const std::string agentId = id;
    std::unique_lock lock(m_mutex);
    auto it = m_agents.find(agentId);
    if (it != m_agents.end()) {
        for (auto entity = m_entityToAgent.begin(); entity != m_entityToAgent.end();) {
            if (entity->second == agentId) entity = m_entityToAgent.erase(entity);
            else ++entity;
        }
        m_agents.erase(it);
        WIN_LOG_INFO("Sensory agent removed: " + agentId);
    }
}

void SensorySystem::removeAgentByEntity(const std::string& entityId) {
    std::string agentId;
    {
        std::shared_lock lock(m_mutex);
        auto it = m_entityToAgent.find(entityId);
        if (it != m_entityToAgent.end()) agentId = it->second;
    }
    if (!agentId.empty()) removeAgent(agentId);
}

void SensorySystem::clearAgents() {
    std::unique_lock lock(m_mutex);
    m_agents.clear();
    m_entityToAgent.clear();
}

size_t SensorySystem::getAgentCount() const {
    std::shared_lock lock(m_mutex);
    return m_agents.size();
}

std::vector<std::string> SensorySystem::getAgentIds() const {
    std::shared_lock lock(m_mutex);
    std::vector<std::string> ids;
    for (const auto& [id, _] : m_agents) {
        ids.push_back(id);
    }
    return ids;
}

// =========================================================
// GESTION DES STIMULI
// =========================================================

void SensorySystem::addStimulus(const Stimulus& stimulus) {
    std::vector<Stimulus> expired;
    std::function<void(const std::string&)> onRemoved;
    std::function<void(const std::string&, const sf::Vector2f&)> onAdded;
    bool added = false;
    {
        std::unique_lock lock(m_mutex);
        if (static_cast<int>(m_stimuli.size()) >= m_config.maxStimuli) {
            for (auto it = m_stimuli.begin(); it != m_stimuli.end();) {
                if (it->isExpired()) {
                    expired.push_back(*it);
                    m_stimulusMap.erase(it->id);
                    it = m_stimuli.erase(it);
                } else {
                    ++it;
                }
            }
        }
        onRemoved = m_onStimulusRemoved;
        if (static_cast<int>(m_stimuli.size()) < m_config.maxStimuli) {
            m_stimuli.push_back(stimulus);
            m_stimulusMap[stimulus.id] = stimulus;
            onAdded = m_onStimulusAdded;
            added = true;
        }
    }
    for (auto& removed : expired) {
        if (removed.onExpire) removed.onExpire(removed);
        if (onRemoved) onRemoved(removed.id);
    }
    if (!added) {
        WIN_LOG_WARNING("Max stimuli reached, ignoring new stimulus: " + stimulus.id);
        return;
    }
    if (onAdded) onAdded(stimulus.id, stimulus.position);
    WIN_LOG_DEBUG("Stimulus added: " + stimulus.id);
}

void SensorySystem::addStimulus(const std::string& id, SenseType type, const sf::Vector2f& pos,
                                 float intensity, float radius, float lifetime) {
    Stimulus s(id, type, pos);
    s.intensity = intensity;
    s.radius = radius;
    s.lifetime = lifetime;
    addStimulus(s);
}

void SensorySystem::addStimulusFromEntity(Entity& entity, SenseType type, float intensity, float radius) {
    Stimulus s(entity.getTag(), type, entity.getPosition());
    s.sourceId = entity.getTag();
    s.intensity = intensity;
    s.radius = radius;
    addStimulus(s);
}

void SensorySystem::removeStimulus(const std::string& id) {
    std::unique_lock lock(m_mutex);
    m_stimulusMap.erase(id);
    m_stimuli.erase(std::remove_if(m_stimuli.begin(), m_stimuli.end(),
        [&id](const Stimulus& s) { return s.id == id; }), m_stimuli.end());
}

void SensorySystem::clearStimuli() {
    std::unique_lock lock(m_mutex);
    m_stimuli.clear();
    m_stimulusMap.clear();
}

Stimulus* SensorySystem::getStimulus(const std::string& id) {
    std::shared_lock lock(m_mutex);
    auto it = m_stimulusMap.find(id);
    return it != m_stimulusMap.end() ? &it->second : nullptr;
}

const Stimulus* SensorySystem::getStimulus(const std::string& id) const {
    std::shared_lock lock(m_mutex);
    auto it = m_stimulusMap.find(id);
    return it != m_stimulusMap.end() ? &it->second : nullptr;
}

size_t SensorySystem::getStimulusCount() const {
    std::shared_lock lock(m_mutex);
    return m_stimuli.size();
}

// =========================================================
// GESTION DES OBSTACLES
// =========================================================

void SensorySystem::addObstacle(const sf::FloatRect& rect) {
    std::unique_lock lock(m_mutex);
    m_obstacles.push_back(rect);
    m_losCache.clear();
}

void SensorySystem::setObstacleRecognitionForAll(SenseType type, bool enabled, float occlusionPenalty) {
    std::shared_lock lock(m_mutex);
    for (auto& [id, agent] : m_agents) {
        agent->setObstacleRecognition(type, enabled, occlusionPenalty);
    }
}

void SensorySystem::addObstacle(float x, float y, float w, float h) {
    addObstacle({{x, y}, {w, h}});
}

void SensorySystem::addBoxObstacle(const sf::Vector2f& center, const sf::Vector2f& size) {
    addObstacle({{center.x - size.x * 0.5f, center.y - size.y * 0.5f}, size});
}

void SensorySystem::addObstacleFromEntity(Entity& entity) {
    sf::FloatRect bounds = entity.getCollisionBounds();
    if (bounds.size.x > 0 && bounds.size.y > 0) {
        addObstacle(bounds);
    }
}

void SensorySystem::addObstaclesFromMap(const MapLoader& map) {
    for (const auto& col : map.getCollisions()) {
        if (col.bounds.size.x > 0.f && col.bounds.size.y > 0.f) {
            addObstacle(col.bounds);
        }
    }
}

void SensorySystem::bindCollisionSystem(const Physics::CollisionSystem& collisionSystem) {
    setLineOfSightCallback([&collisionSystem](const sf::Vector2f& from, const sf::Vector2f& to) -> bool {
        sf::Vector2f delta = to - from;
        float dist = std::hypot(delta.x, delta.y);
        if (dist < 1e-4f) return true;
        auto hit = const_cast<Physics::CollisionSystem&>(collisionSystem).raycast(from, delta / dist, dist);
        return !hit.hit || hit.distance >= dist - 1.f;
    });
}

void SensorySystem::clearObstacles() {
    std::unique_lock lock(m_mutex);
    m_obstacles.clear();
    m_losCache.clear();
}

void SensorySystem::setLineOfSightCallback(std::function<bool(const sf::Vector2f&, const sf::Vector2f&)> cb) {
    {
        std::unique_lock lock(m_mutex);
        m_lineOfSightCallback = std::move(cb);
    }
    clearLosCache();
}

void SensorySystem::clearLosCache() {
    std::unique_lock lock(m_mutex);
    m_losCache.clear();
}

// =========================================================
// MISE � JOUR
// =========================================================

void SensorySystem::update(float dt) {
    dt *= m_config.globalTimeScale;
    m_globalTime += dt;

    updateStimuli(dt);
    updateAgentsMemory(dt);

    if (!m_config.autoUpdate) return;

    m_updateTimer += dt;
    if (m_updateTimer >= m_config.globalUpdateRate) {
        m_updateTimer = 0.f;
        updateNow();
    }
}

void SensorySystem::updateNow() {
    bool expected = false;
    if (!m_isUpdating.compare_exchange_strong(expected, true)) return;
    struct UpdateGuard {
        std::atomic<bool>& updating;
        ~UpdateGuard() { updating.store(false); }
    } updateGuard{m_isUpdating};

    EntityManager* entityManager = nullptr;
    std::unordered_map<std::string, std::string> entityToAgent;
    std::vector<std::pair<std::string, std::shared_ptr<SensoryAgent>>> agents;
    std::vector<Stimulus> stimuliCopy;
    {
        std::shared_lock lock(m_mutex);
        entityManager = m_entityManager;
        entityToAgent = m_entityToAgent;
        agents.reserve(m_agents.size());
        for (const auto& [id, agent] : m_agents) agents.emplace_back(id, agent);
        stimuliCopy = m_stimuli;
    }

    if (entityManager) {
        for (const auto& [entityId, agentId] : entityToAgent) {
            Entity* entity = entityManager->getPtr(entityId);
            if (!entity || !entity->isActive()) continue;
            const auto agent = std::find_if(agents.begin(), agents.end(),
                [&](const auto& entry) { return entry.first == agentId; });
            if (agent != agents.end()) {
                agent->second->setPosition(entity->getPosition());
                agent->second->setRotation(entity->getRotation());
            }
        }
    }

    for (const auto& [id, agent] : agents) {
        for (const auto& stimulus : stimuliCopy) {
            processStimulusForAgent(*agent, stimulus, stimulus.type);
        }
    }
}

void SensorySystem::setAutoUpdate(bool enable, float rate) {
    m_config.autoUpdate = enable;
    m_config.globalUpdateRate = rate;
}

// =========================================================
// RECHERCHE
// =========================================================

std::vector<SensoryAgent*> SensorySystem::getAgentsInRadius(const sf::Vector2f& center, float radius) {
    std::shared_lock lock(m_mutex);
    std::vector<SensoryAgent*> result;
    float radiusSq = radius * radius;
    for (auto& [id, agent] : m_agents) {
        sf::Vector2f pos = agent->getPosition();
        float dx = pos.x - center.x;
        float dy = pos.y - center.y;
        if (dx * dx + dy * dy <= radiusSq) {
            result.push_back(agent.get());
        }
    }
    return result;
}

std::vector<SensoryAgent*> SensorySystem::getAgentsByTag(const std::string& tag) {
    std::shared_lock lock(m_mutex);
    std::vector<SensoryAgent*> result;
    for (auto& [id, agent] : m_agents) {
        if (agent->getId() == tag || agent->getEntityId() == tag) {
            result.push_back(agent.get());
        }
    }
    return result;
}

std::vector<Stimulus> SensorySystem::getStimuliInRadius(const sf::Vector2f& center, float radius) const {
    std::shared_lock lock(m_mutex);
    std::vector<Stimulus> result;
    float radiusSq = radius * radius;
    for (const auto& s : m_stimuli) {
        float dx = s.position.x - center.x;
        float dy = s.position.y - center.y;
        if (dx * dx + dy * dy <= radiusSq) {
            result.push_back(s);
        }
    }
    return result;
}

std::vector<Stimulus> SensorySystem::getStimuliByType(SenseType type) const {
    std::shared_lock lock(m_mutex);
    std::vector<Stimulus> result;
    for (const auto& s : m_stimuli) {
        if (s.type == type) result.push_back(s);
    }
    return result;
}

std::vector<Stimulus> SensorySystem::getStimuliByTag(const std::string& tag) const {
    std::shared_lock lock(m_mutex);
    std::vector<Stimulus> result;
    for (const auto& s : m_stimuli) {
        if (std::find(s.tags.begin(), s.tags.end(), tag) != s.tags.end()) {
            result.push_back(s);
        }
    }
    return result;
}

// =========================================================
// SAUVEGARDE
// =========================================================

nlohmann::json SensorySystem::toJson() const {
    std::shared_lock lock(m_mutex);
    nlohmann::json j;
    j["config"] = m_config.toJson();
    j["globalTime"] = m_globalTime;

    for (const auto& [id, agent] : m_agents) {
        j["agents"][id] = agent->toJson();
    }

    for (const auto& s : m_stimuli) {
        j["stimuli"].push_back(s.toJson());
    }

    return j;
}

bool SensorySystem::fromJson(const nlohmann::json& j) {
    SensorySystemConfig config;
    float globalTime;
    {
        std::shared_lock lock(m_mutex);
        config = m_config;
        globalTime = m_globalTime;
    }

    std::unordered_map<std::string, std::shared_ptr<SensoryAgent>> agents;
    std::unordered_map<std::string, std::string> entityToAgent;
    std::vector<Stimulus> stimuli;
    std::unordered_map<std::string, Stimulus> stimulusMap;
    try {
        if (!j.is_object()) return false;
        if (j.contains("config")) config.fromJson(j["config"]);
        globalTime = j.value("globalTime", 0.f);

        if (j.contains("agents") && !j["agents"].is_object()) return false;
        if (j.contains("agents")) {
            for (auto& [id, agentJson] : j["agents"].items()) {
                auto agent = std::make_shared<SensoryAgent>("");
                if (!agent->fromJson(agentJson)) return false;
                if (!agent->getEntityId().empty())
                    entityToAgent[agent->getEntityId()] = id;
                agents[id] = std::move(agent);
            }
        }

        if (j.contains("stimuli") && !j["stimuli"].is_array()) return false;
        if (j.contains("stimuli")) {
            for (const auto& sj : j["stimuli"]) {
                Stimulus s = Stimulus::fromJson(sj);
                stimuli.push_back(s);
                stimulusMap[s.id] = s;
            }
        }
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to deserialize SensorySystem: " + std::string(e.what()));
        return false;
    }

    std::unique_lock lock(m_mutex);
    m_config = std::move(config);
    m_globalTime = globalTime;
    m_agents = std::move(agents);
    m_entityToAgent = std::move(entityToAgent);
    m_stimuli = std::move(stimuli);
    m_stimulusMap = std::move(stimulusMap);
    return true;
}

bool SensorySystem::saveToFile(const std::string& path) {
    try {
        std::ofstream file(path);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        WIN_LOG_INFO("SensorySystem saved to " + path);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to save SensorySystem: " + std::string(e.what()));
        return false;
    }
}

bool SensorySystem::loadFromFile(const std::string& path) {
    try {
        std::ifstream file(path);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        return fromJson(j);
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to load SensorySystem: " + std::string(e.what()));
        return false;
    }
}

bool SensorySystem::saveAgentsToFile(const std::string& path) {
    try {
        std::ofstream file(path);
        if (!file.is_open()) return false;
        nlohmann::json j;
        for (const auto& [id, agent] : m_agents) {
            j[id] = agent->toJson();
        }
        file << j.dump(4);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to save agents: " + std::string(e.what()));
        return false;
    }
}

bool SensorySystem::loadAgentsFromFile(const std::string& path) {
    try {
        std::ifstream file(path);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        for (auto& [id, agentJson] : j.items()) {
            auto agent = std::make_shared<SensoryAgent>("");
            if (agent->fromJson(agentJson)) {
                m_agents[id] = std::move(agent);
            }
        }
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to load agents: " + std::string(e.what()));
        return false;
    }
}

// =========================================================
// DEBUG
// =========================================================

void SensorySystem::printStats() const {
    std::shared_lock lock(m_mutex);
    WIN_LOG_INFO("=== Sensory System Stats ===");
    WIN_LOG_INFO("Agents: " + std::to_string(m_agents.size()));
    WIN_LOG_INFO("Stimuli: " + std::to_string(m_stimuli.size()));
    WIN_LOG_INFO("Obstacles: " + std::to_string(m_obstacles.size()));
    WIN_LOG_INFO("LOS Cache: " + std::to_string(m_losCache.size()));
    WIN_LOG_INFO("Auto update: " + std::string(m_config.autoUpdate ? "Yes" : "No"));
    WIN_LOG_INFO("Update rate: " + std::to_string(m_config.globalUpdateRate) + "s");
    WIN_LOG_INFO("Time scale: " + std::to_string(m_config.globalTimeScale));
    WIN_LOG_INFO("Max stimuli: " + std::to_string(m_config.maxStimuli));
    WIN_LOG_INFO("============================");
}

void SensorySystem::printAgents() const {
    std::shared_lock lock(m_mutex);
    WIN_LOG_INFO("\n=== Sensory Agents ===");
    for (const auto& [id, agent] : m_agents) {
        WIN_LOG_INFO("  - " + id + " (entity: " + agent->getEntityId() + ")");
        WIN_LOG_INFO("    Position: (" + std::to_string(agent->getPosition().x) + ", " +
                     std::to_string(agent->getPosition().y) + ")");
        WIN_LOG_INFO("    Perceptions: " + std::to_string(agent->getPerceptions().size()));
    }
    WIN_LOG_INFO("======================");
}

void SensorySystem::printStimuli() const {
    std::shared_lock lock(m_mutex);
    WIN_LOG_INFO("\n=== Active Stimuli ===");
    for (const auto& s : m_stimuli) {
        WIN_LOG_INFO("  - " + s.id + " (type: " + std::to_string(static_cast<int>(s.type)) + ")");
        WIN_LOG_INFO("    Position: (" + std::to_string(s.position.x) + ", " + std::to_string(s.position.y) + ")");
        WIN_LOG_INFO("    Intensity: " + std::to_string(s.intensity) + ", Age: " + std::to_string(s.age));
    }
    WIN_LOG_INFO("======================");
}

void SensorySystem::renderDebug(sf::RenderWindow& window) {
    if (!m_config.debugMode) return;

    std::vector<SensoryAgent*> agentsCopy;
    std::vector<Stimulus> stimuliCopy;
    std::vector<sf::FloatRect> obstaclesCopy;
    {
        std::shared_lock lock(m_mutex);
        for (const auto& [id, agent] : m_agents) {
            agentsCopy.push_back(agent.get());
        }
        stimuliCopy = m_stimuli;
        obstaclesCopy = m_obstacles;
    }

    constexpr float kDegToRad = 3.14159265f / 180.f;

    auto drawSenseShape = [&](const sf::Vector2f& pos, float rot, const SenseConfig& cfg,
                              const sf::Color& innerCol, const sf::Color& outerCol,
                              const sf::Color& lineCol) {
        if (!cfg.enabled || cfg.range <= 0.f) return;

        switch (cfg.shape) {
            case SenseShape::Cone: {
                float halfAngle = cfg.angle * 0.5f;
                float startAngle = rot - halfAngle;
                float endAngle = rot + halfAngle;

                sf::VertexArray cone(sf::PrimitiveType::TriangleFan);
                sf::VertexArray outline(sf::PrimitiveType::LineStrip);
                cone.append(sf::Vertex{pos, innerCol});
                outline.append(sf::Vertex{pos, lineCol});

                for (float a = startAngle; a < endAngle; a += 2.f) {
                    float rad = a * kDegToRad;
                    sf::Vector2f pt{pos.x + std::cos(rad) * cfg.range,
                                    pos.y + std::sin(rad) * cfg.range};
                    cone.append(sf::Vertex{pt, outerCol});
                    outline.append(sf::Vertex{pt, lineCol});
                }
                {
                    float rad = endAngle * kDegToRad;
                    sf::Vector2f pt{pos.x + std::cos(rad) * cfg.range,
                                    pos.y + std::sin(rad) * cfg.range};
                    cone.append(sf::Vertex{pt, outerCol});
                    outline.append(sf::Vertex{pt, lineCol});
                }
                outline.append(sf::Vertex{pos, lineCol});
                window.draw(cone);
                window.draw(outline);
                break;
            }
            case SenseShape::Circle: {
                sf::CircleShape circle(cfg.range, 64);
                circle.setOrigin({cfg.range, cfg.range});
                circle.setPosition(pos);
                circle.setFillColor(outerCol);
                circle.setOutlineColor(lineCol);
                circle.setOutlineThickness(1.5f);
                window.draw(circle);
                break;
            }
            case SenseShape::Box: {
                sf::RectangleShape box({cfg.range, cfg.shapeWidth});
                box.setOrigin({0.f, cfg.shapeWidth * 0.5f});
                box.setPosition(pos);
                box.setRotation(sf::degrees(rot));
                box.setFillColor(outerCol);
                box.setOutlineColor(lineCol);
                box.setOutlineThickness(1.5f);
                window.draw(box);
                break;
            }
            case SenseShape::Ellipse: {
                float radRot = rot * kDegToRad;
                float cosR = std::cos(radRot), sinR = std::sin(radRot);
                sf::VertexArray ell(sf::PrimitiveType::TriangleFan);
                sf::VertexArray outline(sf::PrimitiveType::LineStrip);
                ell.append(sf::Vertex{pos, innerCol});
                const int segments = 64;
                for (int i = 0; i <= segments; ++i) {
                    float theta = (static_cast<float>(i) / segments) * 2.f * 3.14159265f;
                    float lx = std::cos(theta) * cfg.range;
                    float ly = std::sin(theta) * cfg.shapeWidth;
                    sf::Vector2f pt{pos.x + lx * cosR - ly * sinR,
                                    pos.y + lx * sinR + ly * cosR};
                    ell.append(sf::Vertex{pt, outerCol});
                    outline.append(sf::Vertex{pt, lineCol});
                }
                window.draw(ell);
                window.draw(outline);
                break;
            }
        }
    };

    for (SensoryAgent* agent : agentsCopy) {
        sf::Vector2f pos = agent->getPosition();
        float rot = agent->getRotation();

        // Hearing shape (Cone, Circle, Box, Ellipse) - violet lisse
        SenseConfig hearCfg = agent->getSenseConfig(SenseType::Hearing);
        drawSenseShape(pos, rot, hearCfg,
                       sf::Color(185, 95, 255, 50),
                       sf::Color(180, 90, 255, 18),
                       sf::Color(195, 115, 255, 120));
        if (hearCfg.dualDirection && hearCfg.shape != SenseShape::Circle) {
            drawSenseShape(pos, rot + 180.f, hearCfg,
                           sf::Color(185, 95, 255, 50),
                           sf::Color(180, 90, 255, 18),
                           sf::Color(195, 115, 255, 120));
        }

        // Vision shape (Cone, Circle, Box, Ellipse) - bleu lisse
        SenseConfig visCfg = agent->getSenseConfig(SenseType::Vision);
        drawSenseShape(pos, rot, visCfg,
                       sf::Color(90, 150, 255, 75),
                       sf::Color(90, 150, 255, 25),
                       sf::Color(130, 185, 255, 175));
        if (visCfg.dualDirection && visCfg.shape != SenseShape::Circle) {
            drawSenseShape(pos, rot + 180.f, visCfg,
                           sf::Color(90, 150, 255, 75),
                           sf::Color(90, 150, 255, 25),
                           sf::Color(130, 185, 255, 175));
        }

        // Rayons LOS vers les stimuli actifs (vert = libre, rouge = bloque par obstacle)
        for (const auto& s : stimuliCopy) {
            SenseConfig cfg = agent->getSenseConfig(s.type);
            if (!cfg.enabled || !cfg.useLineOfSight) continue;
            sf::Vector2f d = s.position - pos;
            float effRange = cfg.range + ((s.type == SenseType::Hearing && cfg.shape == SenseShape::Circle) ? std::max(0.f, s.radius) : 0.f);
            if (d.x * d.x + d.y * d.y <= effRange * effRange) {
                bool clear = hasLineOfSight(pos, s.position);
                sf::Color rayCol = clear ? sf::Color(80, 240, 120, 180) : sf::Color(255, 75, 75, 200);
                sf::Vertex line[2] = {sf::Vertex{pos, rayCol}, sf::Vertex{s.position, rayCol}};
                window.draw(line, 2, sf::PrimitiveType::Lines);
            }
        }

        sf::CircleShape center(5.f, 24);
        center.setOrigin({5.f, 5.f});
        center.setPosition(pos);
        center.setFillColor(sf::Color::Cyan);
        window.draw(center);
    }

    for (const auto& s : stimuliCopy) {
        sf::CircleShape stim(s.radius, 64);
        stim.setOrigin({s.radius, s.radius});
        stim.setPosition(s.position);
        stim.setFillColor(sf::Color::Transparent);

        uint8_t alpha = static_cast<uint8_t>(std::clamp(s.intensity, 0.f, 1.f) * 180.f);
        switch (s.type) {
            case SenseType::Vision:
                stim.setOutlineColor(sf::Color(255, 255, 0, alpha));
                break;
            case SenseType::Hearing:
                stim.setOutlineColor(sf::Color(255, 80, 255, alpha));
                break;
            case SenseType::Smell:
                stim.setOutlineColor(sf::Color(0, 255, 0, alpha));
                break;
            default:
                stim.setOutlineColor(sf::Color(255, 0, 0, alpha));
                break;
        }
        stim.setOutlineThickness(1.5f);
        window.draw(stim);
    }

    for (const auto& obs : obstaclesCopy) {
        sf::RectangleShape rect(obs.size);
        rect.setPosition(obs.position);
        rect.setFillColor(sf::Color::Transparent);
        rect.setOutlineColor(sf::Color(255, 100, 100, 110));
        rect.setOutlineThickness(1.f);
        window.draw(rect);
    }
}

void SensorySystem::setDebugEnabled(bool enabled) {
    m_config.debugMode = enabled;
}

// =========================================================
// UTILITAIRES
// =========================================================

void SensorySystem::reset() {
    std::unique_lock lock(m_mutex);
    m_agents.clear();
    m_entityToAgent.clear();
    m_stimuli.clear();
    m_stimulusMap.clear();
    m_obstacles.clear();
    m_losCache.clear();
    m_globalTime = 0.f;
    m_updateTimer = 0.f;
    m_isUpdating = false;
}

void SensorySystem::clearCache() {
    clearLosCache();
}

} // namespace AI
} // namespace win