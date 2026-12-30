// win/AI/SensorySystem.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <win/Entity/EntityManager.hpp>
#include <win/Utils/EventBus.hpp>
#include <win/Core/TimerManager.hpp>
#include <win/Utils/Logger.hpp>
#include <functional>
#include <unordered_map>
#include <vector>
#include <memory>
#include <optional>
#include <chrono>
#include <atomic>
#include <mutex>
#include <shared_mutex>

namespace win {
    class MapLoader;
    namespace Physics {
        class CollisionSystem;
        class WorldPhysics;
    }
namespace AI {

// Forward declarations
class SensoryAgent;
class SensorySystem;

enum class SenseShape {
    Cone,       // Cone directionnel (range + angle)
    Circle,     // Cercle omnidirectionnel (range)
    Box,        // Rectangle oriente vers l'avant (range x shapeWidth)
    Ellipse     // Ellipse orientee (rayon X = range, rayon Y = shapeWidth)
};

enum class TurnMode {
    Direct,     // Bascule immediate gauche <-> droite
    ViaBottom,  // Passe par le bas (+90 deg)
    ViaTop      // Passe par le haut (-90 deg)
};

// =========================================================
// TYPES DE SENS
// =========================================================
enum class SenseType {
    Vision,     // Vue (c�ne de vision, obstacles)
    Hearing,    // Ou�e (bruits, pas)
    Smell,      // Odorat (traces)
    Touch,      // Toucher (contact direct)
    Pain,       // Douleur
    Hunger,     // Faim
    Thirst,     // Soif
    Fatigue,    // Fatigue
    Danger,     // Danger per�u
    Custom      // Personnalis�
};

struct LastKnownPoint {
    sf::Vector2f position{0.f, 0.f};
    SenseType type = SenseType::Vision;
    float life = 4.5f;
};

// =========================================================
// NIVEAU DE PERCEPTION
// =========================================================
enum class PerceptionLevel {
    None,       // Rien
    Faint,      // Tr�s faible (� peine perceptible)
    Low,        // Faible
    Medium,     // Moyen
    High,       // �lev�
    Full        // Parfait
};

// =========================================================
// STIMULUS (source de perception)
// =========================================================
struct Stimulus {
    std::string id;
    std::string sourceId;          // ID de la source (entit�, objet, etc.)
    SenseType type = SenseType::Custom;
    sf::Vector2f position;
    float intensity = 1.f;          // Intensit� du stimulus (0-1)
    float radius = 100.f;           // Rayon de propagation
    float lifetime = 1.f;           // Dur�e de vie en secondes
    float age = 0.f;                // �ge actuel
    bool active = true;

    // Tags pour filtrage
    std::vector<std::string> tags;
    std::unordered_map<std::string, float> properties;

    // Callback � l'expiration
    std::function<void(Stimulus&)> onExpire;

    // Constructeurs
    Stimulus() = default;
    Stimulus(const std::string& i, SenseType t, const sf::Vector2f& pos)
        : id(i), type(t), position(pos) {}

    bool isExpired() const { return age >= lifetime; }

    float getIntensityAt(float distance) const {
        if (distance >= radius) return 0.f;
        float falloff = 1.f - (distance / radius);
        return intensity * falloff * (1.f - (age / lifetime));
    }

    nlohmann::json toJson() const;
    static Stimulus fromJson(const nlohmann::json& j);
};

// =========================================================
// PERCEPTION (ce qui est m�moris� par l'agent)
// =========================================================
struct Perception {
    std::string stimulusId;
    std::string sourceId;
    SenseType type;
    sf::Vector2f position;
    float intensity = 0.f;
    float confidence = 1.f;         // Confiance dans la perception (0-1)
    PerceptionLevel level = PerceptionLevel::None;
    float timestamp = 0.f;          // Horodatage de cr�ation

    // M�moire
    float memoryDuration = 5.f;     // Dur�e de m�morisation
    float memoryAge = 0.f;          // �ge dans la m�moire
    bool isImportant = false;       // Perception importante (ne s'oublie pas)

    // M�tadonn�es
    std::vector<std::string> tags;
    std::unordered_map<std::string, float> properties;

    bool isForgotten() const { return !isImportant && memoryAge >= memoryDuration; }

    std::string toString() const;
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// CONFIGURATION D'UN SENS
// =========================================================
struct SenseConfig {
        bool enabled = true;
    bool dualDirection = false;             // Double capteur (avant + arriere a 180 deg)
    SenseShape shape = SenseShape::Cone;    // Forme de detection
    float range = 100.f;                    // Portee maximale (ou longueur / demi-axe X)
    float shapeWidth = 140.f;               // Largeur (Box) ou demi-axe Y (Ellipse)
    float angle = 360.f;                    // Angle de vision (degres, pour Cone)
    float intensityThreshold = 0.1f;        // Seuil d'intensit� minimum
    float updateRate = 0.1f;                // Fr�quence de mise � jour (Hz)
    float memoryDuration = 5.f;             // Dur�e de m�morisation par d�faut
    bool useLineOfSight = true;             // V�rifier les obstacles
    float occlusionPenalty = 0.5f;          // P�nalit� en cas d'obstacle
    float distanceFalloff = 1.f;            // Att�nuation avec la distance

    // Filtrage par tags
    std::vector<std::string> acceptedTags;  // Tags accept�s (vide = tous)
    std::vector<std::string> ignoredTags;   // Tags ignor�s

    // Personnalisation
    std::function<float(const sf::Vector2f&, const sf::Vector2f&)> intensityModifier;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// AGENT SENSORIEL (attach� � une entit�)
// =========================================================
class SensoryAgent {
private:
    std::string m_id;
    std::string m_entityId;                 // ID de l'entit� associ�e
    sf::Vector2f m_position;
    float m_rotation = 0.f;
    bool m_active = true;

    // Configurations par type de sens
    std::unordered_map<SenseType, SenseConfig> m_senseConfigs;

    // Perceptions actuelles (m�moire)
    std::vector<Perception> m_perceptions;
    std::unordered_map<std::string, Perception> m_perceptionMap;

    // �tats internes (faim, soif, fatigue, etc.)
    std::unordered_map<std::string, float> m_internalStates;

    // Historique multi-points "last known"
    std::vector<LastKnownPoint> m_lastKnownPoints;
    size_t m_maxLastKnownPoints = 3;

    // Callbacks
    std::function<void(const Perception&)> m_onPerception;
    std::function<void(const std::string&, float)> m_onStateChange;

    // Mutex pour thread-safety
    mutable std::shared_mutex m_mutex;

public:
    SensoryAgent(const std::string& id);
    SensoryAgent(const std::string& id, const std::string& entityId);

    // =========================================================
    // ACC�S
    // =========================================================
    const std::string& getId() const { return m_id; }
    const std::string& getEntityId() const { return m_entityId; }
    void setPosition(const sf::Vector2f& pos);
    void setRotation(float rot);
    sf::Vector2f getPosition() const;
    float getRotation() const;
    void rotateToward(float targetAngleDeg, float maxDeltaDeg, TurnMode mode = TurnMode::ViaBottom);
    void setActive(bool active) { m_active = active; }
    bool isActive() const { return m_active; }

    // =========================================================
    // CONFIGURATION DES SENS
    // =========================================================
    void setSenseConfig(SenseType type, const SenseConfig& config);
    SenseConfig& getSenseConfig(SenseType type);
    bool isSenseEnabled(SenseType type) const;
    void setAllSensesEnabled(bool enabled);
    void setObstacleRecognition(SenseType type, bool enabled, float occlusionPenalty = 0.f);
    bool isObstacleRecognitionEnabled(SenseType type) const;

    // =========================================================
    // �TATS INTERNES
    // =========================================================
    void setInternalState(const std::string& name, float value);
    float getInternalState(const std::string& name, float defaultValue = 0.f) const;
    void modifyInternalState(const std::string& name, float delta);
    void updateInternalStates(float dt);

    // =========================================================
    // GESTION DES PERCEPTIONS
    // =========================================================
    void addPerception(const Perception& p);
    void forget(const std::string& stimulusId);
    void clearPerceptions();

    // Memoire spatiale multi-points (Vision / Hearing / Touch)
    void setMaxLastKnownPoints(size_t maxPoints);
    size_t getMaxLastKnownPoints() const;
    void recordLastKnown(const sf::Vector2f& pos, SenseType type, float duration = 4.5f);
    std::vector<LastKnownPoint> getLastKnownHistory() const;
    std::optional<LastKnownPoint> getLatestLastKnown(SenseType type) const;
    void clearLastKnown();
    void updateMemory(float dt);

    const std::vector<Perception>& getPerceptions() const;
    const Perception* getPerception(const std::string& stimulusId) const;
    std::vector<Perception> getPerceptionsByType(SenseType type) const;
    std::vector<Perception> getPerceptionsByTag(const std::string& tag) const;
    std::vector<Perception> getRecentPerceptions(float seconds) const;
    Perception* getStrongestPerception(SenseType type);
    const Perception* getStrongestPerception(SenseType type) const;

    // =========================================================
    // CALLBACKS
    // =========================================================
    void onPerception(std::function<void(const Perception&)> cb) { m_onPerception = cb; }
    void onStateChange(std::function<void(const std::string&, float)> cb) { m_onStateChange = cb; }

    // =========================================================
    // S�RIALISATION
    // =========================================================
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j);
};

// =========================================================
// CONFIGURATION GLOBALE DU SYST�ME SENSORIEL
// =========================================================
struct SensorySystemConfig {
    float globalUpdateRate = 0.1f;          // Fr�quence de mise � jour globale (Hz)
    float globalTimeScale = 1.f;            // �chelle de temps globale
    bool autoUpdate = true;                 // Mise � jour automatique
    bool useParallelProcessing = false;     // Traitement parall�le
    int maxStimuli = 1000;                  // Nombre maximum de stimuli actifs
    bool enableMemoryCompression = true;    // Compression de la m�moire
    bool debugMode = false;                 // Mode debug

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// SYST�ME SENSORIEL PRINCIPAL
// =========================================================
class SensorySystem {
private:
    // Agents sensoriels
    std::unordered_map<std::string, std::shared_ptr<SensoryAgent>> m_agents;
    std::unordered_map<std::string, std::string> m_entityToAgent;  // entityId -> agentId

    // Stimuli
    std::vector<Stimulus> m_stimuli;
    std::unordered_map<std::string, Stimulus> m_stimulusMap;

    // Obstacles pour line of sight
    std::vector<sf::FloatRect> m_obstacles;
    std::function<bool(const sf::Vector2f&, const sf::Vector2f&)> m_lineOfSightCallback;

    // Configuration
    SensorySystemConfig m_config;

    // Int�grations avec vos syst�mes
    EntityManager* m_entityManager = nullptr;
    EventBus* m_eventBus = nullptr;
    TimerManager* m_timerManager = nullptr;

    // �tat
    float m_globalTime = 0.f;
    float m_updateTimer = 0.f;
    std::atomic<bool> m_isUpdating{false};

    // Callbacks globaux
    std::function<void(SensoryAgent&, const Perception&)> m_onPerception;
    std::function<void(const std::string&, const sf::Vector2f&)> m_onStimulusAdded;
    std::function<void(const std::string&)> m_onStimulusRemoved;

    // Mutex pour thread-safety
    mutable std::shared_mutex m_mutex;

    // Cache pour line of sight
    struct LOSCacheEntry {
        bool result = false;
        float timestamp = 0.f;
    };
    mutable std::unordered_map<std::string, LOSCacheEntry> m_losCache;
    float m_losCacheDuration = 0.1f;

    // =========================================================
    // M�THODES PRIV�ES
    // =========================================================
    bool hasLineOfSight(const sf::Vector2f& from, const sf::Vector2f& to);
    bool isInCone(const sf::Vector2f& from, float fromAngle, float coneAngle, const sf::Vector2f& to);
    void processStimulusForAgent(SensoryAgent& agent, const Stimulus& stimulus, SenseType type);
    void updateStimuli(float dt);
    void cleanExpiredStimuli();
    void updateAgentsMemory(float dt);
    std::string getLosCacheKey(const sf::Vector2f& from, const sf::Vector2f& to) const;
    void publishEvent(const std::string& eventName, const nlohmann::json& data = {});
    void checkEntityCollisions(Entity& entity, SensoryAgent& agent);

public:
    SensorySystem();
    ~SensorySystem();

    // =========================================================
    // INITIALISATION
    // =========================================================
    void setEntityManager(EntityManager& em);
    void setEventBus(EventBus& bus);
    void setTimerManager(TimerManager& tm);
    void setConfig(const SensorySystemConfig& config);
    SensorySystemConfig& getConfig();

    // =========================================================
    // GESTION DES AGENTS
    // =========================================================
    SensoryAgent* addAgent(const std::string& id);
    SensoryAgent* addAgent(const std::string& id, Entity& entity);
    SensoryAgent* getAgent(const std::string& id);
    SensoryAgent* getAgentByEntity(const std::string& entityId);
    SensoryAgent* getAgentByEntity(Entity& entity);
    void removeAgent(const std::string& id);
    void removeAgentByEntity(const std::string& entityId);
    void clearAgents();
    size_t getAgentCount() const;
    std::vector<std::string> getAgentIds() const;

    // =========================================================
    // GESTION DES STIMULI
    // =========================================================
    void addStimulus(const Stimulus& stimulus);
    void addStimulus(const std::string& id, SenseType type, const sf::Vector2f& pos,
                     float intensity = 1.f, float radius = 100.f, float lifetime = 1.f);
    void addStimulusFromEntity(Entity& entity, SenseType type, float intensity = 1.f, float radius = 100.f);
    void removeStimulus(const std::string& id);
    void clearStimuli();
    Stimulus* getStimulus(const std::string& id);
    const Stimulus* getStimulus(const std::string& id) const;
    size_t getStimulusCount() const;

    // =========================================================
    // GESTION DES OBSTACLES
    // =========================================================
    // Reconnaissance d'obstacles (Vision, Hearing, Smell...)
    void setObstacleRecognitionForAll(SenseType type, bool enabled, float occlusionPenalty = 0.f);

    // Obstacles pour line of sight (compatible MapLoader, CollisionSystem, WorldPhysics, Entity)
    void addObstacle(const sf::FloatRect& rect);
    void addObstacle(float x, float y, float w, float h);
    void addBoxObstacle(const sf::Vector2f& center, const sf::Vector2f& size);
    void addObstacleFromEntity(Entity& entity);
    void addObstaclesFromMap(const MapLoader& map);
    void bindCollisionSystem(const Physics::CollisionSystem& collisionSystem);
    void clearObstacles();
    void setLineOfSightCallback(std::function<bool(const sf::Vector2f&, const sf::Vector2f&)> cb);
    void clearLosCache();

    // =========================================================
    // MISE � JOUR
    // =========================================================
    void update(float dt);
    void updateNow();
    void setAutoUpdate(bool enable, float rate = 0.1f);

    // =========================================================
    // CALLBACKS GLOBAUX
    // =========================================================
    void onPerception(std::function<void(SensoryAgent&, const Perception&)> cb) { m_onPerception = cb; }
    void onStimulusAdded(std::function<void(const std::string&, const sf::Vector2f&)> cb) { m_onStimulusAdded = cb; }
    void onStimulusRemoved(std::function<void(const std::string&)> cb) { m_onStimulusRemoved = cb; }

    // =========================================================
    // RECHERCHE
    // =========================================================
    std::vector<SensoryAgent*> getAgentsInRadius(const sf::Vector2f& center, float radius);
    std::vector<SensoryAgent*> getAgentsByTag(const std::string& tag);
    std::vector<Stimulus> getStimuliInRadius(const sf::Vector2f& center, float radius) const;
    std::vector<Stimulus> getStimuliByType(SenseType type) const;
    std::vector<Stimulus> getStimuliByTag(const std::string& tag) const;

    // =========================================================
    // SAUVEGARDE
    // =========================================================
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j);
    bool saveToFile(const std::string& path);
    bool loadFromFile(const std::string& path);
    bool saveAgentsToFile(const std::string& path);
    bool loadAgentsFromFile(const std::string& path);

    // =========================================================
    // DEBUG
    // =========================================================
    void printStats() const;
    void printAgents() const;
    void printStimuli() const;
    void renderDebug(sf::RenderWindow& window);
    void setDebugEnabled(bool enabled);

    // =========================================================
    // UTILITAIRES
    // =========================================================
    void reset();
    void clearCache();
};

} // namespace AI
} // namespace win