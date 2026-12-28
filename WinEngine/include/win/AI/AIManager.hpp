// win/AI/AIManager.hpp
#pragma once

#include <win/AI/BehaviorTree.hpp>
#include <win/AI/GOAPPlanner.hpp>
#include <win/AI/FormationSystem.hpp>
#include <win/AI/SensorySystem.hpp>
#include <win/AI/Pathfinder.hpp>
#include <win/Entity/EntityManager.hpp>
#include <win/Utils/EventBus.hpp>
#include <win/Core/TimerManager.hpp>
#include <win/Utils/Logger.hpp>

#include <SimpleIni.h>
#include <nlohmann/json.hpp>
#include <unordered_map>
#include <memory>
#include <functional>
#include <mutex>
#include <shared_mutex>
#include <atomic>
#include <vector>

namespace win {
    class LuaManager;
namespace AI {

// Forward declarations
class AIManager;

// =========================================================
// TYPES D'IA
// =========================================================
enum class AIType {
    BehaviorTree,
    GOAP,
    Formation,
    Simple,
    Lua,
    Custom
};

// =========================================================
// CONFIGURATION D'UNE IA
// =========================================================
struct AIConfig {
    AIType type = AIType::BehaviorTree;
    std::string name;
    std::string entityId;
    bool enabled = true;
    float updateRate = 0.1f;
    int priority = 0;

    std::string goapGoalId;
    std::string formationId;
    std::string sensoryAgentId;
    std::string luaScript;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    void fromIni(CSimpleIniA& ini, const std::string& section);
};

// =========================================================
// STATISTIQUES
// =========================================================
struct AIStats {
    int totalAgents = 0;
    int activeAgents = 0;
    int btAgents = 0;
    int goapAgents = 0;
    int formationAgents = 0;
    float avgUpdateTime = 0.f;
    float maxUpdateTime = 0.f;
    std::unordered_map<std::string, int> agentTypeCount;

    void reset();
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    void fromIni(CSimpleIniA& ini, const std::string& section);
};

// =========================================================
// INSTANCE D'IA
// =========================================================
struct AIInstance {
    std::string id;
    std::string entityId;
    AIType type = AIType::BehaviorTree;
    AIConfig config;
    bool active = true;
    bool paused = false;
    float updateTimer = 0.f;
    float lastUpdateTime = 0.f;

    // Contexte persistant pour BehaviorTree
    BTContext btContext;

    // Pointeurs
    BTNode* behaviorTree = nullptr;
    std::shared_ptr<GOAPPlanner> goapPlanner;
    Formation* formation = nullptr;
    SensoryAgent* sensoryAgent = nullptr;
    Pathfinder* pathfinder = nullptr;
    std::string luaScriptName;

    // Callbacks
    std::function<void(const AIInstance&)> onUpdate;
    std::function<void(const AIInstance&)> onStateChange;

    AIInstance() = default;
    AIInstance(const AIInstance&) = delete;
    AIInstance& operator=(const AIInstance&) = delete;
    AIInstance(AIInstance&&) = default;
    AIInstance& operator=(AIInstance&&) = default;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// AIMANAGER PRINCIPAL
// =========================================================
class AIManager {
private:
    std::unordered_map<std::string, AIInstance> m_instances;
    std::unordered_map<std::string, std::string> m_entityToAI;
    std::vector<std::string> m_updateOrder;
    mutable std::shared_mutex m_mutex;

    // Syst�mes
    EntityManager* m_entityManager = nullptr;
    EventBus* m_eventBus = nullptr;
    TimerManager* m_timerManager = nullptr;
    LuaManager* m_luaManager = nullptr;

    std::unique_ptr<GOAPPlanner> m_globalGOAPPlanner;
    std::unique_ptr<FormationManager> m_formationManager;
    std::unique_ptr<SensorySystem> m_sensorySystem;
    Pathfinder* m_pathfinder = nullptr;

    // Configuration
    float m_globalUpdateRate = 0.1f;
    float m_globalTimer = 0.f;
    bool m_autoUpdate = true;
    int m_maxAgents = 1000;
    std::atomic<bool> m_isUpdating{false};
    std::mutex m_deferredMutationMutex;
    std::vector<std::string> m_deferredRemovals;
    bool m_deferredClear = false;

    // Stockage des BehaviorTrees
    std::unordered_map<std::string, BTNodePtr> m_behaviorTrees;

    // Stats
    AIStats m_stats;

    // Callbacks
    std::function<void(const AIInstance&)> m_onAgentAdded;
    std::function<void(const AIInstance&)> m_onAgentRemoved;
    std::function<void(const AIInstance&)> m_onAgentStateChanged;
    std::function<void(const std::string&, const std::string&)> m_onError;

    void updateInstance(AIInstance& instance, float dt);
    void updateBehaviorTree(AIInstance& instance, float dt);
    void updateGOAP(AIInstance& instance, float dt);
    void updateFormation(AIInstance& instance, float dt);
    void updateSensory(AIInstance& instance, float dt);
    void sortByPriority();
    void updateStats();
    std::string generateUniqueId();
    bool beginUpdate();
    void removeAIImmediately(const std::string& id);
    void finishUpdate();

public:
    AIManager();
    ~AIManager();

    // =========================================================
    // INITIALISATION
    // =========================================================
    void setEntityManager(EntityManager& em);
    void setEventBus(EventBus& bus);
    void setTimerManager(TimerManager& tm);
    void setLuaManager(LuaManager& lm);
    void setPathfinder(Pathfinder& pf);
    void setGlobalUpdateRate(float rate);
    void setAutoUpdate(bool enable);
    void setParallelUpdate(bool enable);
    void setMaxAgents(int max);

    // =========================================================
    // ACC�S AUX SOUS-SYST�MES
    // =========================================================
    GOAPPlanner& getGOAPPlanner();
    FormationManager& getFormationManager();
    SensorySystem& getSensorySystem();
    Pathfinder& getPathfinder();

    // =========================================================
    // CR�ATION D'INSTANCES IA
    // =========================================================
    std::string addBehaviorTree(const std::string& entityId, BTNodePtr tree, const std::string& name = "");
    std::string addGOAP(const std::string& entityId, const std::string& goalId = "", const std::string& name = "");
    std::string addFormation(const std::string& entityId, Formation* formation, const std::string& name = "");
    std::string addSimpleAI(const std::string& entityId, const std::string& name = "");
    std::string addLuaAI(const std::string& entityId, const std::string& luaScript, const std::string& name = "");
    std::string addCustomAI(const AIConfig& config);

    // =========================================================
    // SUPPRESSION D'INSTANCES
    // =========================================================
    void removeAI(const std::string& id);
    void removeAIByEntity(const std::string& entityId);
    void removeAll();
    void clear();

    // =========================================================
    // ACC�S AUX INSTANCES
    // =========================================================
    AIInstance* getAI(const std::string& id);
    AIInstance* getAIByEntity(const std::string& entityId);
    std::vector<AIInstance*> getAllAI();
    std::vector<AIInstance*> getAIByType(AIType type);
    std::vector<AIInstance*> getActiveAI();
    bool hasAI(const std::string& id) const;
    bool hasAIForEntity(const std::string& entityId) const;
    size_t getCount() const;

    // =========================================================
    // CONTR�LE DES INSTANCES
    // =========================================================
    void enableAI(const std::string& id, bool enable);
    void pauseAI(const std::string& id, bool pause);
    void setUpdateRate(const std::string& id, float rate);
    void setPriority(const std::string& id, int priority);

    // =========================================================
    // INT�GRATION ENTIT�S
    // =========================================================
    void syncEntityPositions();
    void syncEntityPosition(const std::string& entityId);
    void onEntityDestroyed(const std::string& entityId);

    // =========================================================
    // CR�ATION RAPIDE
    // =========================================================
    std::string createPatrolAI(const std::string& entityId, const std::vector<sf::Vector2f>& waypoints);
    std::string createChaseAI(const std::string& entityId, const std::string& targetEntityId);
    std::string createFleeAI(const std::string& entityId, const std::string& threatEntityId);
    std::string createGuardAI(const std::string& entityId, const sf::Vector2f& guardPoint, float radius);
    std::string createFormationAI(const std::string& entityId, const std::string& formationId);

    // =========================================================
    // MISE � JOUR
    // =========================================================
    void update(float dt);
    void updateNow();
    void updateSingle(const std::string& id, float dt);

    // =========================================================
    // �TAT
    // =========================================================
    bool isUpdating() const { return m_isUpdating.load(); }
    const AIStats& getStats() const { return m_stats; }
    void resetStats();

    // =========================================================
    // CALLBACKS
    // =========================================================
    void onAgentAdded(std::function<void(const AIInstance&)> cb) { m_onAgentAdded = cb; }
    void onAgentRemoved(std::function<void(const AIInstance&)> cb) { m_onAgentRemoved = cb; }
    void onAgentStateChanged(std::function<void(const AIInstance&)> cb) { m_onAgentStateChanged = cb; }
    void onError(std::function<void(const std::string&, const std::string&)> cb) { m_onError = cb; }

    // =========================================================
    // SAUVEGARDE JSON
    // =========================================================
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j);
    bool saveToFile(const std::string& path);
    bool loadFromFile(const std::string& path);
    bool saveStatsToFile(const std::string& path);
    bool loadStatsFromFile(const std::string& path);

    // =========================================================
    // SAUVEGARDE INI
    // =========================================================
    void toIni(CSimpleIniA& ini) const;
    bool fromIni(CSimpleIniA& ini);
    bool saveToIniFile(const std::string& path);
    bool loadFromIniFile(const std::string& path);

    // =========================================================
    // EXPORT/IMPORT LUA
    // =========================================================
    std::string exportToLua() const;
    bool importFromLua(const std::string& luaCode);
    bool saveToLuaFile(const std::string& path);
    bool loadFromLuaFile(const std::string& path);

    // =========================================================
    // DEBUG
    // =========================================================
    void printStats() const;
    void printAgents() const;
    void renderDebug(sf::RenderWindow& window);
    void setDebugEnabled(bool enabled);

    // =========================================================
    // UTILITAIRES
    // =========================================================
    void reset();
    void waitForPending();
};

} // namespace AI
} // namespace win