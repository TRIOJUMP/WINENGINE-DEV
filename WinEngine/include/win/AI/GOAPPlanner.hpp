// win/AI/GOAPPlanner.hpp
#pragma once
#include <win/AI/BehaviorTree.hpp>
#include <win/Utils/EventBus.hpp>
#include <win/Core/TimerManager.hpp>
#include <win/Utils/Logger.hpp>
#include <win/Entity/Entity.hpp>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <queue>
#include <set>
#include <optional>
#include <mutex>
#include <shared_mutex>
#include <chrono>
#include <random>
#include <future>
#include <condition_variable>
#include <memory>

namespace win {
namespace AI {

// Forward declarations
struct GOAPAction;
struct GOAPGoal;
struct WorldState;
using GOAPActionPtr = std::shared_ptr<GOAPAction>;
using GOAPGoalPtr = std::shared_ptr<GOAPGoal>;

// =========================================================
// ÉTAT DU MONDE
// =========================================================
struct WorldState {
    std::unordered_map<std::string, bool> bools;
    std::unordered_map<std::string, float> floats;
    std::unordered_map<std::string, int> ints;
    uint32_t version = 0;

    void set(const std::string& key, bool value);
    void set(const std::string& key, float value);
    void set(const std::string& key, int value);
    bool getBool(const std::string& key, bool def = false) const;
    float getFloat(const std::string& key, float def = 0.f) const;
    int getInt(const std::string& key, int def = 0) const;
    bool has(const std::string& key) const;
    void remove(const std::string& key);
    void clear();
    void fromBlackboard(Blackboard& bb);
    void toBlackboard(Blackboard& bb) const;

    struct Diff {
        std::vector<std::pair<std::string, bool>> boolChanges;
        std::vector<std::pair<std::string, float>> floatChanges;
        std::vector<std::pair<std::string, int>> intChanges;
    };
    Diff diff(const WorldState& other) const;
    void applyDiff(const Diff& diff);

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);

    bool operator==(const WorldState& other) const;
    size_t hash() const;
};

// =========================================================
// TYPES D'ACTIONS
// =========================================================
enum class GOAPActionType { Atomic, Composite, Conditional, Parallel, Loop };
enum class GOAPActionStatus { Pending, Running, Success, Failure, Aborted };

// =========================================================
// ACTION GOAP
// =========================================================
struct GOAPAction {
    std::string id;
    std::string name;
    std::string category;
    GOAPActionType actionType = GOAPActionType::Atomic;

    // Coûts
    float baseCost = 1.f;
    float currentCost = 1.f;
    std::function<float(const WorldState&)> dynamicCostFunc;
    std::function<float(const WorldState&)> costModifierFunc;

    float duration = 0.f;
    int priorityValue = 0;
    bool isInterruptible = true;
    bool isConcurrent = false;

    // Préconditions et effets
    WorldState preconditions;
    WorldState effects;
    WorldState negativePreconditions;

    // Effets probabilistes
    struct ProbabilisticEffect {
        WorldState effect;
        float probability = 1.f;
    };
    std::vector<ProbabilisticEffect> probabilisticEffects;

    // Effets conditionnels
    struct ConditionalEffect {
        std::function<bool(const WorldState&)> condition;
        WorldState effect;
    };
    std::vector<ConditionalEffect> conditionalEffects;

    // Callbacks
    std::function<bool(const WorldState&)> validatorFunc;
    std::function<void()> startCallback;
    std::function<void(float)> updateCallback;
    std::function<void(GOAPActionStatus)> completeCallback;
    std::function<void()> abortCallback;
    std::function<void(const WorldState&, WorldState&)> customEffectFunc;
    std::function<bool()> interruptCondition;

    // Sous-actions
    std::vector<GOAPActionPtr> subActions;
    std::function<void(std::vector<GOAPActionPtr>&)> subActionGenerator;
    size_t currentSubActionIdx = 0;

    // BehaviorTree associé (pointeur unique)
    std::unique_ptr<BTNode> behaviorTree;

    // Métriques
    int executionCount = 0;
    int successCount = 0;
    float avgExecutionTime = 0.f;
    float lastExecutionDuration = 0.f;
    std::chrono::steady_clock::time_point lastExecTime;
    std::chrono::steady_clock::time_point startExecTime;

    // État d'exécution
    GOAPActionStatus currentStatus = GOAPActionStatus::Pending;
    float elapsedTime = 0.f;
    float pauseTime = 0.f;
    bool isPaused = false;

    // Validation
    struct ValidationRule {
        std::string description;
        std::function<bool(const WorldState&)> check;
        std::string errorMessage;
    };
    std::vector<ValidationRule> validationRules;

    GOAPAction() = default;
    GOAPAction(const std::string& i, const std::string& n) : id(i), name(n) {}

    // Pas de copie
    GOAPAction(const GOAPAction&) = delete;
    GOAPAction& operator=(const GOAPAction&) = delete;

    // Mouvement
    GOAPAction(GOAPAction&&) = default;
    GOAPAction& operator=(GOAPAction&&) = default;

    bool checkPreconditions(const WorldState& state) const;
    void applyEffects(WorldState& state) const;
    void applyConditionalEffects(WorldState& state) const;
    void applyProbabilisticEffects(WorldState& state, float randomValue) const;
    float getCost(const WorldState& state);
    float getSuccessRate() const;
    bool validate(const WorldState& state, std::string& error) const;
    void reset();
    void recordExecution(bool success, float duration);
    void pause();
    void resume();

    // Setters fluents
    GOAPAction& setCategory(const std::string& cat) { category = cat; return *this; }
    GOAPAction& setType(GOAPActionType t) { actionType = t; return *this; }
    GOAPAction& setCost(float c) { baseCost = c; return *this; }
    GOAPAction& setDynamicCost(std::function<float(const WorldState&)> cb) { dynamicCostFunc = cb; return *this; }
    GOAPAction& setCostModifier(std::function<float(const WorldState&)> cb) { costModifierFunc = cb; return *this; }
    GOAPAction& setDuration(float d) { duration = d; return *this; }
    GOAPAction& setPriority(int p) { priorityValue = p; return *this; }
    GOAPAction& setInterruptible(bool i) { isInterruptible = i; return *this; }
    GOAPAction& setConcurrent(bool c) { isConcurrent = c; return *this; }

    GOAPAction& addPrecondition(const std::string& key, bool value);
    GOAPAction& addPrecondition(const std::string& key, float value);
    GOAPAction& addPrecondition(const std::string& key, int value);
    GOAPAction& addNegativePrecondition(const std::string& key, bool value);

    GOAPAction& addEffect(const std::string& key, bool value);
    GOAPAction& addEffect(const std::string& key, float value);
    GOAPAction& addEffect(const std::string& key, int value);

    GOAPAction& addProbabilisticEffect(const WorldState& effect, float probability);
    GOAPAction& addConditionalEffect(std::function<bool(const WorldState&)> condition, const WorldState& effect);

    GOAPAction& addSubAction(GOAPActionPtr action);
    GOAPAction& setSubActionGenerator(std::function<void(std::vector<GOAPActionPtr>&)> gen) { subActionGenerator = gen; return *this; }

    GOAPAction& addValidationRule(const std::string& desc, std::function<bool(const WorldState&)> check, const std::string& error = "");

    GOAPAction& setValidator(std::function<bool(const WorldState&)> cb) { validatorFunc = cb; return *this; }
    GOAPAction& setOnStart(std::function<void()> cb) { startCallback = cb; return *this; }
    GOAPAction& setOnUpdate(std::function<void(float)> cb) { updateCallback = cb; return *this; }
    GOAPAction& setOnComplete(std::function<void(GOAPActionStatus)> cb) { completeCallback = cb; return *this; }
    GOAPAction& setOnAbort(std::function<void()> cb) { abortCallback = cb; return *this; }
    GOAPAction& setCustomEffect(std::function<void(const WorldState&, WorldState&)> cb) { customEffectFunc = cb; return *this; }
    GOAPAction& setInterruptCondition(std::function<bool()> cb) { interruptCondition = cb; return *this; }
    GOAPAction& setBehavior(BTNodePtr bt) { behaviorTree = std::move(bt); return *this; }
};

// =========================================================
// BUT GOAP
// =========================================================
struct GOAPGoal {
    std::string id;
    std::string name;
    std::string category;
    int priorityValue = 0;
    float desirabilityValue = 1.f;
    float urgencyValue = 0.f;
    float urgencyDecayValue = 0.1f;
    float lastActivationTime = 0.f;
    mutable float lastScore = 0.f;  // mutable pour modification dans const

    WorldState targetState;
    WorldState activationConditions;
    WorldState deactivationConditions;

    // Buts composés
    enum class Composition { And, Or, Sequential, Weighted, AllOf, AnyOf };
    Composition compositionType = Composition::And;
    std::vector<GOAPGoalPtr> subGoals;
    std::vector<float> subGoalWeights;
    std::function<float(const WorldState&)> compositionScoreFunc;

    // Callbacks
    std::function<bool(const WorldState&)> activationFunc;
    std::function<float(const WorldState&)> desirabilityFunc;
    std::function<float(const WorldState&)> urgencyFunc;
    std::function<void()> activateCallback;
    std::function<void()> deactivateCallback;
    std::function<void()> completeCallback;
    std::function<void(float)> progressCallback;
    std::function<void(float, float)> scoreCallback;

    // Métriques
    int activationCount = 0;
    int completionCount = 0;
    float totalSatisfactionTime = 0.f;
    float totalActiveTime = 0.f;
    std::chrono::steady_clock::time_point activatedAt;

    GOAPGoal() = default;
    GOAPGoal(const std::string& i, const std::string& n) : id(i), name(n) {}

    bool isActive(const WorldState& state) const;
    bool isSatisfied(const WorldState& state) const;
    bool shouldDeactivate(const WorldState& state) const;
    float getScore(const WorldState& state, float globalTime) const;
    float getProgress(const WorldState& state) const;
    float getSatisfaction() const;
    void recordActivation();
    void recordDeactivation();

    // Setters fluents
    GOAPGoal& setCategory(const std::string& cat) { category = cat; return *this; }
    GOAPGoal& setPriority(int p) { priorityValue = p; return *this; }
    GOAPGoal& setDesirability(float d) { desirabilityValue = d; return *this; }
    GOAPGoal& setUrgency(float u, float decay = 0.1f) { urgencyValue = u; urgencyDecayValue = decay; return *this; }

    GOAPGoal& addTarget(const std::string& key, bool value);
    GOAPGoal& addTarget(const std::string& key, float value);
    GOAPGoal& addTarget(const std::string& key, int value);
    GOAPGoal& addActivation(const std::string& key, bool value);
    GOAPGoal& addDeactivation(const std::string& key, bool value);

    GOAPGoal& setComposition(Composition comp) { compositionType = comp; return *this; }
    GOAPGoal& setCompositionScoreFunc(std::function<float(const WorldState&)> cb) { compositionScoreFunc = cb; return *this; }

    GOAPGoal& setActivation(std::function<bool(const WorldState&)> cb) { activationFunc = cb; return *this; }
    GOAPGoal& setDesirabilityFunc(std::function<float(const WorldState&)> cb) { desirabilityFunc = cb; return *this; }
    GOAPGoal& setUrgencyFunc(std::function<float(const WorldState&)> cb) { urgencyFunc = cb; return *this; }
    GOAPGoal& setOnActivate(std::function<void()> cb) { activateCallback = cb; return *this; }
    GOAPGoal& setOnDeactivate(std::function<void()> cb) { deactivateCallback = cb; return *this; }
    GOAPGoal& setOnComplete(std::function<void()> cb) { completeCallback = cb; return *this; }
    GOAPGoal& setOnProgress(std::function<void(float)> cb) { progressCallback = cb; return *this; }
    GOAPGoal& setOnScore(std::function<void(float, float)> cb) { scoreCallback = cb; return *this; }

    GOAPGoal& addSubGoal(GOAPGoalPtr goal, float weight = 1.f);
};

// =========================================================
// STATISTIQUES
// =========================================================
struct GOAPStats {
    int plansGenerated = 0;
    int plansExecuted = 0;
    int plansFailed = 0;
    int plansCached = 0;
    int actionsExecuted = 0;
    float avgPlanningTime = 0.f;
    float avgActionTime = 0.f;
    float maxPlanningTime = 0.f;
    float minPlanningTime = 0.f;
    size_t maxPlanDepth = 0;
    float avgPlanDepth = 0;
    std::unordered_map<std::string, int> actionUsage;
    std::unordered_map<std::string, int> actionSuccess;
    std::unordered_map<std::string, int> actionFailure;
    std::unordered_map<std::string, int> goalActivation;
    std::unordered_map<std::string, int> goalCompletion;

    void recordAction(const std::string& actionId, bool success);
    void recordGoal(const std::string& goalId, bool activated, bool completed);
    void recordPlan(size_t depth, float planningTime);
    void reset();
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// PLAN CACHÉ
// =========================================================
struct CachedPlan {
    std::vector<GOAPActionPtr> plan;
    WorldState state;
    std::string goalId;
    float timestamp = 0.f;
    int useCount = 0;
    float avgSuccessRate = 1.f;
};

// =========================================================
// OPTIONS
// =========================================================
struct GOAPPlannerOptions {
    int maxPlanDepth = 50;
    float maxPlanningTime = 1.f;
    float replanInterval = 0.5f;
    float cacheDuration = 5.f;
    bool useLearning = true;
    bool useCache = true;
    bool useParallelPlanning = false;
    float heuristicWeight = 0.5f;
    int maxCachedPlans = 100;
    bool debugMode = false;
};

// =========================================================
// GOAP PLANNER PRINCIPAL
// =========================================================
class GOAPPlanner {
private:
    // Données principales
    std::unordered_map<std::string, GOAPActionPtr> m_actions;
    std::vector<GOAPActionPtr> m_actionList;
    std::unordered_map<std::string, GOAPGoal> m_goals;

    WorldState m_worldState;
    GOAPGoal* m_currentGoal = nullptr;
    std::vector<GOAPActionPtr> m_currentPlan;
    size_t m_currentActionIndex = 0;

    // État
    bool m_isExecuting = false;
    bool m_isPlanning = false;
    bool m_isPaused = false;
    bool m_autoReplanEnabled = true;
    float m_replanTimer = 0.f;
    float m_replanInterval = 0.5f;
    float m_globalTime = 0.f;

    // Mutex
    mutable std::shared_mutex m_stateMutex;
    mutable std::shared_mutex m_statsMutex;
    mutable std::shared_mutex m_cacheMutex;

    // Options
    GOAPPlannerOptions m_options;

    // Intégrations
    EventBus* m_eventBus = nullptr;
    TimerManager* m_timer = nullptr;
    Blackboard* m_globalBlackboard = nullptr;
    Entity* m_entity = nullptr;

    // Cache
    std::vector<CachedPlan> m_planCache;

    // File d'attente pour planning asynchrone
    struct QueuedPlanRequest {
        std::string goalId;
        std::promise<std::optional<std::vector<GOAPActionPtr>>> promise;
    };
    std::queue<QueuedPlanRequest> m_planQueue;
    std::thread m_planningThread;
    std::atomic<bool> m_planningThreadRunning{false};
    std::mutex m_queueMutex;
    std::condition_variable m_queueCV;

    // Statistiques
    GOAPStats m_stats;

    // Callbacks
    std::function<void(const std::string&)> m_onGoalChanged;
    std::function<void(const std::vector<GOAPActionPtr>&)> m_onPlanFound;
    std::function<void()> m_onPlanFailed;
    std::function<void(const GOAPActionPtr&)> m_onActionStart;
    std::function<void(const GOAPActionPtr&, GOAPActionStatus)> m_onActionComplete;
    std::function<void(float)> m_onPlanProgress;
    std::function<void(const WorldState&, const WorldState&)> m_onStateChanged;

    // Méthodes privées
    float calculateHeuristic(const GOAPGoal& goal, const WorldState& state);
    std::optional<std::vector<GOAPActionPtr>> aStarSearch(GOAPGoal& goal);
    std::optional<std::vector<GOAPActionPtr>> aStarSearch(
        const GOAPGoal& goal, const WorldState& initialState,
        const std::vector<GOAPActionPtr>& actions, const GOAPPlannerOptions& options);
    std::string selectBestGoalId();
    void updateActionLearning(const GOAPActionPtr& action, bool success, float duration);
    bool getFromCache(const WorldState& state, const std::string& goalId, std::vector<GOAPActionPtr>& out);
    void addToCache(const WorldState& state, const std::string& goalId, const std::vector<GOAPActionPtr>& plan);
    void cleanCache();
    void publishEvent(const std::string& eventName, const nlohmann::json& data = {});
    void planningThreadFunc();

public:
    GOAPPlanner();
    ~GOAPPlanner();

    // Initialisation
    void setEventBus(EventBus& bus) { m_eventBus = &bus; }
    void setTimerManager(TimerManager& timer) { m_timer = &timer; }
    void setBlackboard(Blackboard& bb) { m_globalBlackboard = &bb; syncWithBlackboard(); }
    void setEntity(Entity& entity) { m_entity = &entity; }
    void setOptions(const GOAPPlannerOptions& options) { m_options = options; }
    GOAPPlannerOptions& getOptions() { return m_options; }
    void enableLearning(bool enable) { m_options.useLearning = enable; }
    void enableCache(bool enable) { m_options.useCache = enable; }
    void setCacheDuration(float seconds) { m_options.cacheDuration = seconds; }
    void setMaxPlanDepth(int depth) { m_options.maxPlanDepth = depth; }
    void setReplanInterval(float interval) { m_replanInterval = interval; }

    // Gestion des actions
    void addAction(GOAPActionPtr action);
    void addAction(const GOAPAction& action);
    void removeAction(const std::string& id);
    GOAPActionPtr getAction(const std::string& id);
    bool hasAction(const std::string& id) const;
    void clearActions();
    size_t getActionCount() const;

    GOAPActionPtr createAction(const std::string& id, const std::string& name);
    GOAPActionPtr createCustomAction(const std::string& id, const std::string& name,
                                     std::function<void()> customBehavior);
    GOAPActionPtr createCompositeAction(const std::string& id, const std::string& name,
                                        const std::vector<GOAPActionPtr>& subActions);
    GOAPActionPtr createLoopAction(const std::string& id, const std::string& name,
                                   GOAPActionPtr action, int maxLoops = -1);
    GOAPActionPtr createParallelAction(const std::string& id, const std::string& name,
                                       const std::vector<GOAPActionPtr>& subActions);

    // Gestion des buts
    void addGoal(const GOAPGoal& goal);
    void addGoal(const std::string& id, const std::string& name, int priority = 0);
    void removeGoal(const std::string& id);
    GOAPGoal* getGoal(const std::string& id);
    bool hasGoal(const std::string& id) const;
    void clearGoals();
    size_t getGoalCount() const;

    GOAPGoal createGoal(const std::string& id, const std::string& name, int priority = 0);
    GOAPGoal createCompositeGoal(const std::string& id, const std::string& name,
                                 GOAPGoal::Composition comp, const std::vector<GOAPGoalPtr>& subGoals);

    // État du monde
    void setBool(const std::string& key, bool value);
    void setFloat(const std::string& key, float value);
    void setInt(const std::string& key, int value);
    bool getBool(const std::string& key, bool def = false) const;
    float getFloat(const std::string& key, float def = 0.f) const;
    int getInt(const std::string& key, int def = 0) const;
    void setState(const WorldState& state);
    const WorldState& getState() const { return m_worldState; }
    void syncWithBlackboard();
    void syncToBlackboard();

    // Planification
    bool plan();
    bool planForGoal(const std::string& goalId);
    std::future<std::optional<std::vector<GOAPActionPtr>>> planAsync();
    std::future<std::optional<std::vector<GOAPActionPtr>>> planForGoalAsync(const std::string& goalId);
    void replan();
    void stop();
    void cancelPlanning();

    // Exécution
    void update(float dt);
    void executePlan();
    void skipCurrentAction();
    void pause() { m_isPaused = true; }
    void resume() { m_isPaused = false; }
    void abort() { stop(); }

    // État
    bool isExecuting() const { return m_isExecuting && !m_isPaused; }
    bool isPlanning() const { return m_isPlanning; }
    bool isPaused() const { return m_isPaused; }
    bool hasPlan() const { return !m_currentPlan.empty(); }
    bool hasActiveGoal() const { return m_currentGoal != nullptr; }

    GOAPGoal* getCurrentGoal() { return m_currentGoal; }
    const std::vector<GOAPActionPtr>& getCurrentPlan() const { return m_currentPlan; }
    size_t getCurrentActionIndex() const { return m_currentActionIndex; }
    float getPlanProgress() const;
    std::string getCurrentActionName() const;
    GOAPActionPtr getCurrentAction();

    const GOAPStats& getStats() const { return m_stats; }
    void resetStats();

    // Callbacks
    void onGoalChanged(std::function<void(const std::string&)> cb) { m_onGoalChanged = cb; }
    void onPlanFound(std::function<void(const std::vector<GOAPActionPtr>&)> cb) { m_onPlanFound = cb; }
    void onPlanFailed(std::function<void()> cb) { m_onPlanFailed = cb; }
    void onActionStart(std::function<void(const GOAPActionPtr&)> cb) { m_onActionStart = cb; }
    void onActionComplete(std::function<void(const GOAPActionPtr&, GOAPActionStatus)> cb) { m_onActionComplete = cb; }
    void onPlanProgress(std::function<void(float)> cb) { m_onPlanProgress = cb; }
    void onStateChanged(std::function<void(const WorldState&, const WorldState&)> cb) { m_onStateChanged = cb; }

    // Sauvegarde
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j);
    bool saveToFile(const std::string& path);
    bool loadFromFile(const std::string& path);
    bool saveStatsToFile(const std::string& path);
    bool loadStatsFromFile(const std::string& path);
    std::string exportPlanToString() const;

    // Debug
    void printState() const;
    void printPlan() const;
    void printStats() const;
    void printActions() const;
    void printGoals() const;
    void dumpCache() const;
    void visualizePlan(std::ostream& os) const;
    void exportPlanToDot(const std::string& filename) const;

    // Utilitaires
    void reset();
    void clearCache();
    void warmupCache(int iterations = 10);
    void profile();
};

// =========================================================
// BUILDERS
// =========================================================
class GOAPActionBuilder {
private:
    GOAPActionPtr m_action;
public:
    GOAPActionBuilder(const std::string& id, const std::string& name);

    GOAPActionBuilder& cost(float c);
    GOAPActionBuilder& duration(float d);
    GOAPActionBuilder& priority(int p);
    GOAPActionBuilder& category(const std::string& cat);
    GOAPActionBuilder& type(GOAPActionType t);
    GOAPActionBuilder& interruptible(bool i);
    GOAPActionBuilder& concurrent(bool c);

    GOAPActionBuilder& addPrecondition(const std::string& key, bool value);
    GOAPActionBuilder& addPrecondition(const std::string& key, float value);
    GOAPActionBuilder& addPrecondition(const std::string& key, int value);
    GOAPActionBuilder& addNegativePrecondition(const std::string& key, bool value);

    GOAPActionBuilder& addEffect(const std::string& key, bool value);
    GOAPActionBuilder& addEffect(const std::string& key, float value);
    GOAPActionBuilder& addEffect(const std::string& key, int value);

    GOAPActionBuilder& addProbabilisticEffect(const WorldState& effect, float probability);
    GOAPActionBuilder& addConditionalEffect(std::function<bool(const WorldState&)> cond, const WorldState& effect);

    GOAPActionBuilder& addSubAction(GOAPActionPtr action);
    GOAPActionBuilder& setSubActionGenerator(std::function<void(std::vector<GOAPActionPtr>&)> gen);

    GOAPActionBuilder& onStart(std::function<void()> cb);
    GOAPActionBuilder& onUpdate(std::function<void(float)> cb);
    GOAPActionBuilder& onComplete(std::function<void(GOAPActionStatus)> cb);
    GOAPActionBuilder& onAbort(std::function<void()> cb);
    GOAPActionBuilder& setBehavior(BTNodePtr bt);
    GOAPActionBuilder& setValidator(std::function<bool(const WorldState&)> cb);

    GOAPActionPtr build();
};

class GOAPGoalBuilder {
private:
    GOAPGoal m_goal;
public:
    GOAPGoalBuilder(const std::string& id, const std::string& name);

    GOAPGoalBuilder& priority(int p);
    GOAPGoalBuilder& desirability(float d);
    GOAPGoalBuilder& urgency(float u, float decay = 0.1f);
    GOAPGoalBuilder& category(const std::string& cat);

    GOAPGoalBuilder& addTarget(const std::string& key, bool value);
    GOAPGoalBuilder& addTarget(const std::string& key, float value);
    GOAPGoalBuilder& addTarget(const std::string& key, int value);
    GOAPGoalBuilder& addActivation(const std::string& key, bool value);
    GOAPGoalBuilder& addDeactivation(const std::string& key, bool value);

    GOAPGoalBuilder& setComposition(GOAPGoal::Composition comp);
    GOAPGoalBuilder& addSubGoal(GOAPGoalPtr goal, float weight = 1.f);

    GOAPGoalBuilder& onActivate(std::function<void()> cb);
    GOAPGoalBuilder& onDeactivate(std::function<void()> cb);
    GOAPGoalBuilder& onComplete(std::function<void()> cb);
    GOAPGoalBuilder& onProgress(std::function<void(float)> cb);

    GOAPGoal build();
};

} // namespace AI
} // namespace win
