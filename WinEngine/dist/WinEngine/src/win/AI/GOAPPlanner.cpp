// win/AI/GOAPPlanner.cpp
#include <win/AI/GOAPPlanner.hpp>
#include <chrono>
#include <random>
#include <fstream>
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace win {
namespace AI {

// =========================================================
// WorldState Implementation
// =========================================================

void WorldState::set(const std::string& key, bool value) {
    bools[key] = value;
    version++;
}

void WorldState::set(const std::string& key, float value) {
    floats[key] = value;
    version++;
}

void WorldState::set(const std::string& key, int value) {
    ints[key] = value;
    version++;
}

bool WorldState::getBool(const std::string& key, bool def) const {
    auto it = bools.find(key);
    return it != bools.end() ? it->second : def;
}

float WorldState::getFloat(const std::string& key, float def) const {
    auto it = floats.find(key);
    return it != floats.end() ? it->second : def;
}

int WorldState::getInt(const std::string& key, int def) const {
    auto it = ints.find(key);
    return it != ints.end() ? it->second : def;
}

bool WorldState::has(const std::string& key) const {
    return bools.count(key) || floats.count(key) || ints.count(key);
}

void WorldState::remove(const std::string& key) {
    bools.erase(key);
    floats.erase(key);
    ints.erase(key);
    version++;
}

void WorldState::clear() {
    bools.clear();
    floats.clear();
    ints.clear();
    version++;
}

void WorldState::fromBlackboard(Blackboard& bb) {
    for (auto& [key, value] : bools) {
        if (bb.has(key)) bools[key] = bb.get<bool>(key);
    }
    for (auto& [key, value] : floats) {
        if (bb.has(key)) floats[key] = bb.get<float>(key);
    }
    for (auto& [key, value] : ints) {
        if (bb.has(key)) ints[key] = bb.get<int>(key);
    }
    version++;
}

void WorldState::toBlackboard(Blackboard& bb) const {
    for (const auto& [key, value] : bools) bb.set(key, value);
    for (const auto& [key, value] : floats) bb.set(key, value);
    for (const auto& [key, value] : ints) bb.set(key, value);
}

WorldState::Diff WorldState::diff(const WorldState& other) const {
    Diff d;
    for (const auto& [key, value] : bools) {
        if (other.getBool(key) != value) d.boolChanges.emplace_back(key, value);
    }
    for (const auto& [key, value] : floats) {
        if (std::abs(other.getFloat(key) - value) > 0.001f) d.floatChanges.emplace_back(key, value);
    }
    for (const auto& [key, value] : ints) {
        if (other.getInt(key) != value) d.intChanges.emplace_back(key, value);
    }
    return d;
}

void WorldState::applyDiff(const Diff& diff) {
    for (const auto& [key, value] : diff.boolChanges) set(key, value);
    for (const auto& [key, value] : diff.floatChanges) set(key, value);
    for (const auto& [key, value] : diff.intChanges) set(key, value);
}

nlohmann::json WorldState::toJson() const {
    nlohmann::json j;
    j["bools"] = bools;
    j["floats"] = floats;
    j["ints"] = ints;
    j["version"] = version;
    return j;
}

void WorldState::fromJson(const nlohmann::json& j) {
    if (j.contains("bools")) bools = j["bools"].get<std::unordered_map<std::string, bool>>();
    if (j.contains("floats")) floats = j["floats"].get<std::unordered_map<std::string, float>>();
    if (j.contains("ints")) ints = j["ints"].get<std::unordered_map<std::string, int>>();
    version = j.value("version", 0);
}

bool WorldState::operator==(const WorldState& other) const {
    return bools == other.bools && floats == other.floats && ints == other.ints;
}

size_t WorldState::hash() const {
    auto mix = [](size_t seed, size_t val) {
        seed ^= val + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
        return seed;
    };
    auto entryHash = [&mix](const std::string& k, size_t vh) {
        size_t kh = std::hash<std::string>()(k);
        return mix(kh, vh);
    };
    // Somme commutative des hashes individuels melanges (cle + valeur) :
    // deux booleens true ne s'annulent plus jamais (contrairement a XOR brut) !
    size_t h = 0;
    for (const auto& [k, v] : bools) {
        h += entryHash(k, v ? 0x517cc1b727220a95ULL : 0x2545f4914f6cdd1dULL);
    }
    for (const auto& [k, v] : floats) {
        h += entryHash(k, std::hash<float>()(v));
    }
    for (const auto& [k, v] : ints) {
        h += entryHash(k, std::hash<int>()(v));
    }
    return h;
}

// =========================================================
// GOAPStats Implementation
// =========================================================

void GOAPStats::recordAction(const std::string& actionId, bool success) {
    actionUsage[actionId]++;
    if (success) actionSuccess[actionId]++;
    else actionFailure[actionId]++;
}

void GOAPStats::recordGoal(const std::string& goalId, bool activated, bool completed) {
    if (activated) goalActivation[goalId]++;
    if (completed) goalCompletion[goalId]++;
}

void GOAPStats::recordPlan(size_t depth, float planningTime) {
    plansGenerated++;
    avgPlanDepth = (avgPlanDepth * (plansGenerated - 1) + depth) / plansGenerated;
    avgPlanningTime = avgPlanningTime * 0.9f + planningTime * 0.1f;
    maxPlanningTime = std::max(maxPlanningTime, planningTime);
    if (minPlanningTime == 0.f || planningTime < minPlanningTime) minPlanningTime = planningTime;
    maxPlanDepth = std::max(maxPlanDepth, depth);
}

void GOAPStats::reset() {
    plansGenerated = 0;
    plansExecuted = 0;
    plansFailed = 0;
    plansCached = 0;
    actionsExecuted = 0;
    avgPlanningTime = 0.f;
    avgActionTime = 0.f;
    maxPlanningTime = 0.f;
    minPlanningTime = 0.f;
    maxPlanDepth = 0;
    avgPlanDepth = 0;
    actionUsage.clear();
    actionSuccess.clear();
    actionFailure.clear();
    goalActivation.clear();
    goalCompletion.clear();
}

nlohmann::json GOAPStats::toJson() const {
    nlohmann::json j;
    j["plansGenerated"] = plansGenerated;
    j["plansExecuted"] = plansExecuted;
    j["plansFailed"] = plansFailed;
    j["plansCached"] = plansCached;
    j["actionsExecuted"] = actionsExecuted;
    j["avgPlanningTime"] = avgPlanningTime;
    j["avgActionTime"] = avgActionTime;
    j["maxPlanningTime"] = maxPlanningTime;
    j["minPlanningTime"] = minPlanningTime;
    j["maxPlanDepth"] = maxPlanDepth;
    j["avgPlanDepth"] = avgPlanDepth;
    j["actionUsage"] = actionUsage;
    j["actionSuccess"] = actionSuccess;
    j["actionFailure"] = actionFailure;
    j["goalActivation"] = goalActivation;
    j["goalCompletion"] = goalCompletion;
    return j;
}

void GOAPStats::fromJson(const nlohmann::json& j) {
    plansGenerated = j.value("plansGenerated", 0);
    plansExecuted = j.value("plansExecuted", 0);
    plansFailed = j.value("plansFailed", 0);
    plansCached = j.value("plansCached", 0);
    actionsExecuted = j.value("actionsExecuted", 0);
    avgPlanningTime = j.value("avgPlanningTime", 0.f);
    avgActionTime = j.value("avgActionTime", 0.f);
    maxPlanningTime = j.value("maxPlanningTime", 0.f);
    minPlanningTime = j.value("minPlanningTime", 0.f);
    maxPlanDepth = j.value("maxPlanDepth", 0);
    avgPlanDepth = j.value("avgPlanDepth", 0);
    if (j.contains("actionUsage")) actionUsage = j["actionUsage"].get<std::unordered_map<std::string, int>>();
    if (j.contains("actionSuccess")) actionSuccess = j["actionSuccess"].get<std::unordered_map<std::string, int>>();
    if (j.contains("actionFailure")) actionFailure = j["actionFailure"].get<std::unordered_map<std::string, int>>();
    if (j.contains("goalActivation")) goalActivation = j["goalActivation"].get<std::unordered_map<std::string, int>>();
    if (j.contains("goalCompletion")) goalCompletion = j["goalCompletion"].get<std::unordered_map<std::string, int>>();
}

// =========================================================
// GOAPAction Implementation
// =========================================================

bool GOAPAction::checkPreconditions(const WorldState& state) const {
    for (const auto& [key, value] : preconditions.bools) {
        if (state.getBool(key) != value) return false;
    }
    for (const auto& [key, value] : preconditions.floats) {
        if (std::abs(state.getFloat(key) - value) > 0.001f) return false;
    }
    for (const auto& [key, value] : preconditions.ints) {
        if (state.getInt(key) != value) return false;
    }
    for (const auto& [key, value] : negativePreconditions.bools) {
        if (state.getBool(key) == value) return false;
    }
    if (validatorFunc && !validatorFunc(state)) return false;
    return true;
}

void GOAPAction::applyEffects(WorldState& state) const {
    for (const auto& [key, value] : effects.bools) state.set(key, value);
    for (const auto& [key, value] : effects.floats) state.set(key, value);
    for (const auto& [key, value] : effects.ints) state.set(key, value);
    if (customEffectFunc) customEffectFunc(preconditions, state);
}

void GOAPAction::applyConditionalEffects(WorldState& state) const {
    for (const auto& ce : conditionalEffects) {
        if (ce.condition && ce.condition(state)) {
            for (const auto& [key, value] : ce.effect.bools) state.set(key, value);
            for (const auto& [key, value] : ce.effect.floats) state.set(key, value);
            for (const auto& [key, value] : ce.effect.ints) state.set(key, value);
        }
    }
}

void GOAPAction::applyProbabilisticEffects(WorldState& state, float randomValue) const {
    for (const auto& pe : probabilisticEffects) {
        if (randomValue <= pe.probability) {
            for (const auto& [key, value] : pe.effect.bools) state.set(key, value);
            for (const auto& [key, value] : pe.effect.floats) state.set(key, value);
            for (const auto& [key, value] : pe.effect.ints) state.set(key, value);
        }
    }
}

float GOAPAction::getCost(const WorldState& state) {
    float cost = baseCost;
    if (dynamicCostFunc) cost = dynamicCostFunc(state);
    if (costModifierFunc) cost = costModifierFunc(state);
    currentCost = std::max(0.01f, cost);
    return currentCost;
}

float GOAPAction::getSuccessRate() const {
    if (executionCount == 0) return 1.f;
    return static_cast<float>(successCount) / executionCount;
}

bool GOAPAction::validate(const WorldState& state, std::string& error) const {
    for (const auto& rule : validationRules) {
        if (!rule.check(state)) {
            error = rule.errorMessage.empty() ? rule.description : rule.errorMessage;
            return false;
        }
    }
    return true;
}

void GOAPAction::reset() {
    currentStatus = GOAPActionStatus::Pending;
    elapsedTime = 0.f;
    currentSubActionIdx = 0;
    isPaused = false;
    pauseTime = 0.f;
}

void GOAPAction::recordExecution(bool success, float duration) {
    executionCount++;
    if (success) successCount++;
    lastExecutionDuration = duration;
    avgExecutionTime = avgExecutionTime * 0.9f + duration * 0.1f;
}

void GOAPAction::pause() {
    if (currentStatus == GOAPActionStatus::Running && !isPaused) {
        isPaused = true;
        pauseTime = elapsedTime;
    }
}

void GOAPAction::resume() {
    if (isPaused) {
        isPaused = false;
        elapsedTime = pauseTime;
    }
}

GOAPAction& GOAPAction::addPrecondition(const std::string& key, bool value) {
    preconditions.set(key, value);
    return *this;
}

GOAPAction& GOAPAction::addPrecondition(const std::string& key, float value) {
    preconditions.set(key, value);
    return *this;
}

GOAPAction& GOAPAction::addPrecondition(const std::string& key, int value) {
    preconditions.set(key, value);
    return *this;
}

GOAPAction& GOAPAction::addNegativePrecondition(const std::string& key, bool value) {
    negativePreconditions.set(key, value);
    return *this;
}

GOAPAction& GOAPAction::addEffect(const std::string& key, bool value) {
    effects.set(key, value);
    return *this;
}

GOAPAction& GOAPAction::addEffect(const std::string& key, float value) {
    effects.set(key, value);
    return *this;
}

GOAPAction& GOAPAction::addEffect(const std::string& key, int value) {
    effects.set(key, value);
    return *this;
}

GOAPAction& GOAPAction::addProbabilisticEffect(const WorldState& effect, float probability) {
    ProbabilisticEffect pe;
    pe.effect = effect;
    pe.probability = std::clamp(probability, 0.f, 1.f);
    probabilisticEffects.push_back(pe);
    return *this;
}

GOAPAction& GOAPAction::addConditionalEffect(std::function<bool(const WorldState&)> condition, const WorldState& effect) {
    ConditionalEffect ce;
    ce.condition = condition;
    ce.effect = effect;
    conditionalEffects.push_back(ce);
    return *this;
}

GOAPAction& GOAPAction::addSubAction(GOAPActionPtr action) {
    subActions.push_back(action);
    return *this;
}

GOAPAction& GOAPAction::addValidationRule(const std::string& desc, std::function<bool(const WorldState&)> check, const std::string& error) {
    ValidationRule rule;
    rule.description = desc;
    rule.check = check;
    rule.errorMessage = error;
    validationRules.push_back(rule);
    return *this;
}

// =========================================================
// GOAPGoal Implementation
// =========================================================

bool GOAPGoal::isActive(const WorldState& state) const {
    for (const auto& [key, value] : activationConditions.bools) {
        if (state.getBool(key) != value) return false;
    }
    if (activationFunc && !activationFunc(state)) return false;
    return true;
}

bool GOAPGoal::isSatisfied(const WorldState& state) const {
    for (const auto& [key, value] : targetState.bools) {
        if (state.getBool(key) != value) return false;
    }
    for (const auto& [key, value] : targetState.floats) {
        if (std::abs(state.getFloat(key) - value) > 0.001f) return false;
    }
    for (const auto& [key, value] : targetState.ints) {
        if (state.getInt(key) != value) return false;
    }
    return true;
}

bool GOAPGoal::shouldDeactivate(const WorldState& state) const {
    for (const auto& [key, value] : deactivationConditions.bools) {
        if (state.getBool(key) == value) return true;
    }
    return false;
}

float GOAPGoal::getScore(const WorldState& state, float globalTime) const {
    if (!isActive(state)) return -1.f;
    if (isSatisfied(state)) return -1.f;

    float score = static_cast<float>(priorityValue) * desirabilityValue;
    if (desirabilityFunc) score = desirabilityFunc(state);

    float urgency = urgencyValue;
    if (urgencyFunc) urgency = urgencyFunc(state);
    float urgencyFactor = 1.f + urgency * (globalTime - lastActivationTime);
    score *= urgencyFactor;

    if (compositionType != Composition::And && !subGoals.empty()) {
        float compScore = 0.f;
        if (compositionScoreFunc) {
            compScore = compositionScoreFunc(state);
        } else if (compositionType == Composition::Weighted) {
            for (size_t i = 0; i < subGoals.size() && i < subGoalWeights.size(); ++i) {
                compScore += subGoals[i]->getScore(state, globalTime) * subGoalWeights[i];
            }
        } else if (compositionType == Composition::AnyOf) {
            for (const auto& goal : subGoals) {
                compScore = std::max(compScore, goal->getScore(state, globalTime));
            }
        } else if (compositionType == Composition::AllOf) {
            compScore = 1.f;
            for (const auto& goal : subGoals) {
                compScore *= goal->getScore(state, globalTime);
            }
        }
        if (compScore > 0) score = (score + compScore) / 2.f;
    }

    const_cast<GOAPGoal*>(this)->lastScore = score;
    return score;
}

float GOAPGoal::getProgress(const WorldState& state) const {
    float totalWeight = 0.f;
    float satisfiedWeight = 0.f;

    for (const auto& [key, value] : targetState.bools) {
        totalWeight += 1.f;
        if (state.getBool(key) == value) satisfiedWeight += 1.f;
    }
    for (const auto& [key, value] : targetState.floats) {
        totalWeight += 1.f;
        float current = state.getFloat(key);
        float target = value;
        if (std::abs(target) > 0.001f) {
            satisfiedWeight += std::min(1.f, current / target);
        } else {
            satisfiedWeight += (std::abs(current) < 0.001f) ? 1.f : 0.f;
        }
    }
    for (const auto& [key, value] : targetState.ints) {
        totalWeight += 1.f;
        if (state.getInt(key) == value) satisfiedWeight += 1.f;
    }

    float progress = totalWeight > 0 ? satisfiedWeight / totalWeight : 1.f;
    if (progressCallback) progressCallback(progress);
    return progress;
}

float GOAPGoal::getSatisfaction() const {
    if (totalActiveTime > 0.f) {
        return totalSatisfactionTime / totalActiveTime;
    }
    return 0.f;
}

void GOAPGoal::recordActivation() {
    activationCount++;
    activatedAt = std::chrono::steady_clock::now();
    if (activateCallback) activateCallback();
}

void GOAPGoal::recordDeactivation() {
    auto now = std::chrono::steady_clock::now();
    float activeTime = std::chrono::duration<float>(now - activatedAt).count();
    totalActiveTime += activeTime;
    if (deactivateCallback) deactivateCallback();
}

GOAPGoal& GOAPGoal::addTarget(const std::string& key, bool value) {
    targetState.set(key, value);
    return *this;
}

GOAPGoal& GOAPGoal::addTarget(const std::string& key, float value) {
    targetState.set(key, value);
    return *this;
}

GOAPGoal& GOAPGoal::addTarget(const std::string& key, int value) {
    targetState.set(key, value);
    return *this;
}

GOAPGoal& GOAPGoal::addActivation(const std::string& key, bool value) {
    activationConditions.set(key, value);
    return *this;
}

GOAPGoal& GOAPGoal::addDeactivation(const std::string& key, bool value) {
    deactivationConditions.set(key, value);
    return *this;
}

GOAPGoal& GOAPGoal::addSubGoal(GOAPGoalPtr goal, float weight) {
    subGoals.push_back(goal);
    subGoalWeights.push_back(weight);
    return *this;
}

// =========================================================
// GOAPPlanner Implementation
// =========================================================

GOAPPlanner::GOAPPlanner() {
    m_autoReplanEnabled = true;
    m_replanInterval = 0.5f;
    m_planningThreadRunning = true;
    m_planningThread = std::thread(&GOAPPlanner::planningThreadFunc, this);
    WIN_LOG_INFO("GOAPPlanner initialized");
}

GOAPPlanner::~GOAPPlanner() {
    m_planningThreadRunning = false;
    m_queueCV.notify_all();
    if (m_planningThread.joinable()) {
        m_planningThread.join();
    }
}

void GOAPPlanner::planningThreadFunc() {
    while (m_planningThreadRunning) {
        std::unique_lock lock(m_queueMutex);
        m_queueCV.wait(lock, [this] { return !m_planQueue.empty() || !m_planningThreadRunning; });

        if (!m_planningThreadRunning) break;
        if (m_planQueue.empty()) continue;

        QueuedPlanRequest request = std::move(m_planQueue.front());
        m_planQueue.pop();
        lock.unlock();

        std::optional<GOAPGoal> goal;
        WorldState state;
        std::vector<GOAPActionPtr> actions;
        GOAPPlannerOptions options;
        {
            std::shared_lock stateLock(m_stateMutex);
            const auto goalIt = m_goals.find(request.goalId);
            if (goalIt != m_goals.end()) {
                goal = goalIt->second;
                state = m_worldState;
                actions = m_actionList;
                options = m_options;
            }
        }

        if (!goal) {
            request.promise.set_value(std::nullopt);
            continue;
        }

        auto result = aStarSearch(*goal, state, actions, options);
        {
            std::shared_lock stateLock(m_stateMutex);
            const auto goalIt = m_goals.find(request.goalId);
            if (goalIt == m_goals.end() || !(m_worldState == state)) {
                result.reset();
            }
        }
        request.promise.set_value(std::move(result));
    }
}

float GOAPPlanner::calculateHeuristic(const GOAPGoal& goal, const WorldState& state) {
    float distance = 0.f;
    for (const auto& [key, value] : goal.targetState.bools) {
        if (state.getBool(key) != value) distance += 1.f;
    }
    for (const auto& [key, value] : goal.targetState.floats) {
        distance += std::abs(state.getFloat(key) - value);
    }
    for (const auto& [key, value] : goal.targetState.ints) {
        distance += static_cast<float>(std::abs(state.getInt(key) - value));
    }
    return distance;
}

std::optional<std::vector<GOAPActionPtr>> GOAPPlanner::aStarSearch(GOAPGoal& goal) {
    WorldState initialState;
    std::vector<GOAPActionPtr> actions;
    GOAPPlannerOptions options;
    {
        std::shared_lock lock(m_stateMutex);
        initialState = m_worldState;
        actions = m_actionList;
        options = m_options;
    }

    return aStarSearch(goal, initialState, actions, options);
}

std::optional<std::vector<GOAPActionPtr>> GOAPPlanner::aStarSearch(
    const GOAPGoal& goal, const WorldState& initialState,
    const std::vector<GOAPActionPtr>& actions, const GOAPPlannerOptions& options) {
    struct Node {
        GOAPActionPtr action;
        std::shared_ptr<Node> parent;
        float cost = 0.f;
        float heuristic = 0.f;
        int depth = 0;
        WorldState state;

        float totalCost() const { return cost + heuristic; }
    };

    auto cmp = [](const std::shared_ptr<Node>& a, const std::shared_ptr<Node>& b) {
        return a->totalCost() > b->totalCost();
    };
    std::priority_queue<std::shared_ptr<Node>, std::vector<std::shared_ptr<Node>>, decltype(cmp)> open(cmp);

    auto startNode = std::make_shared<Node>();
    startNode->state = initialState;
    startNode->heuristic = calculateHeuristic(goal, startNode->state);
    open.push(startNode);

    std::unordered_set<size_t> closed;
    auto startTime = std::chrono::steady_clock::now();

    while (!open.empty()) {
        auto current = open.top();
        open.pop();

        if (options.maxPlanningTime > 0) {
            auto elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime).count();
            if (elapsed > options.maxPlanningTime) {
                WIN_LOG_WARNING("GOAP: Planning timeout after " + std::to_string(elapsed * 1000.f) + "ms");
                return std::nullopt;
            }
        }

        size_t hash = current->state.hash();
        if (closed.count(hash)) continue;
        closed.insert(hash);

        if (goal.isSatisfied(current->state)) {
            std::vector<GOAPActionPtr> plan;
            auto node = current;
            while (node->parent) {
                plan.push_back(node->action);
                node = node->parent;
            }
            std::reverse(plan.begin(), plan.end());
            return plan;
        }

        if (current->depth >= options.maxPlanDepth) continue;

        for (const auto& action : actions) {
            if (!action->checkPreconditions(current->state)) continue;

            WorldState newState = current->state;
            action->applyEffects(newState);
            action->applyConditionalEffects(newState);

            thread_local std::random_device rd;
            thread_local std::mt19937 gen(rd());
            std::uniform_real_distribution<float> dis(0.f, 1.f);
            action->applyProbabilisticEffects(newState, dis(gen));

            float newCost = current->cost + action->getCost(current->state);
            float heuristic = calculateHeuristic(goal, newState);

            bool skip = false;
            if (closed.count(newState.hash())) skip = true;

            if (!skip) {
                auto newNode = std::make_shared<Node>();
                newNode->action = action;
                newNode->parent = current;
                newNode->cost = newCost;
                newNode->heuristic = heuristic;
                newNode->depth = current->depth + 1;
                newNode->state = newState;
                open.push(newNode);
            }
        }
    }

    return std::nullopt;
}

std::string GOAPPlanner::selectBestGoalId() {
    std::unordered_map<std::string, GOAPGoal> goals;
    WorldState state;
    float globalTime;
    {
        std::shared_lock lock(m_stateMutex);
        goals = m_goals;
        state = m_worldState;
        globalTime = m_globalTime;
    }

    std::string bestId;
    float bestScore = -1.f;

    for (const auto& [id, goal] : goals) {
        const float score = goal.getScore(state, globalTime);
        if (score > bestScore) {
            bestScore = score;
            bestId = id;
        }
    }

    return bestId;
}

void GOAPPlanner::updateActionLearning(const GOAPActionPtr& action, bool success, float duration) {
    if (!m_options.useLearning) return;

    action->recordExecution(success, duration);

    float successRate = action->getSuccessRate();
    action->baseCost = action->baseCost * (1.5f - successRate * 0.5f);
    action->baseCost = std::clamp(action->baseCost, 0.5f, 3.f);

    std::unique_lock lock(m_statsMutex);
    m_stats.recordAction(action->id, success);
}

bool GOAPPlanner::getFromCache(const WorldState& state, const std::string& goalId, std::vector<GOAPActionPtr>& out) {
    if (!m_options.useCache) return false;

    std::shared_lock lock(m_cacheMutex);
    float now = m_globalTime;

    for (auto& cached : m_planCache) {
        if (cached.goalId == goalId && (now - cached.timestamp) >= 0.f && (now - cached.timestamp) < m_options.cacheDuration) {
            if (cached.state.toJson().dump() == state.toJson().dump()) {
                out = cached.plan;
                cached.useCount++;
                return true;
            }
        }
    }
    return false;
}

void GOAPPlanner::addToCache(const WorldState& state, const std::string& goalId, const std::vector<GOAPActionPtr>& plan) {
    if (!m_options.useCache) return;

    std::unique_lock lock(m_cacheMutex);
    CachedPlan cached;
    cached.state = state;
    cached.goalId = goalId;
    cached.plan = plan;
    cached.timestamp = m_globalTime;
    cached.useCount = 0;
    m_planCache.push_back(cached);

    while (m_planCache.size() > static_cast<size_t>(m_options.maxCachedPlans)) {
        auto oldest = std::min_element(m_planCache.begin(), m_planCache.end(),
            [](const CachedPlan& a, const CachedPlan& b) { return a.useCount < b.useCount; });
        m_planCache.erase(oldest);
    }

    std::unique_lock statsLock(m_statsMutex);
    m_stats.plansCached++;
}

void GOAPPlanner::cleanCache() {
    std::unique_lock lock(m_cacheMutex);
    float now = m_globalTime;
    m_planCache.erase(std::remove_if(m_planCache.begin(), m_planCache.end(),
        [this, now](const CachedPlan& p) { return now - p.timestamp > m_options.cacheDuration; }),
        m_planCache.end());
}

void GOAPPlanner::publishEvent(const std::string& eventName, const nlohmann::json& data) {
    if (m_eventBus) {
        WIN_LOG_DEBUG("GOAP Event: " + eventName);
    }
}

// =========================================================
// GESTION DES ACTIONS
// =========================================================

void GOAPPlanner::addAction(GOAPActionPtr action) {
    std::unique_lock lock(m_stateMutex);
    m_actions[action->id] = action;
    m_actionList.push_back(action);
    WIN_LOG_INFO("GOAP action added: " + action->name);
}

void GOAPPlanner::addAction(const GOAPAction& action) {
    // Copie manuelle pour �viter le constructeur de copie supprim�
    auto newAction = std::make_shared<GOAPAction>();
    newAction->id = action.id;
    newAction->name = action.name;
    newAction->category = action.category;
    newAction->actionType = action.actionType;
    newAction->baseCost = action.baseCost;
    newAction->currentCost = action.currentCost;
    newAction->dynamicCostFunc = action.dynamicCostFunc;
    newAction->costModifierFunc = action.costModifierFunc;
    newAction->duration = action.duration;
    newAction->priorityValue = action.priorityValue;
    newAction->isInterruptible = action.isInterruptible;
    newAction->isConcurrent = action.isConcurrent;
    newAction->preconditions = action.preconditions;
    newAction->effects = action.effects;
    newAction->negativePreconditions = action.negativePreconditions;
    newAction->probabilisticEffects = action.probabilisticEffects;
    newAction->conditionalEffects = action.conditionalEffects;
    newAction->validatorFunc = action.validatorFunc;
    newAction->startCallback = action.startCallback;
    newAction->updateCallback = action.updateCallback;
    newAction->completeCallback = action.completeCallback;
    newAction->abortCallback = action.abortCallback;
    newAction->customEffectFunc = action.customEffectFunc;
    newAction->interruptCondition = action.interruptCondition;
    newAction->subActions = action.subActions;
    newAction->subActionGenerator = action.subActionGenerator;
    newAction->validationRules = action.validationRules;

    // Pour behaviorTree, on doit faire un move ou cloner
    if (action.behaviorTree) {
        // Note: Dans une impl�mentation r�elle, il faudrait cloner l'arbre
        // Pour l'instant, on ne peut pas copier un unique_ptr
        newAction->behaviorTree = nullptr;
    }

    addAction(newAction);
}

void GOAPPlanner::removeAction(const std::string& id) {
    std::unique_lock lock(m_stateMutex);
    auto it = m_actions.find(id);
    if (it != m_actions.end()) {
        m_actionList.erase(std::remove(m_actionList.begin(), m_actionList.end(), it->second), m_actionList.end());
        m_actions.erase(it);
        WIN_LOG_INFO("GOAP action removed: " + id);
    }
}

GOAPActionPtr GOAPPlanner::getAction(const std::string& id) {
    std::shared_lock lock(m_stateMutex);
    auto it = m_actions.find(id);
    return it != m_actions.end() ? it->second : nullptr;
}

bool GOAPPlanner::hasAction(const std::string& id) const {
    std::shared_lock lock(m_stateMutex);
    return m_actions.count(id) > 0;
}

void GOAPPlanner::clearActions() {
    std::unique_lock lock(m_stateMutex);
    m_actions.clear();
    m_actionList.clear();
}

size_t GOAPPlanner::getActionCount() const {
    std::shared_lock lock(m_stateMutex);
    return m_actions.size();
}

GOAPActionPtr GOAPPlanner::createAction(const std::string& id, const std::string& name) {
    auto action = std::make_shared<GOAPAction>(id, name);
    addAction(action);
    return action;
}

GOAPActionPtr GOAPPlanner::createCustomAction(const std::string& id, const std::string& name,
                                               std::function<void()> customBehavior) {
    auto action = std::make_shared<GOAPAction>(id, name);
    action->setOnStart(customBehavior);
    addAction(action);
    return action;
}

GOAPActionPtr GOAPPlanner::createCompositeAction(const std::string& id, const std::string& name,
                                                  const std::vector<GOAPActionPtr>& subActions) {
    auto action = std::make_shared<GOAPAction>(id, name);
    action->setType(GOAPActionType::Composite);
    for (const auto& sub : subActions) {
        action->addSubAction(sub);
    }
    addAction(action);
    return action;
}

GOAPActionPtr GOAPPlanner::createLoopAction(const std::string& id, const std::string& name,
                                             GOAPActionPtr action, int maxLoops) {
    auto loopAction = std::make_shared<GOAPAction>(id, name);
    loopAction->setType(GOAPActionType::Loop);
    loopAction->addSubAction(action);
    if (maxLoops > 0) loopAction->setCost(maxLoops * action->baseCost);
    addAction(loopAction);
    return loopAction;
}

GOAPActionPtr GOAPPlanner::createParallelAction(const std::string& id, const std::string& name,
                                                 const std::vector<GOAPActionPtr>& subActions) {
    auto action = std::make_shared<GOAPAction>(id, name);
    action->setType(GOAPActionType::Parallel);
    action->setConcurrent(true);
    for (const auto& sub : subActions) {
        action->addSubAction(sub);
    }
    float maxCost = 0.f;
    for (const auto& sub : subActions) maxCost = std::max(maxCost, sub->baseCost);
    action->setCost(maxCost);
    addAction(action);
    return action;
}

// =========================================================
// GESTION DES BUTS
// =========================================================

void GOAPPlanner::addGoal(const GOAPGoal& goal) {
    std::unique_lock lock(m_stateMutex);
    m_goals[goal.id] = goal;
    WIN_LOG_INFO("GOAP goal added: " + goal.name);
}

void GOAPPlanner::addGoal(const std::string& id, const std::string& name, int priority) {
    GOAPGoal goal(id, name);
    goal.setPriority(priority);
    addGoal(goal);
}

void GOAPPlanner::removeGoal(const std::string& id) {
    bool shouldStop = false;
    std::function<void()> deactivateCallback;
    {
        std::unique_lock lock(m_stateMutex);
        auto it = m_goals.find(id);
        if (it == m_goals.end()) return;

        if (m_currentGoal == &it->second) {
            deactivateCallback = it->second.deactivateCallback;
            m_currentGoal = nullptr;
            shouldStop = true;
        }
        m_goals.erase(it);
    }
    if (deactivateCallback) deactivateCallback();
    if (shouldStop) stop();
}

GOAPGoal* GOAPPlanner::getGoal(const std::string& id) {
    std::shared_lock lock(m_stateMutex);
    auto it = m_goals.find(id);
    return it != m_goals.end() ? &it->second : nullptr;
}

bool GOAPPlanner::hasGoal(const std::string& id) const {
    std::shared_lock lock(m_stateMutex);
    return m_goals.count(id) > 0;
}

void GOAPPlanner::clearGoals() {
    std::function<void()> deactivateCallback;
    {
        std::unique_lock lock(m_stateMutex);
        if (m_currentGoal) deactivateCallback = m_currentGoal->deactivateCallback;
        m_goals.clear();
        m_currentGoal = nullptr;
    }
    if (deactivateCallback) deactivateCallback();
    stop();
}

size_t GOAPPlanner::getGoalCount() const {
    std::shared_lock lock(m_stateMutex);
    return m_goals.size();
}

GOAPGoal GOAPPlanner::createGoal(const std::string& id, const std::string& name, int priority) {
    GOAPGoal goal(id, name);
    goal.setPriority(priority);
    return goal;
}

GOAPGoal GOAPPlanner::createCompositeGoal(const std::string& id, const std::string& name,
                                          GOAPGoal::Composition comp, const std::vector<GOAPGoalPtr>& subGoals) {
    GOAPGoal goal(id, name);
    goal.setComposition(comp);
    for (const auto& sub : subGoals) goal.addSubGoal(sub);
    return goal;
}

// =========================================================
// �TAT DU MONDE
// =========================================================

void GOAPPlanner::setBool(const std::string& key, bool value) {
    WorldState oldState;
    WorldState newState;
    std::function<void(const WorldState&, const WorldState&)> stateChanged;
    Blackboard* blackboard;
    {
        std::unique_lock lock(m_stateMutex);
        oldState = m_worldState;
        m_worldState.set(key, value);
        newState = m_worldState;
        stateChanged = m_onStateChanged;
        blackboard = m_globalBlackboard;
    }
    if (blackboard) blackboard->set(key, value);
    if (stateChanged) stateChanged(oldState, newState);
    publishEvent("world_state_changed", {{"key", key}, {"value", value}});
}

void GOAPPlanner::setFloat(const std::string& key, float value) {
    WorldState oldState;
    WorldState newState;
    std::function<void(const WorldState&, const WorldState&)> stateChanged;
    Blackboard* blackboard;
    {
        std::unique_lock lock(m_stateMutex);
        oldState = m_worldState;
        m_worldState.set(key, value);
        newState = m_worldState;
        stateChanged = m_onStateChanged;
        blackboard = m_globalBlackboard;
    }
    if (blackboard) blackboard->set(key, value);
    if (stateChanged) stateChanged(oldState, newState);
}

void GOAPPlanner::setInt(const std::string& key, int value) {
    WorldState oldState;
    WorldState newState;
    std::function<void(const WorldState&, const WorldState&)> stateChanged;
    Blackboard* blackboard;
    {
        std::unique_lock lock(m_stateMutex);
        oldState = m_worldState;
        m_worldState.set(key, value);
        newState = m_worldState;
        stateChanged = m_onStateChanged;
        blackboard = m_globalBlackboard;
    }
    if (blackboard) blackboard->set(key, value);
    if (stateChanged) stateChanged(oldState, newState);
}

bool GOAPPlanner::getBool(const std::string& key, bool def) const {
    std::shared_lock lock(m_stateMutex);
    return m_worldState.getBool(key, def);
}

float GOAPPlanner::getFloat(const std::string& key, float def) const {
    std::shared_lock lock(m_stateMutex);
    return m_worldState.getFloat(key, def);
}

int GOAPPlanner::getInt(const std::string& key, int def) const {
    std::shared_lock lock(m_stateMutex);
    return m_worldState.getInt(key, def);
}

void GOAPPlanner::setState(const WorldState& state) {
    WorldState oldState;
    std::function<void(const WorldState&, const WorldState&)> stateChanged;
    Blackboard* blackboard;
    {
        std::unique_lock lock(m_stateMutex);
        oldState = m_worldState;
        m_worldState = state;
        stateChanged = m_onStateChanged;
        blackboard = m_globalBlackboard;
    }
    if (blackboard) state.toBlackboard(*blackboard);
    if (stateChanged) stateChanged(oldState, state);
}

void GOAPPlanner::syncWithBlackboard() {
    std::unique_lock lock(m_stateMutex);
    if (m_globalBlackboard) m_worldState.fromBlackboard(*m_globalBlackboard);
}

void GOAPPlanner::syncToBlackboard() {
    WorldState state;
    Blackboard* blackboard;
    {
        std::shared_lock lock(m_stateMutex);
        state = m_worldState;
        blackboard = m_globalBlackboard;
    }
    if (blackboard) state.toBlackboard(*blackboard);
}

// =========================================================
// PLANIFICATION
// =========================================================

bool GOAPPlanner::plan() {
    auto startTime = std::chrono::steady_clock::now();

    std::function<void()> deactivateCb;
    std::function<void()> activateCb;
    std::function<void(const std::string&)> goalChangedCb;
    std::string newGoalId;
    bool goalChanged = false;
    bool foundPlan = false;
    bool searchFailed = false;
    bool staleSearch = false;
    std::vector<GOAPActionPtr> foundPlanCopy;

    {
        std::unique_lock lock(m_stateMutex);
        if (m_isPlanning) return false;
        m_isPlanning = true;
    }

    const std::string bestGoalId = selectBestGoalId();

    {
        std::unique_lock lock(m_stateMutex);
        const auto bestGoalIt = m_goals.find(bestGoalId);
        if (bestGoalId.empty() || bestGoalIt == m_goals.end()) {
            WIN_LOG_DEBUG("GOAP: No active goal found");
            m_currentGoal = nullptr;
            m_isExecuting = false;
            m_isPlanning = false;
            return false;
        }

        GOAPGoal* bestGoal = &bestGoalIt->second;
        if (m_currentGoal != bestGoal) {
            if (m_currentGoal) {
                const auto now = std::chrono::steady_clock::now();
                m_currentGoal->totalActiveTime +=
                    std::chrono::duration<float>(now - m_currentGoal->activatedAt).count();
                deactivateCb = m_currentGoal->deactivateCallback;
            }
            m_currentGoal = bestGoal;
            ++m_currentGoal->activationCount;
            m_currentGoal->activatedAt = std::chrono::steady_clock::now();
            activateCb = m_currentGoal->activateCallback;
            goalChanged = true;
            newGoalId = m_currentGoal->id;
            goalChangedCb = m_onGoalChanged;
            WIN_LOG_INFO("GOAP: Goal changed to " + m_currentGoal->name);
            std::unique_lock statsLock(m_statsMutex);
            m_stats.recordGoal(m_currentGoal->id, true, false);
        }

        std::vector<GOAPActionPtr> cachedPlan;
        if (getFromCache(m_worldState, m_currentGoal->id, cachedPlan)) {
            for (auto& act : cachedPlan) {
                if (act) act->reset();
            }
            m_currentPlan = cachedPlan;
            m_currentActionIndex = 0;
            m_isExecuting = true;

            auto duration = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime).count();
            {
                std::unique_lock statsLock(m_statsMutex);
                m_stats.recordPlan(m_currentPlan.size(), duration);
            }

            foundPlan = true;
            foundPlanCopy = m_currentPlan;
            m_isPlanning = false;
        } else {
            const std::string searchGoalId = m_currentGoal->id;
            GOAPGoal goalForSearch = *m_currentGoal;
            const WorldState stateForSearch = m_worldState;
            const std::vector<GOAPActionPtr> actionsForSearch = m_actionList;
            const GOAPPlannerOptions optionsForSearch = m_options;
            lock.unlock();
            auto planOpt = aStarSearch(goalForSearch, stateForSearch, actionsForSearch,
                                       optionsForSearch);
            lock.lock();

            const auto currentGoalIt = m_goals.find(searchGoalId);
            if (currentGoalIt == m_goals.end() ||
                m_currentGoal != &currentGoalIt->second ||
                !(m_worldState == stateForSearch)) {
                m_isPlanning = false;
                staleSearch = true;
            } else if (!planOpt.has_value()) {
                WIN_LOG_WARNING("GOAP: No plan found for goal " + m_currentGoal->name);
                std::unique_lock statsLock(m_statsMutex);
                m_stats.plansFailed++;
                searchFailed = true;
                m_isPlanning = false;
            } else {
                m_currentPlan = planOpt.value();
                for (auto& act : m_currentPlan) {
                    if (act) act->reset();
                }
                m_currentActionIndex = 0;
                m_isExecuting = true;

                addToCache(m_worldState, m_currentGoal->id, m_currentPlan);

                auto duration = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime).count();
                {
                    std::unique_lock statsLock(m_statsMutex);
                    m_stats.recordPlan(m_currentPlan.size(), duration);
                }

                WIN_LOG_INFO("GOAP: Plan found with " + std::to_string(m_currentPlan.size()) + " actions in " +
                             std::to_string(duration * 1000.f) + "ms");
                foundPlan = true;
                foundPlanCopy = m_currentPlan;
                m_isPlanning = false;
            }
        }
    } // <-- m_stateMutex libere AVANT tous les callbacks (evite tout deadlock !)

    if (deactivateCb) deactivateCb();
    if (activateCb) activateCb();
    if (goalChanged && goalChangedCb) goalChangedCb(newGoalId);
    if (staleSearch) return false;
    if (searchFailed) {
        if (m_onPlanFailed) m_onPlanFailed();
        return false;
    }
    if (foundPlan) {
        if (m_onPlanFound) m_onPlanFound(foundPlanCopy);
        return true;
    }
    return false;
}

bool GOAPPlanner::planForGoal(const std::string& goalId) {
    std::function<void()> deactivateCallback;
    std::function<void()> activateCallback;
    {
        std::unique_lock lock(m_stateMutex);
        auto it = m_goals.find(goalId);
        if (it == m_goals.end()) return false;
        if (m_currentGoal) deactivateCallback = m_currentGoal->deactivateCallback;
        m_currentGoal = &it->second;
        ++m_currentGoal->activationCount;
        m_currentGoal->activatedAt = std::chrono::steady_clock::now();
        activateCallback = m_currentGoal->activateCallback;
    }
    if (deactivateCallback) deactivateCallback();
    if (activateCallback) activateCallback();
    return plan();
}

std::future<std::optional<std::vector<GOAPActionPtr>>> GOAPPlanner::planAsync() {
    std::string goalId;
    {
        std::shared_lock lock(m_stateMutex);
        if (m_currentGoal) goalId = m_currentGoal->id;
    }
    if (goalId.empty()) {
        std::promise<std::optional<std::vector<GOAPActionPtr>>> p;
        p.set_value(std::nullopt);
        return p.get_future();
    }
    return planForGoalAsync(goalId);
}

std::future<std::optional<std::vector<GOAPActionPtr>>> GOAPPlanner::planForGoalAsync(const std::string& goalId) {
    std::promise<std::optional<std::vector<GOAPActionPtr>>> promise;
    auto future = promise.get_future();

    {
        std::lock_guard lock(m_queueMutex);
        QueuedPlanRequest request;
        request.goalId = goalId;
        request.promise = std::move(promise);
        m_planQueue.push(std::move(request));
        m_queueCV.notify_one();
    }

    return future;
}

void GOAPPlanner::replan() {
    if (m_isPlanning) return;
    plan();
}

void GOAPPlanner::stop() {
    GOAPActionPtr action;
    std::function<void()> abortCallback;
    std::function<void(const GOAPActionPtr&, GOAPActionStatus)> completeCallback;
    {
        std::unique_lock lock(m_stateMutex);
        if (m_currentActionIndex < m_currentPlan.size()) {
            action = m_currentPlan[m_currentActionIndex];
            if (action) {
                abortCallback = action->abortCallback;
                action->currentStatus = GOAPActionStatus::Aborted;
                completeCallback = m_onActionComplete;
            }
        }
        m_currentPlan.clear();
        m_currentActionIndex = 0;
        m_isExecuting = false;
    }

    if (abortCallback) abortCallback();
    if (completeCallback) completeCallback(action, GOAPActionStatus::Aborted);
}

void GOAPPlanner::cancelPlanning() {
    std::lock_guard lock(m_queueMutex);
    while (!m_planQueue.empty()) {
        m_planQueue.front().promise.set_value(std::nullopt);
        m_planQueue.pop();
    }
}

// =========================================================
// EX�CUTION
// =========================================================

void GOAPPlanner::update(float dt) {
    if (m_isPaused) return;

    m_globalTime += dt;

    if (m_autoReplanEnabled && !m_isPlanning) {
        m_replanTimer += dt;
        if (m_replanTimer >= m_replanInterval) {
            m_replanTimer = 0.f;
            if (!m_isExecuting || m_currentActionIndex >= m_currentPlan.size()) {
                replan();
            } else if (m_currentGoal) {
                const std::string bestGoalId = selectBestGoalId();
                if (!m_currentGoal->isActive(m_worldState) ||
                    m_currentGoal->shouldDeactivate(m_worldState) ||
                    (!bestGoalId.empty() && bestGoalId != m_currentGoal->id)) {
                    WIN_LOG_DEBUG("GOAP: Higher-priority or new goal detected, replanning");
                    replan();
                }
            }
        }
    }

    if (!m_isExecuting || m_currentActionIndex >= m_currentPlan.size()) return;

    auto& action = m_currentPlan[m_currentActionIndex];

    if (action->behaviorTree && m_entity) {
        BTContext ctx;
        if (m_globalBlackboard) ctx.blackboard = *m_globalBlackboard;
        ctx.deltaTime = dt;
        action->behaviorTree->tick(ctx);
        m_worldState.fromBlackboard(ctx.blackboard);
    }

    if (action->currentStatus == GOAPActionStatus::Pending) {
        action->currentStatus = GOAPActionStatus::Running;
        action->elapsedTime = 0.f;
        action->startExecTime = std::chrono::steady_clock::now();
        if (action->startCallback) action->startCallback();
        if (m_onActionStart) m_onActionStart(action);
        WIN_LOG_DEBUG("GOAP: Starting action - " + action->name);
    }

    if (action->updateCallback && !action->isPaused) {
        action->updateCallback(dt);
    }

    if (action->isPaused) {
        return;
    }

    if (action->duration > 0.f) {
        action->elapsedTime += dt;
        if (action->elapsedTime >= action->duration) {
            action->currentStatus = GOAPActionStatus::Success;
        }
    }

    if (action->behaviorTree && action->behaviorTree->getTickCount() > 0) {
        action->currentStatus = GOAPActionStatus::Success;
    }

    if (action->interruptCondition && action->interruptCondition()) {
        action->currentStatus = GOAPActionStatus::Failure;
        WIN_LOG_DEBUG("GOAP: Action interrupted - " + action->name);
    }

    if (action->currentStatus == GOAPActionStatus::Success) {
        auto duration = std::chrono::duration<float>(std::chrono::steady_clock::now() - action->startExecTime).count();

        action->applyEffects(m_worldState);
        action->applyConditionalEffects(m_worldState);
        syncToBlackboard();

        if (action->completeCallback) action->completeCallback(GOAPActionStatus::Success);
        if (m_onActionComplete) m_onActionComplete(action, GOAPActionStatus::Success);

        updateActionLearning(action, true, duration);
        {
            std::unique_lock statsLock(m_statsMutex);
            m_stats.actionsExecuted++;
            m_stats.avgActionTime = m_stats.avgActionTime * 0.9f + duration * 0.1f;
        }

        WIN_LOG_DEBUG("GOAP: Action completed - " + action->name + " (" +
                      std::to_string(duration * 1000.f) + "ms)");

        m_currentActionIndex++;

        if (m_currentActionIndex >= m_currentPlan.size()) {
            m_isExecuting = false;
            {
                std::unique_lock statsLock(m_statsMutex);
                m_stats.plansExecuted++;
                if (m_currentGoal) m_stats.recordGoal(m_currentGoal->id, false, true);
            }
            if (m_currentGoal) {
                auto doneCb = m_currentGoal->completeCallback;
                WIN_LOG_INFO("GOAP: Goal completed - " + m_currentGoal->name);
                m_currentGoal = nullptr;
                if (doneCb) doneCb();
            }
        }

        if (m_onPlanProgress) m_onPlanProgress(getPlanProgress());
    }

    if (action->currentStatus == GOAPActionStatus::Failure) {
        auto duration = std::chrono::duration<float>(std::chrono::steady_clock::now() - action->startExecTime).count();

        if (action->completeCallback) action->completeCallback(GOAPActionStatus::Failure);
        if (m_onActionComplete) m_onActionComplete(action, GOAPActionStatus::Failure);

        updateActionLearning(action, false, duration);

        WIN_LOG_WARNING("GOAP: Action failed - " + action->name);
        replan();
    }
}

void GOAPPlanner::executePlan() {
    std::unique_lock lock(m_stateMutex);
    if (!m_isExecuting && !m_currentPlan.empty()) {
        m_currentActionIndex = 0;
        m_isExecuting = true;
    }
}

void GOAPPlanner::skipCurrentAction() {
    std::unique_lock lock(m_stateMutex);
    if (m_currentActionIndex < m_currentPlan.size()) {
        auto& action = m_currentPlan[m_currentActionIndex];
        action->currentStatus = GOAPActionStatus::Success;
    }
}

// =========================================================
// �TAT
// =========================================================

float GOAPPlanner::getPlanProgress() const {
    std::shared_lock lock(m_stateMutex);
    return m_currentPlan.empty() ? 0.f : static_cast<float>(m_currentActionIndex) / m_currentPlan.size();
}

std::string GOAPPlanner::getCurrentActionName() const {
    std::shared_lock lock(m_stateMutex);
    if (m_currentActionIndex < m_currentPlan.size()) {
        return m_currentPlan[m_currentActionIndex]->name;
    }
    return "";
}

GOAPActionPtr GOAPPlanner::getCurrentAction() {
    std::shared_lock lock(m_stateMutex);
    if (m_currentActionIndex < m_currentPlan.size()) {
        return m_currentPlan[m_currentActionIndex];
    }
    return nullptr;
}

void GOAPPlanner::resetStats() {
    std::unique_lock lock(m_statsMutex);
    m_stats.reset();
}

// =========================================================
// SAUVEGARDE
// =========================================================

nlohmann::json GOAPPlanner::toJson() const {
    std::shared_lock lock(m_stateMutex);
    nlohmann::json j;
    j["worldState"] = m_worldState.toJson();
    j["stats"] = m_stats.toJson();
    j["options"]["maxPlanDepth"] = m_options.maxPlanDepth;
    j["options"]["maxPlanningTime"] = m_options.maxPlanningTime;
    j["options"]["replanInterval"] = m_replanInterval;
    j["options"]["cacheDuration"] = m_options.cacheDuration;
    j["options"]["useLearning"] = m_options.useLearning;
    j["options"]["useCache"] = m_options.useCache;
    return j;
}

bool GOAPPlanner::fromJson(const nlohmann::json& j) {
    std::unique_lock lock(m_stateMutex);
    if (j.contains("worldState")) m_worldState.fromJson(j["worldState"]);
    if (j.contains("stats")) m_stats.fromJson(j["stats"]);
    if (j.contains("options")) {
        m_options.maxPlanDepth = j["options"].value("maxPlanDepth", 50);
        m_options.maxPlanningTime = j["options"].value("maxPlanningTime", 1.f);
        m_replanInterval = j["options"].value("replanInterval", 0.5f);
        m_options.cacheDuration = j["options"].value("cacheDuration", 5.f);
        m_options.useLearning = j["options"].value("useLearning", true);
        m_options.useCache = j["options"].value("useCache", true);
    }
    return true;
}

bool GOAPPlanner::saveToFile(const std::string& path) {
    try {
        std::ofstream file(path);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        WIN_LOG_INFO("GOAPPlanner saved to " + path);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to save GOAPPlanner: " + std::string(e.what()));
        return false;
    }
}

bool GOAPPlanner::loadFromFile(const std::string& path) {
    try {
        std::ifstream file(path);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        return fromJson(j);
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to load GOAPPlanner: " + std::string(e.what()));
        return false;
    }
}

bool GOAPPlanner::saveStatsToFile(const std::string& path) {
    try {
        std::ofstream file(path);
        if (!file.is_open()) return false;
        file << m_stats.toJson().dump(4);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to save GOAP stats: " + std::string(e.what()));
        return false;
    }
}

bool GOAPPlanner::loadStatsFromFile(const std::string& path) {
    try {
        std::ifstream file(path);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        m_stats.fromJson(j);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to load GOAP stats: " + std::string(e.what()));
        return false;
    }
}

std::string GOAPPlanner::exportPlanToString() const {
    std::shared_lock lock(m_stateMutex);
    std::stringstream ss;
    ss << "Plan for goal: " << (m_currentGoal ? m_currentGoal->name : "None") << "\n";
    for (size_t i = 0; i < m_currentPlan.size(); i++) {
        ss << "  " << i << ". " << m_currentPlan[i]->name;
        if (i == m_currentActionIndex) ss << " [EXECUTING]";
        ss << "\n";
    }
    return ss.str();
}

// =========================================================
// DEBUG ET VISUALISATION
// =========================================================

void GOAPPlanner::printState() const {
    std::shared_lock lock(m_stateMutex);
    WIN_LOG_INFO("=== GOAP Planner State ===");
    WIN_LOG_INFO("Current goal: " + (m_currentGoal ? m_currentGoal->name : "None"));
    WIN_LOG_INFO("Executing: " + std::string(m_isExecuting ? "Yes" : "No"));
    WIN_LOG_INFO("Planning: " + std::string(m_isPlanning ? "Yes" : "No"));
    WIN_LOG_INFO("Paused: " + std::string(m_isPaused ? "Yes" : "No"));
    WIN_LOG_INFO("Plan size: " + std::to_string(m_currentPlan.size()));
    WIN_LOG_INFO("Action index: " + std::to_string(m_currentActionIndex));
    WIN_LOG_INFO("Progress: " + std::to_string(getPlanProgress() * 100.f) + "%");
    WIN_LOG_INFO("Auto replan: " + std::string(m_autoReplanEnabled ? "Yes" : "No"));
    WIN_LOG_INFO("Learning: " + std::string(m_options.useLearning ? "Yes" : "No"));
    WIN_LOG_INFO("Cache size: " + std::to_string(m_planCache.size()));
    WIN_LOG_INFO("Actions: " + std::to_string(m_actions.size()));
    WIN_LOG_INFO("Goals: " + std::to_string(m_goals.size()));
    WIN_LOG_INFO("===========================");
}

void GOAPPlanner::printPlan() const {
    std::shared_lock lock(m_stateMutex);
    WIN_LOG_INFO("\n=== GOAP PLAN ===");
    if (m_currentGoal) {
        WIN_LOG_INFO("Goal: " + m_currentGoal->name);
        WIN_LOG_INFO("Progress: " + std::to_string(m_currentGoal->getProgress(m_worldState) * 100.f) + "%");
    }
    for (size_t i = 0; i < m_currentPlan.size(); i++) {
        std::string marker = (i == m_currentActionIndex) ? "-> " : "   ";
        WIN_LOG_INFO(marker + std::to_string(i) + ": " + m_currentPlan[i]->name +
                     " (cost: " + std::to_string(m_currentPlan[i]->currentCost) +
                     ", type: " + std::to_string(static_cast<int>(m_currentPlan[i]->actionType)) + ")");
    }
    WIN_LOG_INFO("=================");
}

void GOAPPlanner::printStats() const {
    std::shared_lock lock(m_statsMutex);
    WIN_LOG_INFO("\n=== GOAP STATS ===");
    WIN_LOG_INFO("Plans generated: " + std::to_string(m_stats.plansGenerated));
    WIN_LOG_INFO("Plans executed: " + std::to_string(m_stats.plansExecuted));
    WIN_LOG_INFO("Plans failed: " + std::to_string(m_stats.plansFailed));
    WIN_LOG_INFO("Plans cached: " + std::to_string(m_stats.plansCached));
    WIN_LOG_INFO("Actions executed: " + std::to_string(m_stats.actionsExecuted));
    WIN_LOG_INFO("Max plan depth: " + std::to_string(m_stats.maxPlanDepth));
    WIN_LOG_INFO("Avg plan depth: " + std::to_string(m_stats.avgPlanDepth));
    WIN_LOG_INFO("Avg planning time: " + std::to_string(m_stats.avgPlanningTime * 1000.f) + "ms");
    WIN_LOG_INFO("Max planning time: " + std::to_string(m_stats.maxPlanningTime * 1000.f) + "ms");
    WIN_LOG_INFO("Min planning time: " + std::to_string(m_stats.minPlanningTime * 1000.f) + "ms");
    WIN_LOG_INFO("Avg action time: " + std::to_string(m_stats.avgActionTime * 1000.f) + "ms");

    WIN_LOG_INFO("\nAction usage:");
    for (const auto& [action, count] : m_stats.actionUsage) {
        float successRate = 0.f;
        if (m_stats.actionSuccess.count(action) && count > 0) {
            successRate = 100.f * m_stats.actionSuccess.at(action) / count;
        }
        WIN_LOG_INFO("  - " + action + ": " + std::to_string(count) +
                     " (success: " + std::to_string(successRate) + "%)");
    }

    WIN_LOG_INFO("\nGoal activation:");
    for (const auto& [goal, count] : m_stats.goalActivation) {
        int completions = m_stats.goalCompletion.count(goal) ? m_stats.goalCompletion.at(goal) : 0;
        WIN_LOG_INFO("  - " + goal + ": activated " + std::to_string(count) +
                     ", completed " + std::to_string(completions));
    }
    WIN_LOG_INFO("===============");
}

void GOAPPlanner::printActions() const {
    std::shared_lock lock(m_stateMutex);
    WIN_LOG_INFO("\n=== GOAP ACTIONS ===");
    for (const auto& [id, action] : m_actions) {
        WIN_LOG_INFO("  - " + id + ": " + action->name);
        WIN_LOG_INFO("    Cost: " + std::to_string(action->baseCost) +
                     ", Duration: " + std::to_string(action->duration) +
                     ", Priority: " + std::to_string(action->priorityValue));
        WIN_LOG_INFO("    Preconditions: " + std::to_string(action->preconditions.bools.size()) +
                     " bools, " + std::to_string(action->preconditions.floats.size()) +
                     " floats, " + std::to_string(action->preconditions.ints.size()) + " ints");
        WIN_LOG_INFO("    Effects: " + std::to_string(action->effects.bools.size()) +
                     " bools, " + std::to_string(action->effects.floats.size()) +
                     " floats, " + std::to_string(action->effects.ints.size()) + " ints");
    }
    WIN_LOG_INFO("=================");
}

void GOAPPlanner::printGoals() const {
    std::shared_lock lock(m_stateMutex);
    WIN_LOG_INFO("\n=== GOAP GOALS ===");
    for (const auto& [id, goal] : m_goals) {
        WIN_LOG_INFO("  - " + id + ": " + goal.name);
        WIN_LOG_INFO("    Priority: " + std::to_string(goal.priorityValue) +
                     ", Desirability: " + std::to_string(goal.desirabilityValue));
        WIN_LOG_INFO("    Targets: " + std::to_string(goal.targetState.bools.size()) +
                     " bools, " + std::to_string(goal.targetState.floats.size()) +
                     " floats, " + std::to_string(goal.targetState.ints.size()) + " ints");
    }
    WIN_LOG_INFO("===============");
}

void GOAPPlanner::dumpCache() const {
    std::shared_lock lock(m_cacheMutex);
    WIN_LOG_INFO("\n=== GOAP CACHE ===");
    WIN_LOG_INFO("Cache size: " + std::to_string(m_planCache.size()));
    for (size_t i = 0; i < m_planCache.size(); i++) {
        WIN_LOG_INFO("Entry " + std::to_string(i) + ": goal=" + m_planCache[i].goalId +
                     ", plan_size=" + std::to_string(m_planCache[i].plan.size()) +
                     ", use_count=" + std::to_string(m_planCache[i].useCount));
    }
    WIN_LOG_INFO("=================");
}

void GOAPPlanner::visualizePlan(std::ostream& os) const {
    std::shared_lock lock(m_stateMutex);
    os << "Plan Visualization:\n";
    os << "==================\n";
    if (m_currentGoal) {
        os << "Goal: " << m_currentGoal->name << "\n";
    }
    for (size_t i = 0; i < m_currentPlan.size(); i++) {
        os << "  [" << i << "] " << m_currentPlan[i]->name;
        if (m_currentPlan[i]->actionType != GOAPActionType::Atomic) {
            os << " (type: " << static_cast<int>(m_currentPlan[i]->actionType) << ")";
        }
        os << "\n";
        if (!m_currentPlan[i]->subActions.empty()) {
            for (size_t j = 0; j < m_currentPlan[i]->subActions.size(); j++) {
                os << "      - sub[" << j << "]: " << m_currentPlan[i]->subActions[j]->name << "\n";
            }
        }
    }
}

void GOAPPlanner::exportPlanToDot(const std::string& filename) const {
    std::shared_lock lock(m_stateMutex);
    std::ofstream file(filename);
    if (!file.is_open()) return;

    file << "digraph GOAPPlan {\n";
    file << "  rankdir=LR;\n";
    file << "  node [shape=box, style=filled, fillcolor=lightblue];\n";

    if (m_currentGoal) {
        file << "  goal [label=\"Goal: " << m_currentGoal->name << "\", fillcolor=lightgreen];\n";
    }

    for (size_t i = 0; i < m_currentPlan.size(); i++) {
        std::string color = (i == m_currentActionIndex) ? "gold" : "lightblue";
        file << "  action" << i << " [label=\"" << m_currentPlan[i]->name << "\\n(cost: "
             << m_currentPlan[i]->currentCost << ")\", fillcolor=" << color << "];\n";
        if (i > 0) {
            file << "  action" << (i-1) << " -> action" << i << ";\n";
        } else if (m_currentGoal) {
            file << "  goal -> action0;\n";
        }
    }

    file << "}\n";
    file.close();
    WIN_LOG_INFO("Plan exported to " + filename);
}

// =========================================================
// UTILITAIRES
// =========================================================

void GOAPPlanner::reset() {
    std::function<void()> deactivateCallback;
    {
        std::unique_lock lock(m_stateMutex);
        m_worldState.clear();
        m_currentPlan.clear();
        m_currentActionIndex = 0;
        if (m_currentGoal) deactivateCallback = m_currentGoal->deactivateCallback;
        m_currentGoal = nullptr;
        m_isExecuting = false;
        m_isPlanning = false;
        m_replanTimer = 0.f;
        m_globalTime = 0.f;
    }
    clearCache();
    if (deactivateCallback) deactivateCallback();
}

void GOAPPlanner::clearCache() {
    std::unique_lock lock(m_cacheMutex);
    m_planCache.clear();
}

void GOAPPlanner::warmupCache(int iterations) {
    WIN_LOG_INFO("Warming up GOAP cache with " + std::to_string(iterations) + " iterations");
    for (int i = 0; i < iterations; i++) {
        WorldState testState = m_worldState;
        if (m_currentGoal) {
            auto planOpt = aStarSearch(*m_currentGoal);
            if (planOpt) {
                addToCache(testState, m_currentGoal->id, *planOpt);
            }
        }
    }
    WIN_LOG_INFO("Cache warmup complete. Size: " + std::to_string(m_planCache.size()));
}

void GOAPPlanner::profile() {
    WIN_LOG_INFO("=== GOAP Planner Profile ===");
    WIN_LOG_INFO("Actions: " + std::to_string(m_actionList.size()));
    WIN_LOG_INFO("Goals: " + std::to_string(m_goals.size()));
    WIN_LOG_INFO("Cache size: " + std::to_string(m_planCache.size()));
    WIN_LOG_INFO("Plan cache enabled: " + std::string(m_options.useCache ? "Yes" : "No"));
    WIN_LOG_INFO("Learning enabled: " + std::string(m_options.useLearning ? "Yes" : "No"));
    WIN_LOG_INFO("Max plan depth: " + std::to_string(m_options.maxPlanDepth));
    WIN_LOG_INFO("Max planning time: " + std::to_string(m_options.maxPlanningTime * 1000.f) + "ms");
    WIN_LOG_INFO("Replan interval: " + std::to_string(m_replanInterval * 1000.f) + "ms");
    printStats();
}

// =========================================================
// BUILDERS
// =========================================================

GOAPActionBuilder::GOAPActionBuilder(const std::string& id, const std::string& name) {
    m_action = std::make_shared<GOAPAction>(id, name);
}

GOAPActionBuilder& GOAPActionBuilder::cost(float c) { m_action->setCost(c); return *this; }
GOAPActionBuilder& GOAPActionBuilder::duration(float d) { m_action->setDuration(d); return *this; }
GOAPActionBuilder& GOAPActionBuilder::priority(int p) { m_action->setPriority(p); return *this; }
GOAPActionBuilder& GOAPActionBuilder::category(const std::string& cat) { m_action->setCategory(cat); return *this; }
GOAPActionBuilder& GOAPActionBuilder::type(GOAPActionType t) { m_action->setType(t); return *this; }
GOAPActionBuilder& GOAPActionBuilder::interruptible(bool i) { m_action->setInterruptible(i); return *this; }
GOAPActionBuilder& GOAPActionBuilder::concurrent(bool c) { m_action->setConcurrent(c); return *this; }

GOAPActionBuilder& GOAPActionBuilder::addPrecondition(const std::string& key, bool value) {
    m_action->addPrecondition(key, value); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::addPrecondition(const std::string& key, float value) {
    m_action->addPrecondition(key, value); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::addPrecondition(const std::string& key, int value) {
    m_action->addPrecondition(key, value); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::addNegativePrecondition(const std::string& key, bool value) {
    m_action->addNegativePrecondition(key, value); return *this;
}

GOAPActionBuilder& GOAPActionBuilder::addEffect(const std::string& key, bool value) {
    m_action->addEffect(key, value); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::addEffect(const std::string& key, float value) {
    m_action->addEffect(key, value); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::addEffect(const std::string& key, int value) {
    m_action->addEffect(key, value); return *this;
}

GOAPActionBuilder& GOAPActionBuilder::addProbabilisticEffect(const WorldState& effect, float probability) {
    m_action->addProbabilisticEffect(effect, probability); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::addConditionalEffect(std::function<bool(const WorldState&)> cond, const WorldState& effect) {
    m_action->addConditionalEffect(cond, effect); return *this;
}

GOAPActionBuilder& GOAPActionBuilder::addSubAction(GOAPActionPtr action) {
    m_action->addSubAction(action); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::setSubActionGenerator(std::function<void(std::vector<GOAPActionPtr>&)> gen) {
    m_action->setSubActionGenerator(gen); return *this;
}

GOAPActionBuilder& GOAPActionBuilder::onStart(std::function<void()> cb) {
    m_action->setOnStart(cb); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::onUpdate(std::function<void(float)> cb) {
    m_action->setOnUpdate(cb); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::onComplete(std::function<void(GOAPActionStatus)> cb) {
    m_action->setOnComplete(cb); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::onAbort(std::function<void()> cb) {
    m_action->setOnAbort(cb); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::setBehavior(BTNodePtr bt) {
    m_action->setBehavior(std::move(bt)); return *this;
}
GOAPActionBuilder& GOAPActionBuilder::setValidator(std::function<bool(const WorldState&)> cb) {
    m_action->setValidator(cb); return *this;
}

GOAPActionPtr GOAPActionBuilder::build() { return m_action; }

GOAPGoalBuilder::GOAPGoalBuilder(const std::string& id, const std::string& name) : m_goal(id, name) {}

GOAPGoalBuilder& GOAPGoalBuilder::priority(int p) { m_goal.setPriority(p); return *this; }
GOAPGoalBuilder& GOAPGoalBuilder::desirability(float d) { m_goal.setDesirability(d); return *this; }
GOAPGoalBuilder& GOAPGoalBuilder::urgency(float u, float decay) { m_goal.setUrgency(u, decay); return *this; }
GOAPGoalBuilder& GOAPGoalBuilder::category(const std::string& cat) { m_goal.setCategory(cat); return *this; }

GOAPGoalBuilder& GOAPGoalBuilder::addTarget(const std::string& key, bool value) {
    m_goal.addTarget(key, value); return *this;
}
GOAPGoalBuilder& GOAPGoalBuilder::addTarget(const std::string& key, float value) {
    m_goal.addTarget(key, value); return *this;
}
GOAPGoalBuilder& GOAPGoalBuilder::addTarget(const std::string& key, int value) {
    m_goal.addTarget(key, value); return *this;
}
GOAPGoalBuilder& GOAPGoalBuilder::addActivation(const std::string& key, bool value) {
    m_goal.addActivation(key, value); return *this;
}
GOAPGoalBuilder& GOAPGoalBuilder::addDeactivation(const std::string& key, bool value) {
    m_goal.addDeactivation(key, value); return *this;
}

GOAPGoalBuilder& GOAPGoalBuilder::setComposition(GOAPGoal::Composition comp) {
    m_goal.setComposition(comp); return *this;
}
GOAPGoalBuilder& GOAPGoalBuilder::addSubGoal(GOAPGoalPtr goal, float weight) {
    m_goal.addSubGoal(goal, weight); return *this;
}

GOAPGoalBuilder& GOAPGoalBuilder::onActivate(std::function<void()> cb) {
    m_goal.setOnActivate(cb); return *this;
}
GOAPGoalBuilder& GOAPGoalBuilder::onDeactivate(std::function<void()> cb) {
    m_goal.setOnDeactivate(cb); return *this;
}
GOAPGoalBuilder& GOAPGoalBuilder::onComplete(std::function<void()> cb) {
    m_goal.setOnComplete(cb); return *this;
}
GOAPGoalBuilder& GOAPGoalBuilder::onProgress(std::function<void(float)> cb) {
    m_goal.setOnProgress(cb); return *this;
}

GOAPGoal GOAPGoalBuilder::build() { return m_goal; }

} // namespace AI
} // namespace win