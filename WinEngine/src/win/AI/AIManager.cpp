// win/AI/AIManager.cpp
#include <win/AI/AIManager.hpp>
#include <chrono>
#include <fstream>
#include <algorithm>
#include <random>
#include <thread>
#include <win/Scripting/LuaManager.hpp>

namespace win {
namespace AI {

namespace {
thread_local bool s_formationsUpdatedThisTick = false;
}

// =========================================================
// AIConfig Serialization
// =========================================================

nlohmann::json AIConfig::toJson() const {
    nlohmann::json j;
    j["type"] = static_cast<int>(type);
    j["name"] = name;
    j["entityId"] = entityId;
    j["enabled"] = enabled;
    j["updateRate"] = updateRate;
    j["priority"] = priority;
    j["goapGoalId"] = goapGoalId;
    j["formationId"] = formationId;
    j["sensoryAgentId"] = sensoryAgentId;
    j["luaScript"] = luaScript;
    return j;
}

void AIConfig::fromJson(const nlohmann::json& j) {
    type = static_cast<AIType>(j.value("type", 0));
    name = j.value("name", "");
    entityId = j.value("entityId", "");
    enabled = j.value("enabled", true);
    updateRate = j.value("updateRate", 0.1f);
    priority = j.value("priority", 0);
    goapGoalId = j.value("goapGoalId", "");
    formationId = j.value("formationId", "");
    sensoryAgentId = j.value("sensoryAgentId", "");
    luaScript = j.value("luaScript", "");
}

void AIConfig::toIni(CSimpleIniA& ini, const std::string& section) const {
    ini.SetLongValue(section.c_str(), "type", static_cast<int>(type));
    ini.SetValue(section.c_str(), "name", name.c_str());
    ini.SetValue(section.c_str(), "entityId", entityId.c_str());
    ini.SetBoolValue(section.c_str(), "enabled", enabled);
    ini.SetDoubleValue(section.c_str(), "updateRate", updateRate);
    ini.SetLongValue(section.c_str(), "priority", priority);
    ini.SetValue(section.c_str(), "goapGoalId", goapGoalId.c_str());
    ini.SetValue(section.c_str(), "formationId", formationId.c_str());
    ini.SetValue(section.c_str(), "sensoryAgentId", sensoryAgentId.c_str());
    ini.SetValue(section.c_str(), "luaScript", luaScript.c_str());
}

void AIConfig::fromIni(CSimpleIniA& ini, const std::string& section) {
    type = static_cast<AIType>(ini.GetLongValue(section.c_str(), "type", 0));
    name = ini.GetValue(section.c_str(), "name", "");
    entityId = ini.GetValue(section.c_str(), "entityId", "");
    enabled = ini.GetBoolValue(section.c_str(), "enabled", true);
    updateRate = static_cast<float>(ini.GetDoubleValue(section.c_str(), "updateRate", 0.1));
    priority = static_cast<int>(ini.GetLongValue(section.c_str(), "priority", 0));
    goapGoalId = ini.GetValue(section.c_str(), "goapGoalId", "");
    formationId = ini.GetValue(section.c_str(), "formationId", "");
    sensoryAgentId = ini.GetValue(section.c_str(), "sensoryAgentId", "");
    luaScript = ini.GetValue(section.c_str(), "luaScript", "");
}

// =========================================================
// AIStats Implementation
// =========================================================

void AIStats::reset() {
    totalAgents = 0;
    activeAgents = 0;
    btAgents = 0;
    goapAgents = 0;
    formationAgents = 0;
    avgUpdateTime = 0.f;
    maxUpdateTime = 0.f;
    agentTypeCount.clear();
}

nlohmann::json AIStats::toJson() const {
    nlohmann::json j;
    j["totalAgents"] = totalAgents;
    j["activeAgents"] = activeAgents;
    j["btAgents"] = btAgents;
    j["goapAgents"] = goapAgents;
    j["formationAgents"] = formationAgents;
    j["avgUpdateTime"] = avgUpdateTime;
    j["maxUpdateTime"] = maxUpdateTime;
    j["agentTypeCount"] = agentTypeCount;
    return j;
}

void AIStats::fromJson(const nlohmann::json& j) {
    totalAgents = j.value("totalAgents", 0);
    activeAgents = j.value("activeAgents", 0);
    btAgents = j.value("btAgents", 0);
    goapAgents = j.value("goapAgents", 0);
    formationAgents = j.value("formationAgents", 0);
    avgUpdateTime = j.value("avgUpdateTime", 0.f);
    maxUpdateTime = j.value("maxUpdateTime", 0.f);
    if (j.contains("agentTypeCount")) {
        agentTypeCount = j["agentTypeCount"].get<std::unordered_map<std::string, int>>();
    }
}

void AIStats::toIni(CSimpleIniA& ini, const std::string& section) const {
    ini.SetLongValue(section.c_str(), "totalAgents", totalAgents);
    ini.SetLongValue(section.c_str(), "activeAgents", activeAgents);
    ini.SetLongValue(section.c_str(), "btAgents", btAgents);
    ini.SetLongValue(section.c_str(), "goapAgents", goapAgents);
    ini.SetLongValue(section.c_str(), "formationAgents", formationAgents);
    ini.SetDoubleValue(section.c_str(), "avgUpdateTime", avgUpdateTime);
    ini.SetDoubleValue(section.c_str(), "maxUpdateTime", maxUpdateTime);
}

void AIStats::fromIni(CSimpleIniA& ini, const std::string& section) {
    totalAgents = static_cast<int>(ini.GetLongValue(section.c_str(), "totalAgents", 0));
    activeAgents = static_cast<int>(ini.GetLongValue(section.c_str(), "activeAgents", 0));
    btAgents = static_cast<int>(ini.GetLongValue(section.c_str(), "btAgents", 0));
    goapAgents = static_cast<int>(ini.GetLongValue(section.c_str(), "goapAgents", 0));
    formationAgents = static_cast<int>(ini.GetLongValue(section.c_str(), "formationAgents", 0));
    avgUpdateTime = static_cast<float>(ini.GetDoubleValue(section.c_str(), "avgUpdateTime", 0.0));
    maxUpdateTime = static_cast<float>(ini.GetDoubleValue(section.c_str(), "maxUpdateTime", 0.0));
}

// =========================================================
// AIInstance Serialization
// =========================================================

nlohmann::json AIInstance::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["entityId"] = entityId;
    j["type"] = static_cast<int>(type);
    j["config"] = config.toJson();
    j["active"] = active;
    j["paused"] = paused;
    j["luaScriptName"] = luaScriptName;
    return j;
}

void AIInstance::fromJson(const nlohmann::json& j) {
    id = j.value("id", "");
    entityId = j.value("entityId", "");
    type = static_cast<AIType>(j.value("type", 0));
    if (j.contains("config")) config.fromJson(j["config"]);
    active = j.value("active", true);
    paused = j.value("paused", false);
    luaScriptName = j.value("luaScriptName", "");
}

// =========================================================
// AIManager Implementation
// =========================================================

AIManager::AIManager() {
    m_globalGOAPPlanner = std::make_unique<GOAPPlanner>();
    m_formationManager = std::make_unique<FormationManager>();
    m_sensorySystem = std::make_unique<SensorySystem>();
    WIN_LOG_INFO("AIManager initialized");
}

AIManager::~AIManager() {
    reset();
}

void AIManager::setEntityManager(EntityManager& em) {
    m_entityManager = &em;
    if (m_sensorySystem) m_sensorySystem->setEntityManager(em);
}

void AIManager::setEventBus(EventBus& bus) {
    m_eventBus = &bus;
    if (m_globalGOAPPlanner) m_globalGOAPPlanner->setEventBus(bus);
    if (m_sensorySystem) m_sensorySystem->setEventBus(bus);
}

void AIManager::setTimerManager(TimerManager& tm) {
    m_timerManager = &tm;
    if (m_globalGOAPPlanner) m_globalGOAPPlanner->setTimerManager(tm);
    if (m_sensorySystem) m_sensorySystem->setTimerManager(tm);
}

void AIManager::setLuaManager(LuaManager& lm) {
    m_luaManager = &lm;
}

void AIManager::setPathfinder(Pathfinder& pf) {
    m_pathfinder = &pf;
    if (m_formationManager) m_formationManager->setPathfinder(pf);
}

void AIManager::setGlobalUpdateRate(float rate) {
    m_globalUpdateRate = rate;
}

void AIManager::setAutoUpdate(bool enable) {
    m_autoUpdate = enable;
}

void AIManager::setParallelUpdate(bool enable) {
    (void)enable;
}

void AIManager::setMaxAgents(int max) {
    m_maxAgents = max;
}

GOAPPlanner& AIManager::getGOAPPlanner() {
    return *m_globalGOAPPlanner;
}

FormationManager& AIManager::getFormationManager() {
    return *m_formationManager;
}

SensorySystem& AIManager::getSensorySystem() {
    return *m_sensorySystem;
}

Pathfinder& AIManager::getPathfinder() {
    return *m_pathfinder;
}

std::string AIManager::generateUniqueId() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<> dis(0, 999999);
    return "ai_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(dis(gen));
}

// =========================================================
// CR�ATION D'INSTANCES IA
// =========================================================

std::string AIManager::addBehaviorTree(const std::string& entityId, BTNodePtr tree, const std::string& name) {
    std::unique_lock lock(m_mutex);

    if (static_cast<int>(m_instances.size()) >= m_maxAgents) {
        if (m_onError) m_onError("", "Max agents reached");
        return "";
    }

    std::string id = generateUniqueId();
    AIInstance instance;
    instance.id = id;
    instance.entityId = entityId;
    instance.type = AIType::BehaviorTree;
    instance.config.type = AIType::BehaviorTree;
    instance.config.name = name.empty() ? "BehaviorTree_" + id : name;
    instance.config.entityId = entityId;
    instance.config.updateRate = 0.1f;

    m_behaviorTrees[id] = std::move(tree);
    instance.behaviorTree = m_behaviorTrees[id].get();

    m_instances[id] = std::move(instance);
    if (!entityId.empty()) m_entityToAI[entityId] = id;
    m_updateOrder.push_back(id);

    sortByPriority();
    updateStats();

    if (m_onAgentAdded) m_onAgentAdded(m_instances[id]);
    WIN_LOG_INFO("BehaviorTree AI added: " + id + " for entity: " + entityId);
    return id;
}

std::string AIManager::addGOAP(const std::string& entityId, const std::string& goalId, const std::string& name) {
    std::unique_lock lock(m_mutex);

    if (static_cast<int>(m_instances.size()) >= m_maxAgents) {
        if (m_onError) m_onError("", "Max agents reached");
        return "";
    }

    std::string id = generateUniqueId();
    AIInstance instance;
    instance.id = id;
    instance.entityId = entityId;
    instance.type = AIType::GOAP;
    instance.goapPlanner = std::make_shared<GOAPPlanner>();
    if (m_eventBus) instance.goapPlanner->setEventBus(*m_eventBus);
    if (m_timerManager) instance.goapPlanner->setTimerManager(*m_timerManager);
    if (m_entityManager) {
        Entity* entity = m_entityManager->getPtr(entityId);
        if (entity) instance.goapPlanner->setEntity(*entity);
    }
    instance.config.type = AIType::GOAP;
    instance.config.name = name.empty() ? "GOAP_" + id : name;
    instance.config.entityId = entityId;
    instance.config.goapGoalId = goalId;

    m_instances[id] = std::move(instance);
    if (!entityId.empty()) m_entityToAI[entityId] = id;
    m_updateOrder.push_back(id);

    sortByPriority();
    updateStats();

    if (m_onAgentAdded) m_onAgentAdded(m_instances[id]);
    WIN_LOG_INFO("GOAP AI added: " + id + " for entity: " + entityId);
    return id;
}

std::string AIManager::addFormation(const std::string& entityId, Formation* formation, const std::string& name) {
    std::unique_lock lock(m_mutex);

    if (static_cast<int>(m_instances.size()) >= m_maxAgents) {
        if (m_onError) m_onError("", "Max agents reached");
        return "";
    }

    std::string id = generateUniqueId();
    AIInstance instance;
    instance.id = id;
    instance.entityId = entityId;
    instance.type = AIType::Formation;
    instance.formation = formation;
    instance.config.type = AIType::Formation;
    instance.config.name = name.empty() ? "Formation_" + id : name;
    instance.config.entityId = entityId;
    instance.config.formationId = formation ? formation->getId() : "";

    m_instances[id] = std::move(instance);
    if (!entityId.empty()) m_entityToAI[entityId] = id;
    m_updateOrder.push_back(id);

    sortByPriority();
    updateStats();

    if (m_onAgentAdded) m_onAgentAdded(m_instances[id]);
    WIN_LOG_INFO("Formation AI added: " + id + " for entity: " + entityId);
    return id;
}

std::string AIManager::addSimpleAI(const std::string& entityId, const std::string& name) {
    std::unique_lock lock(m_mutex);

    if (static_cast<int>(m_instances.size()) >= m_maxAgents) {
        if (m_onError) m_onError("", "Max agents reached");
        return "";
    }

    std::string id = generateUniqueId();
    AIInstance instance;
    instance.id = id;
    instance.entityId = entityId;
    instance.type = AIType::Simple;
    instance.config.type = AIType::Simple;
    instance.config.name = name.empty() ? "SimpleAI_" + id : name;
    instance.config.entityId = entityId;

    std::string sensoryId = "sensory_" + id;
    m_sensorySystem->addAgent(sensoryId);
    instance.sensoryAgent = m_sensorySystem->getAgent(sensoryId);
    if (instance.sensoryAgent && m_entityManager) {
        Entity* entity = m_entityManager->getPtr(entityId);
        if (entity) instance.sensoryAgent->setPosition(entity->getPosition());
    }
    instance.pathfinder = m_pathfinder;

    m_instances[id] = std::move(instance);
    if (!entityId.empty()) m_entityToAI[entityId] = id;
    m_updateOrder.push_back(id);

    sortByPriority();
    updateStats();

    if (m_onAgentAdded) m_onAgentAdded(m_instances[id]);
    WIN_LOG_INFO("Simple AI added: " + id + " for entity: " + entityId);
    return id;
}

std::string AIManager::addLuaAI(const std::string& entityId, const std::string& luaScript, const std::string& name) {
    std::unique_lock lock(m_mutex);

    if (static_cast<int>(m_instances.size()) >= m_maxAgents) {
        if (m_onError) m_onError("", "Max agents reached");
        return "";
    }

    std::string id = generateUniqueId();
    AIInstance instance;
    instance.id = id;
    instance.entityId = entityId;
    instance.type = AIType::Lua;
    instance.luaScriptName = luaScript;
    instance.config.type = AIType::Lua;
    instance.config.name = name.empty() ? "LuaAI_" + id : name;
    instance.config.entityId = entityId;
    instance.config.luaScript = luaScript;

    if (m_luaManager && !luaScript.empty()) {
        if (!m_luaManager->isLoaded(luaScript)) {
            std::string scriptPath = "scripts/" + luaScript + ".lua";
            m_luaManager->loadScript(luaScript, scriptPath);
        }
    }
    m_instances[id] = std::move(instance);
    if (!entityId.empty()) m_entityToAI[entityId] = id;
    m_updateOrder.push_back(id);

    sortByPriority();
    updateStats();

    if (m_onAgentAdded) m_onAgentAdded(m_instances[id]);
    WIN_LOG_INFO("Lua AI added: " + id + " for entity: " + entityId + " with script: " + luaScript);
    return id;
}

std::string AIManager::addCustomAI(const AIConfig& config) {
    std::unique_lock lock(m_mutex);

    if (static_cast<int>(m_instances.size()) >= m_maxAgents) {
        if (m_onError) m_onError("", "Max agents reached");
        return "";
    }

    std::string id = generateUniqueId();
    AIInstance instance;
    instance.id = id;
    instance.entityId = config.entityId;
    instance.type = config.type;
    instance.config = config;

    m_instances[id] = std::move(instance);
    if (!config.entityId.empty()) m_entityToAI[config.entityId] = id;
    m_updateOrder.push_back(id);

    sortByPriority();
    updateStats();

    if (m_onAgentAdded) m_onAgentAdded(m_instances[id]);
    WIN_LOG_INFO("Custom AI added: " + id);
    return id;
}

// =========================================================
// SUPPRESSION D'INSTANCES
// =========================================================

void AIManager::removeAI(const std::string& id) {
    removeAIImmediately(id);
}

void AIManager::removeAIImmediately(const std::string& id) {
    AIInstance removed;
    BTNodePtr removedTree;
    std::function<void(const AIInstance&)> removedCallback;
    std::string sensoryAgentId;
    bool wasRemoved = false;
    {
        std::unique_lock deferredLock(m_deferredMutationMutex);
        if (m_isUpdating.load()) {
            if (!m_deferredClear &&
                std::find(m_deferredRemovals.begin(), m_deferredRemovals.end(), id) ==
                    m_deferredRemovals.end()) {
                m_deferredRemovals.push_back(id);
            }
            return;
        }

        std::unique_lock lock(m_mutex);
        auto it = m_instances.find(id);
        if (it != m_instances.end()) {
            removed = std::move(it->second);
            removedCallback = m_onAgentRemoved;
            if (removed.sensoryAgent) sensoryAgentId = removed.sensoryAgent->getId();
            auto entityAI = m_entityToAI.find(removed.entityId);
            if (entityAI != m_entityToAI.end() && entityAI->second == id) {
                m_entityToAI.erase(entityAI);
                for (const auto& candidate : m_instances) {
                    if (candidate.first != id && candidate.second.entityId == removed.entityId) {
                        m_entityToAI[removed.entityId] = candidate.first;
                        break;
                    }
                }
            }
            auto treeIt = m_behaviorTrees.find(id);
            if (treeIt != m_behaviorTrees.end()) {
                removedTree = std::move(treeIt->second);
                removed.behaviorTree = removedTree.get();
                m_behaviorTrees.erase(treeIt);
            }
            m_instances.erase(it);
            m_updateOrder.erase(std::remove(m_updateOrder.begin(), m_updateOrder.end(), id), m_updateOrder.end());
            updateStats();
            wasRemoved = true;
        }
    }

    if (!wasRemoved) return;
    if (removedCallback) removedCallback(removed);
    if (m_sensorySystem && !sensoryAgentId.empty()) {
        m_sensorySystem->removeAgent(sensoryAgentId);
    }
    WIN_LOG_INFO("AI removed: " + id);
}

void AIManager::removeAIByEntity(const std::string& entityId) {
    std::string aiId;
    {
        std::shared_lock lock(m_mutex);
        auto it = m_entityToAI.find(entityId);
        if (it != m_entityToAI.end()) {
            aiId = it->second;
        }
    }
    if (!aiId.empty()) {
        removeAI(aiId);
    }
}

void AIManager::removeAll() {
    std::unique_lock deferredLock(m_deferredMutationMutex);
    if (m_isUpdating.load()) {
        m_deferredClear = true;
        m_deferredRemovals.clear();
        return;
    }

    std::unique_lock lock(m_mutex);
    if (m_sensorySystem) {
        for (const auto& [id, instance] : m_instances) {
            if (instance.sensoryAgent) {
                m_sensorySystem->removeAgent(instance.sensoryAgent->getId());
            }
        }
    }
    m_instances.clear();
    m_entityToAI.clear();
    m_behaviorTrees.clear();
    m_updateOrder.clear();
    updateStats();
    WIN_LOG_INFO("All AI removed");
}

bool AIManager::beginUpdate() {
    std::lock_guard deferredLock(m_deferredMutationMutex);
    if (m_isUpdating.load()) return false;
    m_isUpdating = true;
    return true;
}

void AIManager::finishUpdate() {
    std::vector<std::string> removals;
    bool clearAll = false;
    {
        std::lock_guard deferredLock(m_deferredMutationMutex);
        m_isUpdating = false;
        removals.swap(m_deferredRemovals);
        clearAll = m_deferredClear;
        m_deferredClear = false;
    }

    s_formationsUpdatedThisTick = false;
    if (clearAll) {
        removeAll();
        return;
    }
    for (const auto& id : removals) {
        removeAIImmediately(id);
    }
}

void AIManager::clear() {
    removeAll();
}

// =========================================================
// ACC�S AUX INSTANCES
// =========================================================

AIInstance* AIManager::getAI(const std::string& id) {
    std::shared_lock lock(m_mutex);
    auto it = m_instances.find(id);
    return it != m_instances.end() ? &it->second : nullptr;
}

AIInstance* AIManager::getAIByEntity(const std::string& entityId) {
    std::shared_lock lock(m_mutex);
    auto it = m_entityToAI.find(entityId);
    if (it != m_entityToAI.end()) {
        auto ait = m_instances.find(it->second);
        return ait != m_instances.end() ? &ait->second : nullptr;
    }
    return nullptr;
}

std::vector<AIInstance*> AIManager::getAllAI() {
    std::shared_lock lock(m_mutex);
    std::vector<AIInstance*> result;
    for (auto& [id, instance] : m_instances) {
        result.push_back(&instance);
    }
    return result;
}

std::vector<AIInstance*> AIManager::getAIByType(AIType type) {
    std::shared_lock lock(m_mutex);
    std::vector<AIInstance*> result;
    for (auto& [id, instance] : m_instances) {
        if (instance.type == type) result.push_back(&instance);
    }
    return result;
}

std::vector<AIInstance*> AIManager::getActiveAI() {
    std::shared_lock lock(m_mutex);
    std::vector<AIInstance*> result;
    for (auto& [id, instance] : m_instances) {
        if (instance.active && !instance.paused) result.push_back(&instance);
    }
    return result;
}

bool AIManager::hasAI(const std::string& id) const {
    std::shared_lock lock(m_mutex);
    return m_instances.find(id) != m_instances.end();
}

bool AIManager::hasAIForEntity(const std::string& entityId) const {
    std::shared_lock lock(m_mutex);
    return m_entityToAI.find(entityId) != m_entityToAI.end();
}

size_t AIManager::getCount() const {
    std::shared_lock lock(m_mutex);
    return m_instances.size();
}

// =========================================================
// CONTR�LE DES INSTANCES
// =========================================================

void AIManager::enableAI(const std::string& id, bool enable) {
    std::unique_lock lock(m_mutex);
    auto it = m_instances.find(id);
    if (it != m_instances.end()) {
        it->second.active = enable;
        if (!enable && it->second.sensoryAgent) {
            it->second.sensoryAgent->setActive(false);
        }
        updateStats();
        if (m_onAgentStateChanged) m_onAgentStateChanged(it->second);
        WIN_LOG_DEBUG("AI " + id + " enabled: " + (enable ? "true" : "false"));
    }
}

void AIManager::pauseAI(const std::string& id, bool pause) {
    std::unique_lock lock(m_mutex);
    auto it = m_instances.find(id);
    if (it != m_instances.end()) {
        it->second.paused = pause;
        if (m_onAgentStateChanged) m_onAgentStateChanged(it->second);
    }
}

void AIManager::setUpdateRate(const std::string& id, float rate) {
    std::unique_lock lock(m_mutex);
    auto it = m_instances.find(id);
    if (it != m_instances.end()) {
        it->second.config.updateRate = rate;
    }
}

void AIManager::setPriority(const std::string& id, int priority) {
    std::unique_lock lock(m_mutex);
    auto it = m_instances.find(id);
    if (it != m_instances.end()) {
        it->second.config.priority = priority;
        sortByPriority();
    }
}

// =========================================================
// INT�GRATION ENTIT�S
// =========================================================

void AIManager::syncEntityPositions() {
    if (!m_entityManager) return;

    std::shared_lock lock(m_mutex);
    for (auto& [entityId, aiId] : m_entityToAI) {
        Entity* entity = m_entityManager->getPtr(entityId);
        if (entity) {
            auto it = m_instances.find(aiId);
            if (it != m_instances.end() && it->second.sensoryAgent) {
                it->second.sensoryAgent->setPosition(entity->getPosition());
                it->second.sensoryAgent->setRotation(entity->getRotation());
            }
        }
    }
}

void AIManager::syncEntityPosition(const std::string& entityId) {
    if (!m_entityManager) return;

    std::shared_lock lock(m_mutex);
    auto it = m_entityToAI.find(entityId);
    if (it != m_entityToAI.end()) {
        Entity* entity = m_entityManager->getPtr(entityId);
        if (entity) {
            auto ait = m_instances.find(it->second);
            if (ait != m_instances.end() && ait->second.sensoryAgent) {
                ait->second.sensoryAgent->setPosition(entity->getPosition());
                ait->second.sensoryAgent->setRotation(entity->getRotation());
            }
        }
    }
}

void AIManager::onEntityDestroyed(const std::string& entityId) {
    removeAIByEntity(entityId);
}

// =========================================================
// CR�ATION RAPIDE
// =========================================================

std::string AIManager::createPatrolAI(const std::string& entityId, const std::vector<sf::Vector2f>& waypoints) {
    auto sequence = std::make_unique<BTSequence>("PatrolSequence");

    for (const auto& wp : waypoints) {
        auto moveAction = std::make_unique<BTAction>("MoveTo",
            [this, wp](BTContext& ctx) -> BTStatus {
                Entity* entity = m_entityManager ? m_entityManager->getPtr(ctx.debugName) : nullptr;
                if (!entity) return BTStatus::Failure;

                sf::Vector2f pos = entity->getPosition();
                sf::Vector2f delta = wp - pos;
                float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);

                if (distance < 10.f) {
                    entity->setVelocity({0, 0});
                    return BTStatus::Success;
                }

                sf::Vector2f direction = delta / distance;
                float speed = entity->getSpeed();
                entity->setVelocity(direction * speed);
                return BTStatus::Running;
            });
        moveAction->setName("MoveTo_" + std::to_string(wp.x));
        sequence->add(std::move(moveAction));
    }

    auto waitAction = std::make_unique<BTWait>(1.f, "WaitAtWaypoint");
    sequence->add(std::move(waitAction));

    auto repeater = std::make_unique<BTRepeater>(std::move(sequence), -1, "PatrolRepeater");

    return addBehaviorTree(entityId, std::move(repeater), "PatrolAI");
}

std::string AIManager::createChaseAI(const std::string& entityId, const std::string& targetEntityId) {
    auto chaseAction = std::make_unique<BTAction>("Chase",
        [this, targetEntityId](BTContext& ctx) -> BTStatus {
            Entity* entity = m_entityManager ? m_entityManager->getPtr(ctx.debugName) : nullptr;
            Entity* target = m_entityManager ? m_entityManager->getPtr(targetEntityId) : nullptr;

            if (!entity || !target) return BTStatus::Failure;

            sf::Vector2f delta = target->getPosition() - entity->getPosition();
            float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);

            if (distance < 50.f) {
                entity->setVelocity({0, 0});
                return BTStatus::Success;
            }

            sf::Vector2f direction = delta / distance;
            float speed = entity->getSpeed();
            entity->setVelocity(direction * speed);
            return BTStatus::Running;
        });
    chaseAction->setName("ChaseAction");

    auto sequence = std::make_unique<BTSequence>("ChaseSequence");
    sequence->add(std::move(chaseAction));

    return addBehaviorTree(entityId, std::move(sequence), "ChaseAI");
}

std::string AIManager::createFleeAI(const std::string& entityId, const std::string& threatEntityId) {
    auto fleeAction = std::make_unique<BTAction>("Flee",
        [this, threatEntityId](BTContext& ctx) -> BTStatus {
            Entity* entity = m_entityManager ? m_entityManager->getPtr(ctx.debugName) : nullptr;
            Entity* threat = m_entityManager ? m_entityManager->getPtr(threatEntityId) : nullptr;

            if (!entity || !threat) return BTStatus::Failure;

            sf::Vector2f delta = entity->getPosition() - threat->getPosition();
            float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);

            if (distance > 300.f) {
                entity->setVelocity({0, 0});
                return BTStatus::Success;
            }

            sf::Vector2f direction = (distance > 1e-4f) ? (delta / distance) : sf::Vector2f{1.f, 0.f};
            float speed = entity->getSpeed() * 1.2f;
            entity->setVelocity(direction * speed);
            return BTStatus::Running;
        });
    fleeAction->setName("FleeAction");

    auto sequence = std::make_unique<BTSequence>("FleeSequence");
    sequence->add(std::move(fleeAction));

    return addBehaviorTree(entityId, std::move(sequence), "FleeAI");
}

std::string AIManager::createGuardAI(const std::string& entityId, const sf::Vector2f& guardPoint, float radius) {
    auto guardAction = std::make_unique<BTAction>("Guard",
        [this, guardPoint, radius](BTContext& ctx) -> BTStatus {
            Entity* entity = m_entityManager ? m_entityManager->getPtr(ctx.debugName) : nullptr;
            if (!entity) return BTStatus::Failure;

            sf::Vector2f delta = guardPoint - entity->getPosition();
            float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);

            if (distance < radius) {
                entity->setVelocity({0, 0});
                return BTStatus::Success;
            }

            sf::Vector2f direction = (distance > 1e-4f) ? (delta / distance) : sf::Vector2f{0.f, 0.f};
            float speed = entity->getSpeed();
            entity->setVelocity(direction * speed);
            return BTStatus::Running;
        });
    guardAction->setName("GuardAction");

    auto sequence = std::make_unique<BTSequence>("GuardSequence");
    sequence->add(std::move(guardAction));

    return addBehaviorTree(entityId, std::move(sequence), "GuardAI");
}

std::string AIManager::createFormationAI(const std::string& entityId, const std::string& formationId) {
    Formation* formation = m_formationManager->getFormation(formationId);
    if (!formation) {
        if (m_onError) m_onError("", "Formation not found: " + formationId);
        return "";
    }
    return addFormation(entityId, formation, "FormationAI");
}

// =========================================================
// MISE � JOUR
// =========================================================

void AIManager::sortByPriority() {
    std::sort(m_updateOrder.begin(), m_updateOrder.end(),
        [this](const std::string& a, const std::string& b) {
            auto itA = m_instances.find(a);
            auto itB = m_instances.find(b);
            if (itA == m_instances.end() || itB == m_instances.end()) return false;
            return itA->second.config.priority > itB->second.config.priority;
        });
}

void AIManager::updateInstance(AIInstance& instance, float dt) {
    if (!instance.active || instance.paused) return;

    auto startTime = std::chrono::steady_clock::now();

    switch (instance.type) {
        case AIType::BehaviorTree:
            updateBehaviorTree(instance, dt);
            break;
        case AIType::GOAP:
            updateGOAP(instance, dt);
            break;
        case AIType::Formation:
            updateFormation(instance, dt);
            break;
        case AIType::Simple:
            updateSensory(instance, dt);
            break;
        case AIType::Lua:
            break;
        default:
            break;
    }

    if (instance.onUpdate) instance.onUpdate(instance);

    auto endTime = std::chrono::steady_clock::now();
    instance.lastUpdateTime = std::chrono::duration<float>(endTime - startTime).count();
}

void AIManager::updateBehaviorTree(AIInstance& instance, float dt) {
    if (!instance.behaviorTree) return;

    BTContext& ctx = instance.btContext;
    ctx.deltaTime = dt;
    ctx.tickCount++;
    ctx.debugName = instance.entityId;

    if (m_entityManager) {
        Entity* entity = m_entityManager->getPtr(instance.entityId);
        if (entity) {
            ctx.blackboard.set("position", entity->getPosition());
            ctx.blackboard.set("velocity", entity->getVelocity());

            auto* healthComp = entity->getHealth();
            if (healthComp) {
                ctx.blackboard.set("health", healthComp->health);
            }
            ctx.blackboard.set("isDead", entity->isDead());
        }
    }

    instance.behaviorTree->tick(ctx);
}

void AIManager::updateGOAP(AIInstance& instance, float dt) {
    if (!instance.goapPlanner) return;

    if (m_entityManager) {
        Entity* entity = m_entityManager->getPtr(instance.entityId);
        if (entity) {
            instance.goapPlanner->setBool("isDead", entity->isDead());

            auto* healthComp = entity->getHealth();
            if (healthComp) {
                instance.goapPlanner->setFloat("health", healthComp->health);
                float hpPct = (healthComp->maxHealth > 0.f) ? (healthComp->health / healthComp->maxHealth) : 0.f;
                instance.goapPlanner->setFloat("healthPercent", hpPct);
            }

            auto* manaComp = entity->getMana();
            if (manaComp) {
                instance.goapPlanner->setFloat("mana", manaComp->mana);
                float mpPct = (manaComp->maxMana > 0.f) ? (manaComp->mana / manaComp->maxMana) : 0.f;
                instance.goapPlanner->setFloat("manaPercent", mpPct);
            }
        }
    }

    instance.goapPlanner->update(dt);
}

void AIManager::updateFormation(AIInstance& instance, float dt) {
    if (s_formationsUpdatedThisTick) return;
    if (instance.formation && m_formationManager) {
        instance.formation->update(dt);
    }
}

void AIManager::updateSensory(AIInstance& instance, float dt) {
    if (instance.sensoryAgent && m_sensorySystem) {
        instance.sensoryAgent->updateInternalStates(dt);
        instance.sensoryAgent->updateMemory(dt);
    }
}

void AIManager::update(float dt) {
    if (!m_autoUpdate) return;

    m_globalTimer += dt;
    if (m_globalTimer >= m_globalUpdateRate) {
        float elapsed = m_globalTimer;
        m_globalTimer = 0.f;

        if (!beginUpdate()) return;
        try {
            if (m_sensorySystem) m_sensorySystem->updateNow();
            s_formationsUpdatedThisTick = (m_formationManager != nullptr);
            if (m_formationManager) m_formationManager->update(elapsed);

            auto startTime = std::chrono::steady_clock::now();
            std::shared_lock lock(m_mutex);
            std::vector<std::string> orderCopy = m_updateOrder;
            lock.unlock();

            for (const auto& id : orderCopy) {
                auto it = m_instances.find(id);
                if (it != m_instances.end()) {
                    updateInstance(it->second, elapsed);
                }
            }

            auto endTime = std::chrono::steady_clock::now();
            float updateTime = std::chrono::duration<float>(endTime - startTime).count();
            m_stats.avgUpdateTime = m_stats.avgUpdateTime * 0.95f + updateTime * 0.05f;
            if (updateTime > m_stats.maxUpdateTime) m_stats.maxUpdateTime = updateTime;
        } catch (...) {
            finishUpdate();
            throw;
        }
        finishUpdate();
    }
}

void AIManager::updateNow() {
    if (!beginUpdate()) return;

    try {
        if (m_sensorySystem) m_sensorySystem->updateNow();
        float dt = (m_globalUpdateRate > 0.f) ? m_globalUpdateRate : (1.f / 60.f);
        s_formationsUpdatedThisTick = (m_formationManager != nullptr);
        if (m_formationManager) m_formationManager->update(dt);

        auto startTime = std::chrono::steady_clock::now();

        std::shared_lock lock(m_mutex);
        std::vector<std::string> orderCopy = m_updateOrder;
        lock.unlock();

        for (const auto& id : orderCopy) {
            auto it = m_instances.find(id);
            if (it != m_instances.end()) {
                updateInstance(it->second, dt);
            }
        }

        auto endTime = std::chrono::steady_clock::now();
        float updateTime = std::chrono::duration<float>(endTime - startTime).count();

        m_stats.avgUpdateTime = m_stats.avgUpdateTime * 0.95f + updateTime * 0.05f;
        if (updateTime > m_stats.maxUpdateTime) m_stats.maxUpdateTime = updateTime;
    } catch (...) {
        finishUpdate();
        throw;
    }
    finishUpdate();
}

void AIManager::updateSingle(const std::string& id, float dt) {
    if (!beginUpdate()) return;
    try {
        AIInstance* inst = nullptr;
        {
            std::shared_lock lock(m_mutex);
            auto it = m_instances.find(id);
            if (it != m_instances.end()) {
                inst = &it->second;
            }
        }
        if (inst) {
            updateInstance(*inst, dt);
        }
    } catch (...) {
        finishUpdate();
        throw;
    }
    finishUpdate();
}

// =========================================================
// STATISTIQUES
// =========================================================

void AIManager::updateStats() {
    m_stats.reset();

    for (auto& [id, instance] : m_instances) {
        m_stats.totalAgents++;
        if (instance.active && !instance.paused) m_stats.activeAgents++;

        switch (instance.type) {
            case AIType::BehaviorTree: m_stats.btAgents++; m_stats.agentTypeCount["BehaviorTree"]++; break;
            case AIType::GOAP: m_stats.goapAgents++; m_stats.agentTypeCount["GOAP"]++; break;
            case AIType::Formation: m_stats.formationAgents++; m_stats.agentTypeCount["Formation"]++; break;
            case AIType::Simple: m_stats.agentTypeCount["Simple"]++; break;
            case AIType::Lua: m_stats.agentTypeCount["Lua"]++; break;
            default: m_stats.agentTypeCount["Other"]++; break;
        }
    }
}

void AIManager::resetStats() {
    m_stats.reset();
    updateStats();
}

// =========================================================
// SAUVEGARDE JSON
// =========================================================

nlohmann::json AIManager::toJson() const {
    std::shared_lock lock(m_mutex);
    nlohmann::json j;
    j["config"]["globalUpdateRate"] = m_globalUpdateRate;
    j["config"]["autoUpdate"] = m_autoUpdate;
    j["config"]["maxAgents"] = m_maxAgents;
    j["stats"] = m_stats.toJson();

    for (const auto& [id, instance] : m_instances) {
        j["instances"][id] = instance.toJson();
    }

    return j;
}

bool AIManager::fromJson(const nlohmann::json& j) {
    std::unique_lock lock(m_mutex);
    try {
        if (j.contains("config")) {
            m_globalUpdateRate = j["config"].value("globalUpdateRate", 0.1f);
            m_autoUpdate = j["config"].value("autoUpdate", true);
            m_maxAgents = j["config"].value("maxAgents", 1000);
        }

        if (j.contains("stats")) m_stats.fromJson(j["stats"]);

        if (j.contains("instances")) {
            m_instances.clear();
            m_entityToAI.clear();
            m_updateOrder.clear();

            for (auto& [id, instanceJson] : j["instances"].items()) {
                AIInstance instance;
                instance.fromJson(instanceJson);
                m_instances[id] = std::move(instance);
                if (!instance.entityId.empty()) m_entityToAI[instance.entityId] = id;
                m_updateOrder.push_back(id);
            }
            sortByPriority();
            updateStats();
        }

        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError("", std::string("Failed to deserialize: ") + e.what());
        return false;
    }
}

bool AIManager::saveToFile(const std::string& path) {
    try {
        std::ofstream file(path);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        WIN_LOG_INFO("AIManager saved to " + path);
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError("", std::string("Failed to save: ") + e.what());
        return false;
    }
}

bool AIManager::loadFromFile(const std::string& path) {
    try {
        std::ifstream file(path);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        return fromJson(j);
    } catch (const std::exception& e) {
        if (m_onError) m_onError("", std::string("Failed to load: ") + e.what());
        return false;
    }
}

bool AIManager::saveStatsToFile(const std::string& path) {
    try {
        std::ofstream file(path);
        if (!file.is_open()) return false;
        file << m_stats.toJson().dump(4);
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError("", std::string("Failed to save stats: ") + e.what());
        return false;
    }
}

bool AIManager::loadStatsFromFile(const std::string& path) {
    try {
        std::ifstream file(path);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        m_stats.fromJson(j);
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError("", std::string("Failed to load stats: ") + e.what());
        return false;
    }
}

// =========================================================
// SAUVEGARDE INI
// =========================================================

void AIManager::toIni(CSimpleIniA& ini) const {
    std::shared_lock lock(m_mutex);

    ini.SetDoubleValue("AIManager", "globalUpdateRate", m_globalUpdateRate);
    ini.SetBoolValue("AIManager", "autoUpdate", m_autoUpdate);
    ini.SetLongValue("AIManager", "maxAgents", m_maxAgents);

    m_stats.toIni(ini, "AIStats");

    int idx = 0;
    for (const auto& [id, instance] : m_instances) {
        std::string section = "AIInstance_" + std::to_string(idx);
        ini.SetValue(section.c_str(), "id", id.c_str());
        ini.SetValue(section.c_str(), "entityId", instance.entityId.c_str());
        ini.SetLongValue(section.c_str(), "type", static_cast<int>(instance.type));
        ini.SetBoolValue(section.c_str(), "active", instance.active);
        ini.SetBoolValue(section.c_str(), "paused", instance.paused);
        instance.config.toIni(ini, section + "_config");
        idx++;
    }
    ini.SetLongValue("AIManager", "instanceCount", idx);
}

bool AIManager::fromIni(CSimpleIniA& ini) {
    std::unique_lock lock(m_mutex);
    try {
        m_globalUpdateRate = static_cast<float>(ini.GetDoubleValue("AIManager", "globalUpdateRate", 0.1));
        m_autoUpdate = ini.GetBoolValue("AIManager", "autoUpdate", true);
        m_maxAgents = static_cast<int>(ini.GetLongValue("AIManager", "maxAgents", 1000));

        m_stats.fromIni(ini, "AIStats");

        m_instances.clear();
        m_entityToAI.clear();
        m_updateOrder.clear();

        int instanceCount = static_cast<int>(ini.GetLongValue("AIManager", "instanceCount", 0));
        for (int i = 0; i < instanceCount; i++) {
            std::string section = "AIInstance_" + std::to_string(i);
            std::string id = ini.GetValue(section.c_str(), "id", "");
            std::string entityId = ini.GetValue(section.c_str(), "entityId", "");
            AIType type = static_cast<AIType>(ini.GetLongValue(section.c_str(), "type", 0));
            bool active = ini.GetBoolValue(section.c_str(), "active", true);
            bool paused = ini.GetBoolValue(section.c_str(), "paused", false);

            AIInstance instance;
            instance.id = id;
            instance.entityId = entityId;
            instance.type = type;
            instance.active = active;
            instance.paused = paused;
            instance.config.fromIni(ini, section + "_config");

            m_instances[id] = std::move(instance);
            if (!entityId.empty()) m_entityToAI[entityId] = id;
            m_updateOrder.push_back(id);
        }

        sortByPriority();
        updateStats();

        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError("", std::string("Failed to deserialize INI: ") + e.what());
        return false;
    }
}

bool AIManager::saveToIniFile(const std::string& path) {
    CSimpleIniA ini;
    ini.SetUnicode();
    toIni(ini);
    return ini.SaveFile(path.c_str()) >= 0;
}

bool AIManager::loadFromIniFile(const std::string& path) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (ini.LoadFile(path.c_str()) < 0) return false;
    return fromIni(ini);
}

// =========================================================
// EXPORT/IMPORT LUA
// =========================================================

std::string AIManager::exportToLua() const {
    std::shared_lock lock(m_mutex);
    std::stringstream ss;

    ss << "-- WinEngine AI Manager Export\n";
    ss << "local AIManager = {}\n\n";
    ss << "AIManager.config = {\n";
    ss << "    globalUpdateRate = " << m_globalUpdateRate << ",\n";
    ss << "    autoUpdate = " << (m_autoUpdate ? "true" : "false") << ",\n";
    ss << "    maxAgents = " << m_maxAgents << "\n";
    ss << "}\n\n";

    ss << "AIManager.agents = {\n";
    for (const auto& [id, instance] : m_instances) {
        ss << "    ['" << id << "'] = {\n";
        ss << "        entityId = '" << instance.entityId << "',\n";
        ss << "        type = " << static_cast<int>(instance.type) << ",\n";
        ss << "        active = " << (instance.active ? "true" : "false") << ",\n";
        ss << "        name = '" << instance.config.name << "',\n";
        if (!instance.luaScriptName.empty()) {
            ss << "        luaScript = '" << instance.luaScriptName << "',\n";
        }
        ss << "    },\n";
    }
    ss << "}\n\n";

    ss << "return AIManager\n";

    return ss.str();
}

bool AIManager::importFromLua(const std::string& luaCode) {
    if (!m_luaManager) {
        if (m_onError) m_onError("", "LuaManager not set");
        return false;
    }

    try {
        auto& lua = m_luaManager->getGlobalState();
        lua.script(luaCode);

        sol::table aiTable = lua["AIManager"];
        if (aiTable.valid()) {
            sol::table config = aiTable["config"];
            if (config.valid()) {
                m_globalUpdateRate = config.get_or("globalUpdateRate", 0.1f);
                m_autoUpdate = config.get_or("autoUpdate", true);
                m_maxAgents = config.get_or("maxAgents", 1000);
            }

            sol::table agents = aiTable["agents"];
            if (agents.valid()) {
                for (const auto& pair : agents) {
                    sol::table agent = pair.second;
                    std::string entityId = agent.get_or<std::string>("entityId", "");
                    std::string luaScript = agent.get_or<std::string>("luaScript", "");
                    std::string name = agent.get_or<std::string>("name", "");

                    if (!luaScript.empty()) {
                        addLuaAI(entityId, luaScript, name);
                    }
                }
            }
        }

        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError("", std::string("Failed to import Lua: ") + e.what());
        return false;
    }
}

bool AIManager::saveToLuaFile(const std::string& path) {
    try {
        std::ofstream file(path);
        if (!file.is_open()) return false;
        file << exportToLua();
        WIN_LOG_INFO("AIManager saved to Lua file: " + path);
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError("", std::string("Failed to save Lua: ") + e.what());
        return false;
    }
}

bool AIManager::loadFromLuaFile(const std::string& path) {
    try {
        std::ifstream file(path);
        if (!file.is_open()) return false;
        std::stringstream ss;
        ss << file.rdbuf();
        return importFromLua(ss.str());
    } catch (const std::exception& e) {
        if (m_onError) m_onError("", std::string("Failed to load Lua: ") + e.what());
        return false;
    }
}

// =========================================================
// DEBUG
// =========================================================

void AIManager::printStats() const {
    WIN_LOG_INFO("=== AI Manager Stats ===");
    WIN_LOG_INFO("Total Agents: " + std::to_string(m_stats.totalAgents));
    WIN_LOG_INFO("Active Agents: " + std::to_string(m_stats.activeAgents));
    WIN_LOG_INFO("BehaviorTree: " + std::to_string(m_stats.btAgents));
    WIN_LOG_INFO("GOAP: " + std::to_string(m_stats.goapAgents));
    WIN_LOG_INFO("Formation: " + std::to_string(m_stats.formationAgents));
    WIN_LOG_INFO("Avg Update Time: " + std::to_string(m_stats.avgUpdateTime * 1000.f) + "ms");
    WIN_LOG_INFO("Max Update Time: " + std::to_string(m_stats.maxUpdateTime * 1000.f) + "ms");
    WIN_LOG_INFO("Auto Update: " + std::string(m_autoUpdate ? "Yes" : "No"));
    WIN_LOG_INFO("Global Update Rate: " + std::to_string(m_globalUpdateRate) + "s");
    WIN_LOG_INFO("=======================");
}

void AIManager::printAgents() const {
    std::shared_lock lock(m_mutex);
    WIN_LOG_INFO("\n=== AI Agents ===");
    for (const auto& [id, instance] : m_instances) {
        std::string typeStr;
        switch (instance.type) {
            case AIType::BehaviorTree: typeStr = "BT"; break;
            case AIType::GOAP: typeStr = "GOAP"; break;
            case AIType::Formation: typeStr = "Formation"; break;
            case AIType::Simple: typeStr = "Simple"; break;
            case AIType::Lua: typeStr = "Lua"; break;
            default: typeStr = "Custom"; break;
        }
        WIN_LOG_INFO("  - " + id + " (" + typeStr + ")");
        WIN_LOG_INFO("    Entity: " + instance.entityId);
        WIN_LOG_INFO("    Active: " + std::string(instance.active ? "Yes" : "No"));
        WIN_LOG_INFO("    Paused: " + std::string(instance.paused ? "Yes" : "No"));
        WIN_LOG_INFO("    Priority: " + std::to_string(instance.config.priority));
        if (!instance.luaScriptName.empty()) {
            WIN_LOG_INFO("    Lua Script: " + instance.luaScriptName);
        }
    }
    WIN_LOG_INFO("==============");
}

void AIManager::renderDebug(sf::RenderWindow& window) {
    if (m_sensorySystem) m_sensorySystem->renderDebug(window);
    if (m_formationManager) m_formationManager->renderDebug(window);
}

void AIManager::setDebugEnabled(bool enabled) {
    if (m_sensorySystem) m_sensorySystem->setDebugEnabled(enabled);
}

// =========================================================
// UTILITAIRES
// =========================================================

void AIManager::reset() {
    std::unique_lock lock(m_mutex);
    m_instances.clear();
    m_entityToAI.clear();
    m_behaviorTrees.clear();
    m_updateOrder.clear();
    if (m_globalGOAPPlanner) m_globalGOAPPlanner->reset();
    if (m_formationManager) m_formationManager->clear();
    if (m_sensorySystem) m_sensorySystem->reset();
    m_stats.reset();
    m_globalTimer = 0.f;
    m_isUpdating = false;
}

void AIManager::waitForPending() {
    while (m_isUpdating.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

} // namespace AI
} // namespace win