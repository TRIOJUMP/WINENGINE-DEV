// win/Gameplay/QuestSystem.cpp
#include <win/Gameplay/QuestSystem.hpp>
#include <win/Audio/AudioManager.hpp>
#include <iostream>
#include <filesystem>
#include <chrono>
#include <sstream>

namespace win {
namespace Quest {

// =========================================================
// FONCTIONS DUMMY
// =========================================================

static sf::Font& getDummyFont() {
    static sf::Font font;
    static bool initialized = false;
    if (!initialized) {
        initialized = true;
    }
    return font;
}

static sf::Texture& getDummyTexture() {
    static sf::Texture texture;
    static bool initialized = false;
    if (!initialized) {
        initialized = texture.resize({1, 1});   // resize() renvoie un bool : en cas d'echec on reessaiera
    }
    return texture;
}

// =========================================================
// QUEST OBJECTIVE IMPLEMENTATIONS
// =========================================================

nlohmann::json QuestObjective::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["type"] = (int)type;
    j["target"] = target;
    j["required"] = required;
    j["current"] = current;
    j["description"] = description;
    j["position"] = {{"x", position.x}, {"y", position.y}};
    j["radius"] = radius;
    j["optional"] = optional;
    j["hidden"] = hidden;
    j["timeLimit"] = timeLimit;
    j["timeRemaining"] = timeRemaining;
    if (!subObjectives.empty()) {
        for (const auto& sub : subObjectives) j["subObjectives"].push_back(sub.toJson());
    }
    return j;
}

QuestObjective QuestObjective::fromJson(const nlohmann::json& j) {
    QuestObjective obj;
    obj.id = j.value("id", "");
    obj.type = (ObjectiveType)j.value("type", 0);
    obj.target = j.value("target", "");
    obj.required = j.value("required", 1);
    obj.current = j.value("current", 0);
    obj.description = j.value("description", "");
    if (j.contains("position")) {
        obj.position.x = j["position"].value("x", 0.f);
        obj.position.y = j["position"].value("y", 0.f);
    }
    obj.radius = j.value("radius", 100.f);
    obj.optional = j.value("optional", false);
    obj.hidden = j.value("hidden", false);
    obj.timeLimit = j.value("timeLimit", 0.f);
    obj.timeRemaining = j.value("timeRemaining", obj.timeLimit);
    if (j.contains("subObjectives")) {
        for (const auto& sub : j["subObjectives"]) {
            obj.subObjectives.push_back(fromJson(sub));
        }
    }
    return obj;
}

void QuestObjective::toIni(CSimpleIniA& ini, const std::string& prefix) const {
    ini.SetValue(prefix.c_str(), "id", id.c_str());
    ini.SetLongValue(prefix.c_str(), "type", (int)type);
    ini.SetValue(prefix.c_str(), "target", target.c_str());
    ini.SetLongValue(prefix.c_str(), "required", required);
    ini.SetLongValue(prefix.c_str(), "current", current);
    ini.SetValue(prefix.c_str(), "description", description.c_str());
    ini.SetDoubleValue(prefix.c_str(), "posX", position.x);
    ini.SetDoubleValue(prefix.c_str(), "posY", position.y);
    ini.SetDoubleValue(prefix.c_str(), "radius", radius);
    ini.SetBoolValue(prefix.c_str(), "optional", optional);
    ini.SetBoolValue(prefix.c_str(), "hidden", hidden);
    ini.SetDoubleValue(prefix.c_str(), "timeLimit", timeLimit);
}

QuestObjective QuestObjective::fromIni(CSimpleIniA& ini, const std::string& prefix) {
    QuestObjective obj;
    obj.id = ini.GetValue(prefix.c_str(), "id", "");
    obj.type = (ObjectiveType)ini.GetLongValue(prefix.c_str(), "type", 0);
    obj.target = ini.GetValue(prefix.c_str(), "target", "");
    obj.required = (int)ini.GetLongValue(prefix.c_str(), "required", 1);
    obj.current = (int)ini.GetLongValue(prefix.c_str(), "current", 0);
    obj.description = ini.GetValue(prefix.c_str(), "description", "");
    obj.position.x = (float)ini.GetDoubleValue(prefix.c_str(), "posX", 0.0);
    obj.position.y = (float)ini.GetDoubleValue(prefix.c_str(), "posY", 0.0);
    obj.radius = (float)ini.GetDoubleValue(prefix.c_str(), "radius", 100.0);
    obj.optional = ini.GetBoolValue(prefix.c_str(), "optional", false);
    obj.hidden = ini.GetBoolValue(prefix.c_str(), "hidden", false);
    obj.timeLimit = (float)ini.GetDoubleValue(prefix.c_str(), "timeLimit", 0.0);
    return obj;
}

// =========================================================
// QUEST CONDITION IMPLEMENTATIONS
// =========================================================

bool QuestCondition::check() const {
    bool result = false;
    switch (type) {
        case ConditionType::Random: {
            static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
            std::uniform_int_distribution<int> dist(0, 99);
            result = dist(rng) < value;
            break;
        }
        case ConditionType::Custom:
            if (customCheck) result = customCheck();
            break;
        default:
            result = true;
            break;
    }
    return inverted ? !result : result;
}

bool QuestCondition::check(const QuestManager* manager) const {
    return manager ? manager->evaluateCondition(*this) : check();
}

nlohmann::json QuestCondition::toJson() const {
    nlohmann::json j;
    j["type"] = (int)type;
    j["target"] = target;
    j["value"] = value;
    j["value2"] = value2;
    j["strValue"] = strValue;
    j["inverted"] = inverted;
    return j;
}

QuestCondition QuestCondition::fromJson(const nlohmann::json& j) {
    QuestCondition cond;
    cond.type = (ConditionType)j.value("type", 0);
    cond.target = j.value("target", "");
    cond.value = j.value("value", 0);
    cond.value2 = j.value("value2", 0);
    cond.strValue = j.value("strValue", "");
    cond.inverted = j.value("inverted", false);
    return cond;
}

void QuestCondition::toIni(CSimpleIniA& ini, const std::string& prefix) const {
    ini.SetLongValue(prefix.c_str(), "type", (int)type);
    ini.SetValue(prefix.c_str(), "target", target.c_str());
    ini.SetLongValue(prefix.c_str(), "value", value);
    ini.SetLongValue(prefix.c_str(), "value2", value2);
    ini.SetValue(prefix.c_str(), "strValue", strValue.c_str());
    ini.SetBoolValue(prefix.c_str(), "inverted", inverted);
}

QuestCondition QuestCondition::fromIni(CSimpleIniA& ini, const std::string& prefix) {
    QuestCondition cond;
    cond.type = (ConditionType)ini.GetLongValue(prefix.c_str(), "type", 0);
    cond.target = ini.GetValue(prefix.c_str(), "target", "");
    cond.value = (int)ini.GetLongValue(prefix.c_str(), "value", 0);
    cond.value2 = (int)ini.GetLongValue(prefix.c_str(), "value2", 0);
    cond.strValue = ini.GetValue(prefix.c_str(), "strValue", "");
    cond.inverted = ini.GetBoolValue(prefix.c_str(), "inverted", false);
    return cond;
}

// =========================================================
// QUEST REWARD IMPLEMENTATIONS
// =========================================================

void QuestReward::give() const {
    if (customReward && type == RewardType::Custom) {
        customReward();
    }
}

nlohmann::json QuestReward::toJson() const {
    nlohmann::json j;
    j["type"] = (int)type;
    j["target"] = target;
    j["amount"] = amount;
    if (random) {
        j["minAmount"] = minAmount;
        j["maxAmount"] = maxAmount;
    }
    j["random"] = random;
    j["chance"] = chance;
    j["isChoice"] = isChoice;
    if (isChoice && !choices.empty()) {
        for (const auto& c : choices) j["choices"].push_back(c.toJson());
    }
    return j;
}

QuestReward QuestReward::fromJson(const nlohmann::json& j) {
    QuestReward reward;
    reward.type = (RewardType)j.value("type", 0);
    reward.target = j.value("target", "");
    reward.amount = j.value("amount", 1);
    reward.minAmount = j.value("minAmount", 1);
    reward.maxAmount = j.value("maxAmount", 1);
    reward.random = j.value("random", false);
    reward.chance = j.value("chance", 1.f);
    reward.isChoice = j.value("isChoice", false);
    if (reward.isChoice && j.contains("choices")) {
        for (const auto& c : j["choices"]) reward.choices.push_back(fromJson(c));
    }
    return reward;
}

void QuestReward::toIni(CSimpleIniA& ini, const std::string& prefix) const {
    ini.SetLongValue(prefix.c_str(), "type", (int)type);
    ini.SetValue(prefix.c_str(), "target", target.c_str());
    ini.SetLongValue(prefix.c_str(), "amount", amount);
    if (random) {
        ini.SetLongValue(prefix.c_str(), "minAmount", minAmount);
        ini.SetLongValue(prefix.c_str(), "maxAmount", maxAmount);
    }
    ini.SetBoolValue(prefix.c_str(), "random", random);
    ini.SetDoubleValue(prefix.c_str(), "chance", chance);
    ini.SetBoolValue(prefix.c_str(), "isChoice", isChoice);
}

QuestReward QuestReward::fromIni(CSimpleIniA& ini, const std::string& prefix) {
    QuestReward reward;
    reward.type = (RewardType)ini.GetLongValue(prefix.c_str(), "type", 0);
    reward.target = ini.GetValue(prefix.c_str(), "target", "");
    reward.amount = (int)ini.GetLongValue(prefix.c_str(), "amount", 1);
    reward.minAmount = (int)ini.GetLongValue(prefix.c_str(), "minAmount", 1);
    reward.maxAmount = (int)ini.GetLongValue(prefix.c_str(), "maxAmount", 1);
    reward.random = ini.GetBoolValue(prefix.c_str(), "random", false);
    reward.chance = (float)ini.GetDoubleValue(prefix.c_str(), "chance", 1.0);
    reward.isChoice = ini.GetBoolValue(prefix.c_str(), "isChoice", false);
    return reward;
}

// =========================================================
// QUEST PRESETS IMPLEMENTATIONS
// =========================================================

QuestObjective QuestPresets::collect(std::string item, int count) {
    QuestObjective obj;
    obj.id = "collect_" + item;
    obj.type = ObjectiveType::Collect;
    obj.target = item;
    obj.required = count;
    obj.description = "Collectez " + std::to_string(count) + " " + item;
    return obj;
}

QuestObjective QuestPresets::reach(sf::Vector2f pos, float radius) {
    QuestObjective obj;
    obj.id = "reach_position";
    obj.type = ObjectiveType::Reach;
    obj.position = pos;
    obj.radius = radius;
    obj.description = "Atteignez la zone indiquée";
    return obj;
}

QuestObjective QuestPresets::wait(float seconds) {
    QuestObjective obj;
    obj.id = "wait_timer";
    obj.type = ObjectiveType::Timer;
    obj.required = (int)seconds;
    obj.timeLimit = seconds;
    obj.description = "Attendez " + std::to_string(seconds) + " secondes";
    return obj;
}

QuestObjective QuestPresets::talkTo(std::string npcId) {
    QuestObjective obj;
    obj.id = "talk_" + npcId;
    obj.type = ObjectiveType::Talk;
    obj.target = npcId;
    obj.required = 1;
    obj.description = "Parlez à " + npcId;
    return obj;
}

QuestObjective QuestPresets::useItem(std::string itemId, int count) {
    QuestObjective obj;
    obj.id = "use_" + itemId;
    obj.type = ObjectiveType::UseItem;
    obj.target = itemId;
    obj.required = count;
    obj.description = "Utilisez " + std::to_string(count) + " " + itemId;
    return obj;
}

QuestObjective QuestPresets::earnGold(int amount) {
    QuestObjective obj;
    obj.id = "earn_gold";
    obj.type = ObjectiveType::Currency;
    obj.target = "gold";
    obj.required = amount;
    obj.description = "Gagnez " + std::to_string(amount) + " pièces";
    return obj;
}

QuestObjective QuestPresets::reachLevel(int level) {
    QuestObjective obj;
    obj.id = "reach_level";
    obj.type = ObjectiveType::Level;
    obj.required = level;
    obj.description = "Atteignez le niveau " + std::to_string(level);
    return obj;
}

QuestObjective QuestPresets::reachScore(int score) {
    QuestObjective obj;
    obj.id = "reach_score";
    obj.type = ObjectiveType::Score;
    obj.required = score;
    obj.description = "Atteignez " + std::to_string(score) + " points";
    return obj;
}

QuestObjective QuestPresets::travelDistance(float meters) {
    QuestObjective obj;
    obj.id = "travel_distance";
    obj.type = ObjectiveType::Distance;
    obj.required = (int)meters;
    obj.description = "Parcourez " + std::to_string(meters) + " mètres";
    return obj;
}

QuestObjective QuestPresets::interact(std::string objectId, int count) {
    QuestObjective obj;
    obj.id = "interact_" + objectId;
    obj.type = ObjectiveType::Interact;
    obj.target = objectId;
    obj.required = count;
    obj.description = "Interagissez avec " + objectId + " (" + std::to_string(count) + " fois)";
    return obj;
}

QuestObjective QuestPresets::any(std::string name, int count) {
    QuestObjective obj;
    obj.id = "any_" + name;
    obj.type = ObjectiveType::Any;
    obj.required = count;
    obj.description = name + " : " + std::to_string(count);
    return obj;
}

QuestObjective QuestPresets::deliver(std::string itemId, std::string toNPC, int count) {
    QuestObjective obj;
    obj.id = "deliver_" + itemId + "_to_" + toNPC;
    obj.type = ObjectiveType::Deliver;
    obj.target = itemId;
    obj.required = count;
    obj.description = "Livrez " + std::to_string(count) + " " + itemId + " à " + toNPC;
    return obj;
}

QuestReward QuestPresets::giveXP(int amount) {
    QuestReward r;
    r.type = RewardType::Experience;
    r.amount = amount;
    return r;
}

QuestReward QuestPresets::giveGold(int amount) {
    QuestReward r;
    r.type = RewardType::Gold;
    r.amount = amount;
    return r;
}

QuestReward QuestPresets::giveItem(std::string itemId, int count) {
    QuestReward r;
    r.type = RewardType::Item;
    r.target = itemId;
    r.amount = count;
    return r;
}

QuestReward QuestPresets::unlockAchievement(std::string name) {
    QuestReward r;
    r.type = RewardType::Achievement;
    r.target = name;
    return r;
}

QuestReward QuestPresets::giveRandomItem(std::string itemId, int min, int max) {
    QuestReward r;
    r.type = RewardType::Item;
    r.target = itemId;
    r.random = true;
    r.minAmount = min;
    r.maxAmount = max;
    return r;
}

QuestCondition QuestPresets::hasItem(std::string itemId, int count) {
    QuestCondition c;
    c.type = ConditionType::HasItem;
    c.target = itemId;
    c.value = count;
    return c;
}

QuestCondition QuestPresets::hasLevel(int level) {
    QuestCondition c;
    c.type = ConditionType::Level;
    c.value = level;
    return c;
}

QuestCondition QuestPresets::hasGold(int amount) {
    QuestCondition c;
    c.type = ConditionType::Gold;
    c.value = amount;
    return c;
}

QuestCondition QuestPresets::randomChance(int percent) {
    QuestCondition c;
    c.type = ConditionType::Random;
    c.value = percent;
    return c;
}

// =========================================================
// QUEST IMPLEMENTATIONS
// =========================================================

Quest::Quest(const std::string& id, const std::string& name) : m_id(id), m_name(name) {}

float Quest::getProgress() const {
    if (m_objectives.empty()) return 0.f;
    float total = 0.f;
    for (const auto& obj : m_objectives) {
        total += obj.getProgress();
    }
    return total / m_objectives.size();
}

bool Quest::isComplete() const {
    if (!checkCompletionConditions()) return false;
    for (const auto& obj : m_objectives) {
        if (!obj.isComplete()) return false;
    }
    return true;
}

bool Quest::isAvailable() const {
    if (m_state != QuestState::Locked && m_state != QuestState::Available && m_state != QuestState::Abandoned) return false;
    if (m_manager && m_manager->hasGameTime()) {
        const double game = m_manager->getGameHours();
        if (m_gameAvailableAfter >= 0.0 && game < m_gameAvailableAfter) return false;
        if (m_gameExpiresAt >= 0.0 && game >= m_gameExpiresAt) return false;
    }
    auto now = std::chrono::system_clock::now();
    if (now < m_availableAfter) return false;
    if (m_expiresAt != std::chrono::system_clock::time_point{} && now > m_expiresAt) return false;
    if (m_repeatCount >= m_maxRepeat && m_maxRepeat > 0) return false;
    return checkPrerequisites();
}

Quest& Quest::addObjective(const QuestObjective& objective) {
    m_objectives.push_back(objective);
    return *this;
}

Quest& Quest::addOptionalObjective(const QuestObjective& objective) {
    m_optionalObjectives.push_back(objective);
    return *this;
}

Quest& Quest::addSubObjective(int objectiveIndex, const QuestObjective& subObjective) {
    if (objectiveIndex >= 0 && objectiveIndex < (int)m_objectives.size()) {
        m_objectives[objectiveIndex].subObjectives.push_back(subObjective);
    }
    return *this;
}

void Quest::updateObjective(const std::string& objectiveId, int amount) {
    for (auto& obj : m_objectives) {
        if (obj.id == objectiveId) {
            int oldProgress = obj.current;
            obj.current = std::min(obj.current + amount, obj.required);
            if (m_onObjectiveUpdate) m_onObjectiveUpdate(*this, obj);
            if (obj.onProgress) obj.onProgress(obj.current, obj.required);
            if (oldProgress < obj.required && obj.isComplete() && obj.onComplete) obj.onComplete();
            if (m_onProgress && oldProgress != obj.current) m_onProgress(*this);
            break;
        }
    }
    for (auto& obj : m_optionalObjectives) {
        if (obj.id == objectiveId) {
            int oldProgress = obj.current;
            obj.current = std::min(obj.current + amount, obj.required);
            if (obj.onProgress) obj.onProgress(obj.current, obj.required);
            if (oldProgress < obj.required && obj.isComplete() && obj.onComplete) obj.onComplete();
            break;
        }
    }
}

void Quest::updateObjectiveByTarget(const std::string& target, int amount) {
    for (auto& obj : m_objectives) {
        if (obj.target == target) {
            int oldProgress = obj.current;
            obj.current = std::min(obj.current + amount, obj.required);
            if (m_onObjectiveUpdate) m_onObjectiveUpdate(*this, obj);
            if (obj.onProgress) obj.onProgress(obj.current, obj.required);
            if (oldProgress < obj.required && obj.isComplete() && obj.onComplete) obj.onComplete();
            if (m_onProgress && oldProgress != obj.current) m_onProgress(*this);
        }
        for (auto& sub : obj.subObjectives) {
            if (sub.target == target) {
                sub.current = std::min(sub.current + amount, sub.required);
            }
        }
    }
    for (auto& obj : m_optionalObjectives) {
        if (obj.target == target) {
            int oldProgress = obj.current;
            obj.current = std::min(obj.current + amount, obj.required);
            if (obj.onProgress) obj.onProgress(obj.current, obj.required);
            if (obj.isComplete() && obj.onComplete && oldProgress < obj.required) obj.onComplete();
        }
    }
}

void Quest::updateObjectiveByType(ObjectiveType type, const std::string& target, int amount) {
    for (auto& obj : m_objectives) {
        if (obj.type == type && (target.empty() || obj.target == target)) {
            int oldProgress = obj.current;
            obj.current = std::min(obj.current + amount, obj.required);
            if (m_onObjectiveUpdate) m_onObjectiveUpdate(*this, obj);
            if (obj.onProgress) obj.onProgress(obj.current, obj.required);
            if (oldProgress < obj.required && obj.isComplete() && obj.onComplete) obj.onComplete();
            if (m_onProgress && oldProgress != obj.current) m_onProgress(*this);
        }
    }
    for (auto& obj : m_optionalObjectives) {
        if (obj.type == type && (target.empty() || obj.target == target)) {
            int oldProgress = obj.current;
            obj.current = std::min(obj.current + amount, obj.required);
            if (obj.onProgress) obj.onProgress(obj.current, obj.required);
            if (obj.isComplete() && obj.onComplete && oldProgress < obj.required) obj.onComplete();
        }
    }
}

void Quest::updateAnyObjective(int amount) {
    for (auto& obj : m_objectives) {
        if (obj.type == ObjectiveType::Any) {
            int oldProgress = obj.current;
            obj.current = std::min(obj.current + amount, obj.required);
            if (obj.onProgress) obj.onProgress(obj.current, obj.required);
            if (oldProgress < obj.required && obj.isComplete() && obj.onComplete) obj.onComplete();
        }
    }
}

void Quest::setProgressByType(ObjectiveType type, int value) {
    auto apply = [&](std::vector<QuestObjective>& list, bool notifyQuest) {
        for (auto& obj : list) {
            if (obj.type != type) continue;
            int oldProgress = obj.current;
            int clamped = std::max(obj.current, std::min(value, obj.required));
            if (clamped != oldProgress) {
                obj.current = clamped;
                if (notifyQuest && m_onObjectiveUpdate) m_onObjectiveUpdate(*this, obj);
                if (obj.onProgress) obj.onProgress(obj.current, obj.required);
                if (obj.isComplete() && obj.onComplete) obj.onComplete();
                if (notifyQuest && m_onProgress) m_onProgress(*this);
            }
        }
    };
    apply(m_objectives, true);
    apply(m_optionalObjectives, false);
}

void Quest::updatePosition(const sf::Vector2f& pos) {
    auto apply = [&](std::vector<QuestObjective>& list, bool notifyQuest) {
        for (auto& obj : list) {
            if (obj.type != ObjectiveType::Reach || obj.isComplete()) continue;
            float dx = pos.x - obj.position.x;
            float dy = pos.y - obj.position.y;
            if ((dx * dx + dy * dy) <= (obj.radius * obj.radius)) {
                int oldProgress = obj.current;
                obj.current = obj.required > 0 ? obj.required : 1;
                if (obj.required <= 0) obj.required = 1;
                if (notifyQuest && m_onObjectiveUpdate) m_onObjectiveUpdate(*this, obj);
                if (obj.onProgress) obj.onProgress(obj.current, obj.required);
                if (obj.isComplete() && obj.onComplete) obj.onComplete();
                if (notifyQuest && m_onProgress && oldProgress != obj.current) m_onProgress(*this);
            }
        }
    };
    apply(m_objectives, true);
    apply(m_optionalObjectives, false);
}

void Quest::completeObjective(int index) {
    if (index >= 0 && index < (int)m_objectives.size()) {
        if (m_objectives[index].isComplete()) return;
        m_objectives[index].current = m_objectives[index].required;
        if (m_onObjectiveUpdate) m_onObjectiveUpdate(*this, m_objectives[index]);
        if (m_objectives[index].onComplete) m_objectives[index].onComplete();
        if (m_onProgress) m_onProgress(*this);
    }
}

void Quest::completeCurrentObjective() {
    if (m_currentObjectiveIndex < (int)m_objectives.size()) {
        completeObjective(m_currentObjectiveIndex);
        m_currentObjectiveIndex++;
    }
}

QuestObjective* Quest::getObjective(const std::string& id) {
    for (auto& obj : m_objectives) {
        if (obj.id == id) return &obj;
    }
    for (auto& obj : m_optionalObjectives) {
        if (obj.id == id) return &obj;
    }
    return nullptr;
}

QuestObjective* Quest::getCurrentObjective() {
    if (m_currentObjectiveIndex < (int)m_objectives.size()) {
        return &m_objectives[m_currentObjectiveIndex];
    }
    return nullptr;
}

Quest& Quest::addPrerequisite(const QuestCondition& condition) {
    m_prerequisites.push_back(condition);
    return *this;
}

Quest& Quest::addCompletionCondition(const QuestCondition& condition) {
    m_completionConditions.push_back(condition);
    return *this;
}

Quest& Quest::addFailureCondition(const QuestCondition& condition) {
    m_failureConditions.push_back(condition);
    return *this;
}

bool Quest::checkPrerequisites() const {
    for (const auto& cond : m_prerequisites) {
        if (!cond.check(m_manager)) return false;
    }
    return true;
}

bool Quest::checkCompletionConditions() const {
    for (const auto& cond : m_completionConditions) {
        if (!cond.check(m_manager)) return false;
    }
    return true;
}

bool Quest::checkFailureConditions() const {
    for (const auto& cond : m_failureConditions) {
        if (cond.check(m_manager)) return true;
    }
    return false;
}

Quest& Quest::addReward(const QuestReward& reward) {
    m_rewards.push_back(reward);
    return *this;
}

Quest& Quest::addBonusReward(const QuestReward& reward) {
    m_bonusRewards.push_back(reward);
    return *this;
}

void Quest::giveRewards() {
    static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
    std::uniform_real_distribution<float> dist(0.f, 1.f);

    m_pendingChoices.clear();
    for (const auto& reward : m_rewards) {
        if (reward.chance < 1.f && dist(rng) > reward.chance) continue;
        if (reward.isChoice) {
            for (const auto& c : reward.choices) m_pendingChoices.push_back(c);
            continue;
        }
        if (m_manager) m_manager->grantReward(reward);
        else reward.give();
    }
    m_state = QuestState::Rewarded;
}

void Quest::giveBonusRewards() {
    static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
    std::uniform_real_distribution<float> dist(0.f, 1.f);

    for (const auto& reward : m_bonusRewards) {
        if (reward.chance < 1.f && dist(rng) > reward.chance) continue;
        if (reward.isChoice) {
            for (const auto& c : reward.choices) m_pendingChoices.push_back(c);
            continue;
        }
        if (m_manager) m_manager->grantReward(reward);
        else reward.give();
    }
}

void Quest::start() {
    if (m_state != QuestState::Available && m_state != QuestState::Locked && m_state != QuestState::Abandoned) return;
    m_state = QuestState::Active;
    m_timeRemaining = m_timeLimit;
    m_gameDeadline = (m_gameDuration > 0.f && m_manager && m_manager->hasGameTime())
                     ? m_manager->getGameHours() + m_gameDuration : -1.0;
    m_currentObjectiveIndex = 0;
    for (auto& obj : m_objectives) {
        obj.current = 0;
        obj.timeRemaining = obj.timeLimit;
    }
    for (auto& obj : m_optionalObjectives) {
        obj.current = 0;
        obj.timeRemaining = obj.timeLimit;
    }
    if (m_onStart) m_onStart(*this);
}

void Quest::update(float dt) {
    if (m_state != QuestState::Active) return;

    if (m_gameDeadline >= 0.0 && m_manager && m_manager->hasGameTime() &&
        m_manager->getGameHours() >= m_gameDeadline) {
        fail();
        return;
    }

    if (m_timeLimit > 0.f) {
        m_timeRemaining -= dt;
        if (m_timeRemaining <= 0.f) {
            fail();
            return;
        }
    }

    for (auto& obj : m_objectives) {
        if (obj.type == ObjectiveType::Timer) {
            if (!obj.isComplete()) {
                if (obj.timeLimit > 0.f) {
                    obj.timeRemaining = std::max(0.f, obj.timeRemaining - dt);
                    obj.current = std::min(obj.required, static_cast<int>(obj.timeLimit - obj.timeRemaining));
                } else {
                    obj.timeRemaining += dt;
                    obj.current = std::min(obj.required, static_cast<int>(obj.timeRemaining));
                }
                if (obj.isComplete() && obj.onComplete) obj.onComplete();
            }
        } else if (obj.timeLimit > 0.f) {
            obj.timeRemaining -= dt;
            if (obj.timeRemaining <= 0.f && !obj.isComplete()) {
                fail();
                return;
            }
        }
    }

    if (checkFailureConditions()) {
        fail();
        return;
    }

    if (isComplete() && m_completionNPC.empty()) {
        complete();
    }
}

void Quest::complete() {
    if (m_state != QuestState::Active) return;
    m_state = QuestState::Completed;
    giveRewards();
    if (!m_optionalObjectives.empty()) {
        bool allOptDone = true;
        for (const auto& obj : m_optionalObjectives) {
            if (!obj.isComplete()) {
                allOptDone = false;
                break;
            }
        }
        if (allOptDone) giveBonusRewards();
    }
    if (m_onComplete) m_onComplete(*this);
}

void Quest::fail() {
    if (m_state != QuestState::Active) return;
    m_state = QuestState::Failed;
    if (m_onFail) m_onFail(*this);
}

void Quest::abandon() {
    if (m_state != QuestState::Active) return;
    m_state = QuestState::Abandoned;
    if (m_onAbandon) m_onAbandon(*this);
}

void Quest::reset() {
    m_state = QuestState::Locked;
    m_currentObjectiveIndex = 0;
    for (auto& obj : m_objectives) {
        obj.current = 0;
        obj.timeRemaining = obj.timeLimit;
    }
    for (auto& obj : m_optionalObjectives) {
        obj.current = 0;
        obj.timeRemaining = obj.timeLimit;
    }
    m_timeRemaining = m_timeLimit;
    m_gameDeadline = -1.0;
}

void Quest::repeat() {
    if (m_state != QuestState::Completed && m_state != QuestState::Rewarded) return;
    if (m_repeatCount >= m_maxRepeat) return;
    m_repeatCount++;
    reset();
    m_state = QuestState::Available;
}

void Quest::autoUpdate(float dt) {
    if (!m_autoDetectionEnabled) return;
    m_lastAutoUpdate += dt;
    if (m_lastAutoUpdate >= 0.5f) {
        m_lastAutoUpdate = 0.f;
        if (m_state == QuestState::Active && isComplete() && m_completionNPC.empty()) {
            complete();
        }
    }
}

nlohmann::json Quest::toJson() const {
    nlohmann::json j;
    j["id"] = m_id;
    j["name"] = m_name;
    j["description"] = m_description;
    j["objectiveText"] = m_objectiveText;
    j["type"] = (int)m_type;
    j["state"] = (int)m_state;
    j["priority"] = m_priority;
    j["repeatCount"] = m_repeatCount;
    j["maxRepeat"] = m_maxRepeat;
    j["timeLimit"] = m_timeLimit;
    j["timeRemaining"] = m_timeRemaining;
    j["giverNPC"] = m_giverNPC;
    j["targetNPC"] = m_targetNPC;
    j["completionNPC"] = m_completionNPC;
    j["gameAvailableAfter"] = m_gameAvailableAfter;
    j["gameExpiresAt"] = m_gameExpiresAt;
    j["gameDuration"] = m_gameDuration;
    j["gameDeadline"] = m_gameDeadline;
    j["generated"] = m_generated;

    for (const auto& obj : m_objectives) j["objectives"].push_back(obj.toJson());
    for (const auto& obj : m_optionalObjectives) j["optionalObjectives"].push_back(obj.toJson());
    for (const auto& cond : m_prerequisites) j["prerequisites"].push_back(cond.toJson());
    for (const auto& cond : m_completionConditions) j["completionConditions"].push_back(cond.toJson());
    for (const auto& cond : m_failureConditions) j["failureConditions"].push_back(cond.toJson());
    for (const auto& reward : m_rewards) j["rewards"].push_back(reward.toJson());
    for (const auto& reward : m_bonusRewards) j["bonusRewards"].push_back(reward.toJson());

    return j;
}

bool Quest::loadFromJson(const nlohmann::json& j) {
    try {
        m_id = j.value("id", "");
        m_name = j.value("name", "");
        m_description = j.value("description", "");
        m_objectiveText = j.value("objectiveText", "");
        m_type = (QuestType)j.value("type", 0);
        m_state = (QuestState)j.value("state", 0);
        m_priority = j.value("priority", 0);
        m_repeatCount = j.value("repeatCount", 0);
        m_maxRepeat = j.value("maxRepeat", 1);
        m_timeLimit = j.value("timeLimit", 0.f);
        m_timeRemaining = j.value("timeRemaining", 0.f);
        m_giverNPC = j.value("giverNPC", "");
        m_targetNPC = j.value("targetNPC", "");
        m_completionNPC = j.value("completionNPC", "");
        m_gameAvailableAfter = j.value("gameAvailableAfter", -1.0);
        m_gameExpiresAt = j.value("gameExpiresAt", -1.0);
        m_gameDuration = j.value("gameDuration", 0.f);
        m_gameDeadline = j.value("gameDeadline", -1.0);
        m_generated = j.value("generated", false);

        m_objectives.clear();
        m_optionalObjectives.clear();
        m_prerequisites.clear();
        m_completionConditions.clear();
        m_failureConditions.clear();
        m_rewards.clear();
        m_bonusRewards.clear();

        if (j.contains("objectives")) {
            for (const auto& obj : j["objectives"]) {
                m_objectives.push_back(QuestObjective::fromJson(obj));
            }
        }
        if (j.contains("optionalObjectives")) {
            for (const auto& obj : j["optionalObjectives"]) {
                m_optionalObjectives.push_back(QuestObjective::fromJson(obj));
            }
        }
        if (j.contains("prerequisites")) {
            for (const auto& cond : j["prerequisites"]) {
                m_prerequisites.push_back(QuestCondition::fromJson(cond));
            }
        }
        if (j.contains("completionConditions")) {
            for (const auto& cond : j["completionConditions"]) {
                m_completionConditions.push_back(QuestCondition::fromJson(cond));
            }
        }
        if (j.contains("failureConditions")) {
            for (const auto& cond : j["failureConditions"]) {
                m_failureConditions.push_back(QuestCondition::fromJson(cond));
            }
        }
        if (j.contains("rewards")) {
            for (const auto& reward : j["rewards"]) {
                m_rewards.push_back(QuestReward::fromJson(reward));
            }
        }
        if (j.contains("bonusRewards")) {
            for (const auto& reward : j["bonusRewards"]) {
                m_bonusRewards.push_back(QuestReward::fromJson(reward));
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool Quest::saveToJsonFile(const std::string& filePath) const {
    try {
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        return true;
    } catch (...) {
        return false;
    }
}

bool Quest::loadFromJsonFile(const std::string& filePath) {
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        return loadFromJson(j);
    } catch (...) {
        return false;
    }
}

void Quest::toIni(CSimpleIniA& ini, const std::string& section) const {
    std::string s = section.empty() ? m_id : section;
    ini.SetValue(s.c_str(), "id", m_id.c_str());
    ini.SetValue(s.c_str(), "name", m_name.c_str());
    ini.SetValue(s.c_str(), "description", m_description.c_str());
    ini.SetLongValue(s.c_str(), "type", (int)m_type);
    ini.SetLongValue(s.c_str(), "state", (int)m_state);
    ini.SetLongValue(s.c_str(), "priority", m_priority);
    ini.SetLongValue(s.c_str(), "repeatCount", m_repeatCount);
    ini.SetLongValue(s.c_str(), "maxRepeat", m_maxRepeat);
    ini.SetDoubleValue(s.c_str(), "timeLimit", m_timeLimit);
    ini.SetValue(s.c_str(), "giverNPC", m_giverNPC.c_str());
    ini.SetValue(s.c_str(), "targetNPC", m_targetNPC.c_str());
    ini.SetValue(s.c_str(), "completionNPC", m_completionNPC.c_str());
    ini.SetDoubleValue(s.c_str(), "gameAvailableAfter", m_gameAvailableAfter);
    ini.SetDoubleValue(s.c_str(), "gameExpiresAt", m_gameExpiresAt);
    ini.SetDoubleValue(s.c_str(), "gameDuration", m_gameDuration);
    ini.SetDoubleValue(s.c_str(), "gameDeadline", m_gameDeadline);
    ini.SetBoolValue(s.c_str(), "generated", m_generated);

    for (size_t i = 0; i < m_objectives.size(); i++) {
        m_objectives[i].toIni(ini, s + "_obj_" + std::to_string(i));
    }
    for (size_t i = 0; i < m_prerequisites.size(); i++) {
        m_prerequisites[i].toIni(ini, s + "_pre_" + std::to_string(i));
    }
    for (size_t i = 0; i < m_rewards.size(); i++) {
        m_rewards[i].toIni(ini, s + "_rew_" + std::to_string(i));
    }
}

bool Quest::loadFromIni(CSimpleIniA& ini, const std::string& section) {
    try {
        m_id = ini.GetValue(section.c_str(), "id", "");
        m_name = ini.GetValue(section.c_str(), "name", "");
        m_description = ini.GetValue(section.c_str(), "description", "");
        m_type = (QuestType)ini.GetLongValue(section.c_str(), "type", 0);
        m_state = (QuestState)ini.GetLongValue(section.c_str(), "state", 0);
        m_priority = (int)ini.GetLongValue(section.c_str(), "priority", 0);
        m_repeatCount = (int)ini.GetLongValue(section.c_str(), "repeatCount", 0);
        m_maxRepeat = (int)ini.GetLongValue(section.c_str(), "maxRepeat", 1);
        m_timeLimit = (float)ini.GetDoubleValue(section.c_str(), "timeLimit", 0.0);
        m_giverNPC = ini.GetValue(section.c_str(), "giverNPC", "");
        m_targetNPC = ini.GetValue(section.c_str(), "targetNPC", "");
        m_completionNPC = ini.GetValue(section.c_str(), "completionNPC", "");
        m_gameAvailableAfter = ini.GetDoubleValue(section.c_str(), "gameAvailableAfter", -1.0);
        m_gameExpiresAt = ini.GetDoubleValue(section.c_str(), "gameExpiresAt", -1.0);
        m_gameDuration = (float)ini.GetDoubleValue(section.c_str(), "gameDuration", 0.0);
        m_gameDeadline = ini.GetDoubleValue(section.c_str(), "gameDeadline", -1.0);
        m_generated = ini.GetBoolValue(section.c_str(), "generated", false);

        m_objectives.clear();
        m_prerequisites.clear();
        m_rewards.clear();

        int objIndex = 0;
        while (true) {
            std::string prefix = section + "_obj_" + std::to_string(objIndex);
            const char* id = ini.GetValue(prefix.c_str(), "id", nullptr);
            if (id == nullptr) break;
            m_objectives.push_back(QuestObjective::fromIni(ini, prefix));
            objIndex++;
        }

        int preIndex = 0;
        while (true) {
            std::string prefix = section + "_pre_" + std::to_string(preIndex);
            const char* typeVal = ini.GetValue(prefix.c_str(), "type", nullptr);
            if (typeVal == nullptr) break;
            m_prerequisites.push_back(QuestCondition::fromIni(ini, prefix));
            preIndex++;
        }

        int rewIndex = 0;
        while (true) {
            std::string prefix = section + "_rew_" + std::to_string(rewIndex);
            const char* typeVal = ini.GetValue(prefix.c_str(), "type", nullptr);
            if (typeVal == nullptr) break;
            m_rewards.push_back(QuestReward::fromIni(ini, prefix));
            rewIndex++;
        }

        return true;
    } catch (...) {
        return false;
    }
}

bool Quest::saveToIniFile(const std::string& filePath) const {
    CSimpleIniA ini;
    ini.SetUnicode();
    toIni(ini, m_id);
    return ini.SaveFile(filePath.c_str()) >= 0;
}

bool Quest::loadFromIniFile(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (ini.LoadFile(filePath.c_str()) < 0) return false;

    CSimpleIniA::TNamesDepend sections;
    ini.GetAllSections(sections);
    if (sections.empty()) return false;

    return loadFromIni(ini, sections.front().pItem);
}

Quest Quest::fromJson(const nlohmann::json& j) {
    Quest q;
    q.loadFromJson(j);
    return q;
}

Quest Quest::fromIni(CSimpleIniA& ini, const std::string& section) {
    Quest q;
    q.loadFromIni(ini, section);
    return q;
}

// =========================================================
// QUEST MANAGER IMPLEMENTATIONS
// =========================================================

QuestManager::QuestManager() : m_rng(std::chrono::steady_clock::now().time_since_epoch().count()) {}

QuestManager::~QuestManager() = default;

void QuestManager::playSound(const std::string& soundId, float volume) {
    if (m_audio && !soundId.empty()) {
        if (m_audio->isLoaded(soundId)) {
            m_audio->playSFX(soundId, volume);
        }
    }
}

void QuestManager::registerQuest(std::unique_ptr<Quest> quest) {
    if (!quest) return;
    std::string id = quest->getId();
    if (m_quests.find(id) != m_quests.end()) {
        unregisterQuest(id);
    }
    Quest* ptr = quest.get();
    ptr->setManager(this);
    m_quests[id] = std::move(quest);
    m_questsByGiver[ptr->getGiverNPC()].push_back(ptr);
    m_questsByType[ptr->getType()].push_back(ptr);
    scanAvailableQuests();
}

void QuestManager::registerQuest(const Quest& quest) {
    registerQuest(std::make_unique<Quest>(quest));
}

void QuestManager::unregisterQuest(const std::string& id) {
    auto it = m_quests.find(id);
    if (it != m_quests.end()) {
        Quest* ptr = it->second.get();
        auto erasePtr = [ptr](std::vector<Quest*>& v) {
            v.erase(std::remove(v.begin(), v.end(), ptr), v.end());
        };
        erasePtr(m_activeQuests);
        erasePtr(m_completedQuests);
        erasePtr(m_availableQuests);
        erasePtr(m_failedQuests);
        for (auto& [npc, vec] : m_questsByGiver) erasePtr(vec);
        for (auto& [t, vec] : m_questsByType) erasePtr(vec);
        m_quests.erase(it);
    }
}

Quest* QuestManager::getQuest(const std::string& id) {
    auto it = m_quests.find(id);
    return it != m_quests.end() ? it->second.get() : nullptr;
}

const Quest* QuestManager::getQuestConst(const std::string& id) const {
    auto it = m_quests.find(id);
    return it != m_quests.end() ? it->second.get() : nullptr;
}

bool QuestManager::hasQuest(const std::string& id) const {
    return m_quests.find(id) != m_quests.end();
}

void QuestManager::clearQuests() {
    m_quests.clear();
    m_activeQuests.clear();
    m_completedQuests.clear();
    m_availableQuests.clear();
    m_failedQuests.clear();
    m_questsByGiver.clear();
    m_questsByType.clear();
}

std::vector<Quest*> QuestManager::getQuestsByGiver(const std::string& npcId) {
    auto it = m_questsByGiver.find(npcId);
    if (it != m_questsByGiver.end()) return it->second;
    return {};
}

std::vector<Quest*> QuestManager::getQuestsByType(QuestType type) {
    auto it = m_questsByType.find(type);
    if (it != m_questsByType.end()) return it->second;
    return {};
}

std::vector<Quest*> QuestManager::getQuestsByState(QuestState state) {
    if (state == QuestState::Available) return m_availableQuests;
    std::vector<Quest*> result;
    for (auto& pair : m_quests) {
        if (pair.second->getState() == state) result.push_back(pair.second.get());
    }
    return result;
}

bool QuestManager::startQuest(const std::string& id) {
    Quest* quest = getQuest(id);
    if (!quest) return false;
    if (quest->getState() != QuestState::Available && quest->getState() != QuestState::Locked && quest->getState() != QuestState::Abandoned) return false;
    if (!quest->checkPrerequisites()) return false;

    quest->start();
    if (quest->getState() == QuestState::Active) {
        quest->setProgressByType(ObjectiveType::Level, m_playerStats.level);
        m_availableQuests.erase(std::remove(m_availableQuests.begin(), m_availableQuests.end(), quest), m_availableQuests.end());
        if (std::find(m_activeQuests.begin(), m_activeQuests.end(), quest) == m_activeQuests.end()) {
            m_activeQuests.push_back(quest);
        }

        if (!quest->getStartSound().empty()) {
            playSound(quest->getStartSound(), 0.6f);
        } else {
            playSound("quest_start", 0.6f);
        }

        if (m_onQuestStarted) m_onQuestStarted(*quest);
        sortActiveQuests();
        return true;
    }
    return false;
}

bool QuestManager::completeQuest(const std::string& id) {
    Quest* quest = getQuest(id);
    if (!quest) return false;
    if (quest->getState() != QuestState::Active) return false;
    if (!quest->isComplete()) return false;

    quest->complete();

    syncQuestState(quest);
    scanAvailableQuests();
    return true;
}

bool QuestManager::failQuest(const std::string& id) {
    Quest* quest = getQuest(id);
    if (!quest) return false;
    if (quest->getState() != QuestState::Active) return false;

    quest->fail();

    syncQuestState(quest);
    return true;
}

bool QuestManager::abandonQuest(const std::string& id) {
    Quest* quest = getQuest(id);
    if (!quest) return false;
    if (quest->getState() != QuestState::Active) return false;

    quest->abandon();

    auto it = std::find(m_activeQuests.begin(), m_activeQuests.end(), quest);
    if (it != m_activeQuests.end()) m_activeQuests.erase(it);

    if (m_onQuestAbandoned) m_onQuestAbandoned(*quest);
    scanAvailableQuests();
    return true;
}

void QuestManager::updateObjective(const std::string& questId, const std::string& objectiveId, int amount) {
    Quest* quest = getQuest(questId);
    if (quest && quest->isActive()) {
        int oldProgress = (int)(quest->getProgress() * 100);
        quest->updateObjective(objectiveId, amount);
        int newProgress = (int)(quest->getProgress() * 100);

        if (newProgress > oldProgress) {
            if (!quest->getUpdateSound().empty()) {
                playSound(quest->getUpdateSound(), 0.4f);
            } else {
                playSound("quest_update", 0.4f);
            }
        }

        if (m_onObjectiveUpdated) {
            if (QuestObjective* obj = quest->getObjective(objectiveId)) {
                m_onObjectiveUpdated(*quest, *obj);
            }
        }
        if (m_onQuestProgress) m_onQuestProgress(*quest);
    }
}

void QuestManager::updateObjectiveByTarget(const std::string& target, int amount) {
    std::vector<Quest*> active = m_activeQuests;
    for (Quest* quest : active) {
        float before = quest->getProgress();
        quest->updateObjectiveByTarget(target, amount);
        if (m_onQuestProgress && quest->getProgress() != before) m_onQuestProgress(*quest);
    }
}

void QuestManager::updateObjectiveByType(ObjectiveType type, const std::string& target, int amount) {
    std::vector<Quest*> active = m_activeQuests;
    for (Quest* quest : active) {
        float before = quest->getProgress();
        quest->updateObjectiveByType(type, target, amount);
        if (m_onQuestProgress && quest->getProgress() != before) m_onQuestProgress(*quest);
    }
}

void QuestManager::updateAnyObjective(int amount) {
    std::vector<Quest*> active = m_activeQuests;
    for (Quest* quest : active) {
        float before = quest->getProgress();
        quest->updateAnyObjective(amount);
        if (m_onQuestProgress && quest->getProgress() != before) m_onQuestProgress(*quest);
    }
}

std::vector<Quest*> QuestManager::getQuestsFromNPC(const std::string& npcId) {
    std::vector<Quest*> result;
    for (auto& pair : m_quests) {
        Quest* q = pair.second.get();
        if (q->getGiverNPC() == npcId && q->isAvailable()) {
            result.push_back(q);
        }
    }
    return result;
}

void QuestManager::talkToNPC(const std::string& npcId) {
    updateObjectiveByType(ObjectiveType::Talk, npcId, 1);
    auto quests = getQuestsFromNPC(npcId);
    for (Quest* quest : quests) {
        startQuest(quest->getId());
    }
}

bool QuestManager::canTurnInQuest(const std::string& questId, const std::string& npcId) {
    Quest* quest = getQuest(questId);
    if (!quest) return false;
    return quest->getState() == QuestState::Active &&
           quest->isComplete() &&
           quest->getCompletionNPC() == npcId;
}

void QuestManager::turnInQuest(const std::string& questId, const std::string& npcId) {
    if (canTurnInQuest(questId, npcId)) {
        completeQuest(questId);
    }
}

void QuestManager::setPlayerLevel(int level) {
    m_playerStats.level = level;
    std::vector<Quest*> active = m_activeQuests;
    for (Quest* quest : active) {
        quest->setProgressByType(ObjectiveType::Level, level);
    }
    scanAvailableQuests();
}

void QuestManager::addPlayerGold(int amount) {
    m_playerStats.gold += amount;
    updateObjectiveByType(ObjectiveType::Currency, "gold", amount);
    scanAvailableQuests();
}

void QuestManager::addPlayerScore(int amount) {
    m_playerStats.score += amount;
    updateObjectiveByType(ObjectiveType::Score, "", amount);
}

void QuestManager::addPlayerDistance(float meters) {
    if (meters <= 0.f) return;
    m_playerStats.distance += meters;
    m_distanceRemainder += meters;
    int whole = static_cast<int>(m_distanceRemainder);
    if (whole > 0) {
        m_distanceRemainder -= static_cast<float>(whole);
        updateObjectiveByType(ObjectiveType::Distance, "", whole);
    }
}

void QuestManager::addReputation(const std::string& faction, int amount) {
    m_playerStats.reputation[faction] += amount;
    scanAvailableQuests();
}

void QuestManager::addKillCount(const std::string& enemyType, int amount) {
    m_playerStats.killCount[enemyType] += amount;
    updateObjectiveByType(ObjectiveType::Kill, enemyType, amount);
    playSound("kill", 0.5f);
    scanAvailableQuests();
}

void QuestManager::addItemCount(const std::string& itemId, int amount) {
    m_playerStats.itemCount[itemId] += amount;
    updateObjectiveByType(ObjectiveType::Collect, itemId, amount);
    playSound("collect", 0.4f);
    scanAvailableQuests();
}

void QuestManager::notifyItemUsed(const std::string& itemId, int amount) {
    updateObjectiveByType(ObjectiveType::UseItem, itemId, amount);
}

void QuestManager::notifyItemDelivered(const std::string& itemId, int amount) {
    updateObjectiveByType(ObjectiveType::Deliver, itemId, amount);
}

void QuestManager::addInteractCount(const std::string& objectId, int amount) {
    m_playerStats.interactCount[objectId] += amount;
    updateObjectiveByType(ObjectiveType::Interact, objectId, amount);
}

void QuestManager::removeItemCount(const std::string& itemId, int amount) {
    m_playerStats.itemCount[itemId] = std::max(0, m_playerStats.itemCount[itemId] - amount);
    scanAvailableQuests();
}

void QuestManager::learnSkill(const std::string& skillId) {
    m_playerStats.skills[skillId] = true;
    updateObjectiveByTarget(skillId, 1);
    scanAvailableQuests();
}

void QuestManager::addCustomStat(const std::string& statName, int amount) {
    m_playerStats.customStats[statName] += amount;
    updateObjectiveByTarget(statName, amount);
    scanAvailableQuests();
}

void QuestManager::setPlayerFaction(const std::string& faction) {
    m_playerStats.faction = faction;
    scanAvailableQuests();
}

void QuestManager::setPlayerClass(const std::string& playerClass) {
    m_playerStats.playerClass = playerClass;
    scanAvailableQuests();
}

void QuestManager::setPlayerRace(const std::string& race) {
    m_playerStats.race = race;
    scanAvailableQuests();
}

void QuestManager::setPlayerPosition(const sf::Vector2f& pos) {
    m_playerStats.position = pos;
    std::vector<Quest*> active = m_activeQuests;
    for (Quest* quest : active) {
        quest->updatePosition(pos);
    }
}

void QuestManager::setInParty(bool inParty) {
    m_playerStats.inParty = inParty;
    scanAvailableQuests();
}

int QuestManager::getReputation(const std::string& faction) const {
    auto it = m_playerStats.reputation.find(faction);
    return it != m_playerStats.reputation.end() ? it->second : 0;
}

int QuestManager::getKillCount(const std::string& enemyType) const {
    auto it = m_playerStats.killCount.find(enemyType);
    return it != m_playerStats.killCount.end() ? it->second : 0;
}

int QuestManager::getItemCount(const std::string& itemId) const {
    auto it = m_playerStats.itemCount.find(itemId);
    return it != m_playerStats.itemCount.end() ? it->second : 0;
}

int QuestManager::getInteractCount(const std::string& objectId) const {
    auto it = m_playerStats.interactCount.find(objectId);
    return it != m_playerStats.interactCount.end() ? it->second : 0;
}

int QuestManager::getCustomStat(const std::string& statName) const {
    auto it = m_playerStats.customStats.find(statName);
    return it != m_playerStats.customStats.end() ? it->second : 0;
}

bool QuestManager::hasSkill(const std::string& skillId) const {
    auto it = m_playerStats.skills.find(skillId);
    return it != m_playerStats.skills.end() && it->second;
}

void QuestManager::scanAvailableQuests() {
    m_availableQuests.clear();
    for (auto& pair : m_quests) {
        Quest* q = pair.second.get();
        if (q->isAvailable()) {
            m_availableQuests.push_back(q);
        }
    }
}

void QuestManager::syncQuestState(Quest* quest) {
    if (!quest) return;
    QuestState st = quest->getState();
    auto it = std::find(m_activeQuests.begin(), m_activeQuests.end(), quest);
    bool wasActive = (it != m_activeQuests.end());

    if (st == QuestState::Completed || st == QuestState::Rewarded) {
        if (wasActive) {
            m_activeQuests.erase(it);
            if (std::find(m_completedQuests.begin(), m_completedQuests.end(), quest) == m_completedQuests.end()) {
                m_completedQuests.push_back(quest);
            }
            if (!quest->getCompleteSound().empty()) playSound(quest->getCompleteSound(), 0.7f);
            else playSound("quest_complete", 0.7f);
            if (m_onQuestCompleted) m_onQuestCompleted(*quest);
            scanAvailableQuests();
        }
    } else if (st == QuestState::Failed) {
        if (wasActive) {
            m_activeQuests.erase(it);
            if (std::find(m_failedQuests.begin(), m_failedQuests.end(), quest) == m_failedQuests.end()) {
                m_failedQuests.push_back(quest);
            }
            if (!quest->getFailSound().empty()) playSound(quest->getFailSound(), 0.5f);
            else playSound("quest_fail", 0.5f);
            if (m_onQuestFailed) m_onQuestFailed(*quest);
        }
    } else if (st == QuestState::Abandoned) {
        if (wasActive) {
            m_activeQuests.erase(it);
            if (m_onQuestAbandoned) m_onQuestAbandoned(*quest);
            scanAvailableQuests();
        }
    }
}

void QuestManager::rebuildStateLists() {
    m_activeQuests.clear();
    m_completedQuests.clear();
    m_availableQuests.clear();
    m_failedQuests.clear();
    for (auto& pair : m_quests) {
        Quest* q = pair.second.get();
        switch (q->getState()) {
            case QuestState::Active:
                m_activeQuests.push_back(q);
                break;
            case QuestState::Completed:
            case QuestState::Rewarded:
                m_completedQuests.push_back(q);
                break;
            case QuestState::Failed:
                m_failedQuests.push_back(q);
                break;
            default:
                if (q->isAvailable()) m_availableQuests.push_back(q);
                break;
        }
    }
    sortActiveQuests();
}

bool QuestManager::evaluateCondition(const QuestCondition& condition) const {
    bool result = false;
    int provided = 0;
    bool hasProvided = m_valueProvider && m_valueProvider(condition.type, condition.target, provided);

    switch (condition.type) {
        case ConditionType::Level:
            result = (hasProvided ? provided : m_playerStats.level) >= condition.value;
            break;
        case ConditionType::Gold:
            result = (hasProvided ? provided : m_playerStats.gold) >= condition.value;
            break;
        case ConditionType::HasItem:
            result = (hasProvided ? provided : getItemCount(condition.target)) >= condition.value;
            break;
        case ConditionType::HasSkill:
            result = hasProvided ? (provided != 0) : hasSkill(condition.target);
            break;
        case ConditionType::Reputation:
            result = (hasProvided ? provided : getReputation(condition.target)) >= condition.value;
            break;
        case ConditionType::KillCount:
            result = (hasProvided ? provided : getKillCount(condition.target)) >= condition.value;
            break;
        case ConditionType::Stat:
            result = (hasProvided ? provided : getCustomStat(condition.target)) >= condition.value;
            break;
        case ConditionType::QuestComplete:
            result = isQuestCompleted(condition.target);
            break;
        case ConditionType::QuestActive:
            result = isQuestActive(condition.target);
            break;
        case ConditionType::Faction:
            result = (m_playerStats.faction == condition.target || (!condition.strValue.empty() && m_playerStats.faction == condition.strValue));
            break;
        case ConditionType::Class:
            result = (m_playerStats.playerClass == condition.target || (!condition.strValue.empty() && m_playerStats.playerClass == condition.strValue));
            break;
        case ConditionType::Race:
            result = (m_playerStats.race == condition.target || (!condition.strValue.empty() && m_playerStats.race == condition.strValue));
            break;
        case ConditionType::Party:
            result = m_playerStats.inParty;
            break;
        case ConditionType::Solo:
            result = !m_playerStats.inParty;
            break;
        case ConditionType::TimeOfDay: {
            float h = hasProvided ? static_cast<float>(provided) : m_timeOfDay;
            if (condition.value <= condition.value2) result = (h >= condition.value && h <= condition.value2);
            else result = (h >= condition.value || h <= condition.value2);
            break;
        }
        case ConditionType::GameDay: {
            const int day = hasProvided ? provided : m_gameDay;
            result = day >= condition.value && (condition.value2 <= 0 || day <= condition.value2);
            break;
        }
        case ConditionType::Random:
        case ConditionType::Custom:
            return condition.check();
        default:
            result = true;
            break;
    }
    return condition.inverted ? !result : result;
}

void QuestManager::grantReward(const QuestReward& reward) {
    int qty = reward.amount;
    if (reward.random && reward.maxAmount >= reward.minAmount) {
        std::uniform_int_distribution<int> dist(reward.minAmount, reward.maxAmount);
        qty = dist(m_rng);
    }

    bool handled = false;
    if (m_rewardHandler) {
        handled = m_rewardHandler(reward, qty);
    }

    switch (reward.type) {
        case RewardType::Gold:
        case RewardType::Currency:
            if (!handled) m_playerStats.gold += qty;
            break;
        case RewardType::Item:
            if (!handled && !reward.target.empty()) m_playerStats.itemCount[reward.target] += qty;
            break;
        case RewardType::Reputation:
            if (!reward.target.empty()) m_playerStats.reputation[reward.target] += qty;
            break;
        case RewardType::Skill:
            if (!reward.target.empty()) m_playerStats.skills[reward.target] = true;
            break;
        case RewardType::Quest:
            if (!reward.target.empty()) {
                if (Quest* next = getQuest(reward.target)) {
                    if (next->getState() == QuestState::Locked) {
                        next->setState(QuestState::Available);
                    }
                    scanAvailableQuests();
                }
            }
            break;
        case RewardType::Custom:
            reward.give();
            break;
        default:
            break;
    }
}

void QuestManager::updateQuestStates() {
    std::vector<Quest*> active = m_activeQuests;
    for (Quest* quest : active) {
        if (quest->getState() != QuestState::Active) {
            syncQuestState(quest);
        } else if (quest->checkFailureConditions()) {
            failQuest(quest->getId());
        } else if (quest->isComplete() && quest->getCompletionNPC().empty()) {
            completeQuest(quest->getId());
        }
    }
    scanAvailableQuests();
}

void QuestManager::sortActiveQuests() {
    std::sort(m_activeQuests.begin(), m_activeQuests.end(),
        [](Quest* a, Quest* b) {
            if (a->getPriority() != b->getPriority()) {
                return a->getPriority() > b->getPriority();
            }
            return a->getProgress() > b->getProgress();
        });
}

Quest* QuestManager::generateKillQuest(const std::string& enemyType, int count, const sf::Vector2f& area) {
    auto quest = std::make_unique<Quest>("dynamic_kill_" + std::to_string(m_rng()), "Chasse aux " + enemyType);
    quest->setDescription("Tuez " + std::to_string(count) + " " + enemyType + " dans la région.");
    quest->setType(QuestType::Dynamic);

    QuestObjective obj;
    obj.id = "kill_" + enemyType;
    obj.type = ObjectiveType::Kill;
    obj.target = enemyType;
    obj.required = count;
    obj.description = "Tuez " + std::to_string(count) + " " + enemyType;
    obj.position = area;
    quest->addObjective(obj);

    quest->addReward(QuestPresets::giveXP(count * 50));
    quest->addReward(QuestPresets::giveGold(count * 10));

    Quest* result = quest.get();
    registerQuest(std::move(quest));
    return result;
}

Quest* QuestManager::generateCollectQuest(const std::string& itemId, int count) {
    auto quest = std::make_unique<Quest>("dynamic_collect_" + std::to_string(m_rng()), "Collecte d'objets");
    quest->setDescription("Collectez " + std::to_string(count) + " " + itemId + ".");
    quest->setType(QuestType::Dynamic);

    QuestObjective obj;
    obj.id = "collect_" + itemId;
    obj.type = ObjectiveType::Collect;
    obj.target = itemId;
    obj.required = count;
    obj.description = "Collectez " + std::to_string(count) + " " + itemId;
    quest->addObjective(obj);

    quest->addReward(QuestPresets::giveXP(count * 30));

    Quest* result = quest.get();
    registerQuest(std::move(quest));
    return result;
}

Quest* QuestManager::generateDeliveryQuest(const std::string& fromNPC, const std::string& toNPC) {
    auto quest = std::make_unique<Quest>("dynamic_delivery_" + std::to_string(m_rng()), "Livraison");
    quest->setDescription("Livrez le colis à " + toNPC + ".");
    quest->setType(QuestType::Side);
    quest->setGiverNPC(fromNPC);
    quest->setTargetNPC(toNPC);
    quest->setCompletionNPC(toNPC);

    QuestObjective obj;
    obj.id = "deliver";
    obj.type = ObjectiveType::Deliver;
    obj.target = "package";
    obj.required = 1;
    obj.description = "Parlez à " + toNPC;
    quest->addObjective(obj);

    quest->addReward(QuestPresets::giveGold(100));

    Quest* result = quest.get();
    registerQuest(std::move(quest));
    return result;
}

Quest* QuestManager::generateEscortQuest(const std::string& npcId, const sf::Vector2f& destination) {
    auto quest = std::make_unique<Quest>("dynamic_escort_" + std::to_string(m_rng()), "Escorte");
    quest->setDescription("Escortez " + npcId + " jusqu'à destination.");
    quest->setType(QuestType::Side);
    quest->setTargetNPC(npcId);

    QuestObjective obj;
    obj.id = "escort";
    obj.type = ObjectiveType::Reach;
    obj.target = npcId;
    obj.required = 1;
    obj.position = destination;
    obj.radius = 50.f;
    obj.description = "Escortez " + npcId;
    quest->addObjective(obj);

    quest->addReward(QuestPresets::giveXP(200));

    Quest* result = quest.get();
    registerQuest(std::move(quest));
    return result;
}

Quest* QuestManager::generateCustomQuest(const std::string& id, const std::string& name, std::function<void(Quest&)> builder) {
    auto quest = std::make_unique<Quest>(id, name);
    if (builder) builder(*quest);
    Quest* result = quest.get();
    registerQuest(std::move(quest));
    return result;
}

void QuestManager::resetDailyQuests() { resetQuestsOfType(QuestType::Daily); }

void QuestManager::resetWeeklyQuests() { resetQuestsOfType(QuestType::Weekly); }

void QuestManager::resetQuestsOfType(QuestType type) {
    for (auto& pair : m_quests) {
        Quest* q = pair.second.get();
        if (q->getType() != type || q->isGenerated()) continue;
        const QuestState st = q->getState();
        if (st != QuestState::Completed && st != QuestState::Rewarded && st != QuestState::Failed) continue;
        m_completedQuests.erase(std::remove(m_completedQuests.begin(), m_completedQuests.end(), q), m_completedQuests.end());
        m_failedQuests.erase(std::remove(m_failedQuests.begin(), m_failedQuests.end(), q), m_failedQuests.end());
        q->reset();
    }
    scanAvailableQuests();
}

void QuestManager::setGameTime(int day, float hour) {
    const bool first = !m_hasGameTime;
    const int previousDay = m_gameDay;
    const int previousHour = static_cast<int>(m_timeOfDay);
    m_gameDay = day < 1 ? 1 : day;
    m_timeOfDay = hour;
    m_hasGameTime = true;
    if (!first && m_gameDay > previousDay) {
        resetDailyQuests();
        if ((m_gameDay - 1) / 7 > (previousDay - 1) / 7) resetWeeklyQuests();
    } else if (first || previousHour != static_cast<int>(hour)) {
        scanAvailableQuests();
    }
}

bool QuestManager::canStartDaily(const std::string& questId) const {
    const Quest* quest = getQuestConst(questId);
    if (!quest || quest->getType() != QuestType::Daily) return false;
    return quest->getState() == QuestState::Available || quest->getState() == QuestState::Locked;
}

bool QuestManager::canStartWeekly(const std::string& questId) const {
    const Quest* quest = getQuestConst(questId);
    if (!quest || quest->getType() != QuestType::Weekly) return false;
    return quest->getState() == QuestState::Available || quest->getState() == QuestState::Locked;
}

bool QuestManager::saveToFile(const std::string& filePath) {
    nlohmann::json j = toJson();
    std::ofstream file(filePath);
    if (!file.is_open()) return false;
    file << j.dump(4);
    return true;
}

namespace {
// Verifie tout le fichier AVANT de toucher aux quetes chargees : fromJson()
// commence par tout effacer.
bool isValidQuestSave(const nlohmann::json& j) {
    if (!j.is_object() || (!j.contains("quests") && !j.contains("playerStats"))) return false;
    if (j.contains("quests")) {
        if (!j["quests"].is_object()) return false;
        for (const auto& [id, questJson] : j["quests"].items()) {
            Quest probe;
            if (!probe.loadFromJson(questJson)) return false;
        }
    }
    if (j.contains("playerStats")) {
        const auto& ps = j["playerStats"];
        if (!ps.is_object()) return false;
        for (const char* key : {"level", "gold", "score", "distance"})
            if (ps.contains(key) && !ps[key].is_number()) return false;
        for (const char* key : {"faction", "class", "race"})
            if (ps.contains(key) && !ps[key].is_string()) return false;
        for (const char* key : {"reputation", "killCount", "itemCount", "interactCount", "skills", "customStats"}) {
            if (!ps.contains(key)) continue;
            if (!ps[key].is_object()) return false;
            const bool isBool = std::string(key) == "skills";
            for (const auto& [name, value] : ps[key].items())
                if (isBool ? !value.is_boolean() : !value.is_number()) return false;
        }
    }
    return true;
}
} // namespace

bool QuestManager::loadFromFile(const std::string& filePath) {
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j = nlohmann::json::parse(file, nullptr, false);
        if (j.is_discarded() || !isValidQuestSave(j)) return false;
        fromJson(j);
        return true;
    } catch (...) {
        return false;
    }
}

bool QuestManager::savePlayerProgress(const std::string& filePath) {
    nlohmann::json j;
    j["level"] = m_playerStats.level;
    j["gold"] = m_playerStats.gold;
    j["score"] = m_playerStats.score;
    j["distance"] = m_playerStats.distance;
    j["reputation"] = m_playerStats.reputation;
    j["killCount"] = m_playerStats.killCount;
    j["itemCount"] = m_playerStats.itemCount;
    j["interactCount"] = m_playerStats.interactCount;
    j["skills"] = m_playerStats.skills;
    j["customStats"] = m_playerStats.customStats;
    j["faction"] = m_playerStats.faction;
    j["class"] = m_playerStats.playerClass;
    j["race"] = m_playerStats.race;

    std::ofstream file(filePath);
    if (!file.is_open()) return false;
    file << j.dump(4);
    return true;
}

bool QuestManager::loadPlayerProgress(const std::string& filePath) {
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j = nlohmann::json::parse(file, nullptr, false);
        if (j.is_discarded()) return false;

        m_playerStats.level = j.value("level", 1);
    m_playerStats.gold = j.value("gold", 0);
    m_playerStats.score = j.value("score", 0);
    m_playerStats.distance = j.value("distance", 0.f);

    if (j.contains("reputation")) {
        for (auto& [key, value] : j["reputation"].items()) {
            m_playerStats.reputation[key] = value.get<int>();
        }
    }
    if (j.contains("killCount")) {
        for (auto& [key, value] : j["killCount"].items()) {
            m_playerStats.killCount[key] = value.get<int>();
        }
    }
    if (j.contains("itemCount")) {
        for (auto& [key, value] : j["itemCount"].items()) {
            m_playerStats.itemCount[key] = value.get<int>();
        }
    }
    if (j.contains("interactCount")) {
        for (auto& [key, value] : j["interactCount"].items()) {
            m_playerStats.interactCount[key] = value.get<int>();
        }
    }
    if (j.contains("skills")) {
        for (auto& [key, value] : j["skills"].items()) {
            m_playerStats.skills[key] = value.get<bool>();
        }
    }
    if (j.contains("customStats")) {
        for (auto& [key, value] : j["customStats"].items()) {
            m_playerStats.customStats[key] = value.get<int>();
        }
    }

    m_playerStats.faction = j.value("faction", "");
    m_playerStats.playerClass = j.value("class", "");
    m_playerStats.race = j.value("race", "");

        scanAvailableQuests();
        return true;
    } catch (...) {
        return false;
    }
}

nlohmann::json QuestManager::toJson() const {
    nlohmann::json j;
    for (const auto& pair : m_quests) {
        j["quests"][pair.first] = pair.second->toJson();
    }
    j["playerStats"]["level"] = m_playerStats.level;
    j["playerStats"]["gold"] = m_playerStats.gold;
    j["playerStats"]["score"] = m_playerStats.score;
    j["playerStats"]["distance"] = m_playerStats.distance;
    j["playerStats"]["reputation"] = m_playerStats.reputation;
    j["playerStats"]["killCount"] = m_playerStats.killCount;
    j["playerStats"]["itemCount"] = m_playerStats.itemCount;
    j["playerStats"]["interactCount"] = m_playerStats.interactCount;
    j["playerStats"]["skills"] = m_playerStats.skills;
    j["playerStats"]["customStats"] = m_playerStats.customStats;
    j["playerStats"]["faction"] = m_playerStats.faction;
    j["playerStats"]["class"] = m_playerStats.playerClass;
    j["playerStats"]["race"] = m_playerStats.race;
    if (m_hasGameTime) j["gameTime"] = {{"day", m_gameDay}, {"hour", m_timeOfDay}};
    return j;
}

void QuestManager::fromJson(const nlohmann::json& j) {
    clearQuests();
    m_hasGameTime = j.contains("gameTime");
    if (m_hasGameTime) {
        m_gameDay = j["gameTime"].value("day", 1);
        m_timeOfDay = j["gameTime"].value("hour", 12.f);
    }
    if (j.contains("quests")) {
        for (auto& [id, questJson] : j["quests"].items()) {
            registerQuest(Quest::fromJson(questJson));
        }
    }
    if (j.contains("playerStats")) {
        const auto& ps = j["playerStats"];
        m_playerStats.level = ps.value("level", 1);
        m_playerStats.gold = ps.value("gold", 0);
        m_playerStats.score = ps.value("score", 0);
        m_playerStats.distance = ps.value("distance", 0.f);
        if (ps.contains("reputation")) {
            for (auto& [key, value] : ps["reputation"].items()) {
                m_playerStats.reputation[key] = value.get<int>();
            }
        }
        if (ps.contains("killCount")) {
            for (auto& [key, value] : ps["killCount"].items()) {
                m_playerStats.killCount[key] = value.get<int>();
            }
        }
        if (ps.contains("itemCount")) {
            for (auto& [key, value] : ps["itemCount"].items()) {
                m_playerStats.itemCount[key] = value.get<int>();
            }
        }
        if (ps.contains("interactCount")) {
            for (auto& [key, value] : ps["interactCount"].items()) {
                m_playerStats.interactCount[key] = value.get<int>();
            }
        }
        if (ps.contains("skills")) {
            for (auto& [key, value] : ps["skills"].items()) {
                m_playerStats.skills[key] = value.get<bool>();
            }
        }
        if (ps.contains("customStats")) {
            for (auto& [key, value] : ps["customStats"].items()) {
                m_playerStats.customStats[key] = value.get<int>();
            }
        }
        m_playerStats.faction = ps.value("faction", "");
        m_playerStats.playerClass = ps.value("class", "");
        m_playerStats.race = ps.value("race", "");
    }
    rebuildStateLists();
}

bool QuestManager::saveToIniFile(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    toIni(ini);
    return ini.SaveFile(filePath.c_str()) >= 0;
}

bool QuestManager::loadFromIniFile(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (ini.LoadFile(filePath.c_str()) < 0) return false;
    fromIni(ini);
    return true;
}

bool QuestManager::savePlayerProgressToIni(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    ini.SetLongValue("Player", "level", m_playerStats.level);
    ini.SetLongValue("Player", "gold", m_playerStats.gold);
    ini.SetLongValue("Player", "score", m_playerStats.score);
    ini.SetDoubleValue("Player", "distance", m_playerStats.distance);
    ini.SetValue("Player", "faction", m_playerStats.faction.c_str());
    ini.SetValue("Player", "class", m_playerStats.playerClass.c_str());
    ini.SetValue("Player", "race", m_playerStats.race.c_str());

    for (const auto& [key, value] : m_playerStats.reputation) {
        ini.SetLongValue("Reputation", key.c_str(), value);
    }
    for (const auto& [key, value] : m_playerStats.killCount) {
        ini.SetLongValue("KillCount", key.c_str(), value);
    }
    for (const auto& [key, value] : m_playerStats.itemCount) {
        ini.SetLongValue("ItemCount", key.c_str(), value);
    }

    return ini.SaveFile(filePath.c_str()) >= 0;
}

bool QuestManager::loadPlayerProgressFromIni(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (ini.LoadFile(filePath.c_str()) < 0) return false;

    m_playerStats.level = (int)ini.GetLongValue("Player", "level", 1);
    m_playerStats.gold = (int)ini.GetLongValue("Player", "gold", 0);
    m_playerStats.score = (int)ini.GetLongValue("Player", "score", 0);
    m_playerStats.distance = (float)ini.GetDoubleValue("Player", "distance", 0.0);
    m_playerStats.faction = ini.GetValue("Player", "faction", "");
    m_playerStats.playerClass = ini.GetValue("Player", "class", "");
    m_playerStats.race = ini.GetValue("Player", "race", "");

    CSimpleIniA::TNamesDepend keys;
    ini.GetAllKeys("Reputation", keys);
    for (const auto& key : keys) {
        m_playerStats.reputation[key.pItem] = (int)ini.GetLongValue("Reputation", key.pItem, 0);
    }
    ini.GetAllKeys("KillCount", keys);
    for (const auto& key : keys) {
        m_playerStats.killCount[key.pItem] = (int)ini.GetLongValue("KillCount", key.pItem, 0);
    }
    ini.GetAllKeys("ItemCount", keys);
    for (const auto& key : keys) {
        m_playerStats.itemCount[key.pItem] = (int)ini.GetLongValue("ItemCount", key.pItem, 0);
    }

    scanAvailableQuests();
    return true;
}

void QuestManager::toIni(CSimpleIniA& ini) const {
    for (const auto& pair : m_quests) {
        pair.second->toIni(ini, "Quest_" + pair.first);
    }
}

void QuestManager::fromIni(CSimpleIniA& ini) {
    clearQuests();
    CSimpleIniA::TNamesDepend sections;
    ini.GetAllSections(sections);
    for (const auto& section : sections) {
        std::string sectionName = section.pItem;
        if (sectionName.find("Quest_") == 0) {
            registerQuest(Quest::fromIni(ini, sectionName));
        }
    }
    rebuildStateLists();
}

std::string QuestManager::exportToJsonString() const {
    return toJson().dump(4);
}

bool QuestManager::importFromJsonString(const std::string& jsonString) {
    try {
        nlohmann::json j = nlohmann::json::parse(jsonString);
        fromJson(j);
        return true;
    } catch (...) {
        return false;
    }
}

std::string QuestManager::exportToIniString() const {
    CSimpleIniA ini;
    ini.SetUnicode();
    toIni(ini);
    std::string result;
    SI_Error err = ini.Save(result);
    if (err < 0) return "";
    return result;
}

bool QuestManager::importFromIniString(const std::string& iniString) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (ini.LoadData(iniString.c_str()) < 0) return false;
    fromIni(ini);
    return true;
}

bool QuestManager::exportToFile(const std::string& filePath) {
    std::string ext = std::filesystem::path(filePath).extension().string();
    if (ext == ".json") return saveToFile(filePath);
    if (ext == ".ini") return saveToIniFile(filePath);
    return false;
}

bool QuestManager::importFromFile(const std::string& filePath) {
    std::string ext = std::filesystem::path(filePath).extension().string();
    if (ext == ".json") return loadFromFile(filePath);
    if (ext == ".ini") return loadFromIniFile(filePath);
    return false;
}

void QuestManager::update(float dt) {
    std::vector<Quest*> active = m_activeQuests;
    for (Quest* quest : active) {
        quest->update(dt);
        syncQuestState(quest);
    }
    updateQuestStates();
    autoUpdate(dt);
}

void QuestManager::autoUpdate(float dt) {
    m_autoScanTimer += dt;
    if (m_autoScanTimer >= m_autoScanInterval) {
        m_autoScanTimer = 0.f;
        scanAvailableQuests();
    }

    for (auto& pair : m_quests) {
        pair.second->autoUpdate(dt);
    }
}

void QuestManager::printQuestLog() const {
    std::cout << "\n=== QUEST LOG ===" << std::endl;
    std::cout << "Total Quests: " << m_quests.size() << std::endl;
    std::cout << "Active Quests: " << m_activeQuests.size() << std::endl;
    for (Quest* q : m_activeQuests) {
        std::cout << "  - " << q->getName() << " [" << (int)(q->getProgress() * 100) << "%]" << std::endl;
    }
    std::cout << "Available Quests: " << m_availableQuests.size() << std::endl;
    std::cout << "Completed Quests: " << m_completedQuests.size() << std::endl;
    std::cout << "Failed Quests: " << m_failedQuests.size() << std::endl;
    std::cout << "=================" << std::endl;
}

void QuestManager::resetAll() {
    clearQuests();
    m_playerStats = PlayerStats();
    m_hasGameTime = false;
    m_gameDay = 1;
    m_activeQuests.clear();
    m_completedQuests.clear();
    m_availableQuests.clear();
    m_failedQuests.clear();
}

// =========================================================
// NOUVELLES IMPLÉMENTATIONS D'API DIRECTE
// =========================================================

void QuestManager::createQuest(const std::string& id, const std::string& name) {
    auto quest = std::make_unique<Quest>(id, name);
    registerQuest(std::move(quest));
}

void QuestManager::deleteQuest(const std::string& id) {
    unregisterQuest(id);
}

void QuestManager::setQuestDescription(const std::string& questId, const std::string& description) {
    Quest* q = getQuest(questId);
    if (q) q->setDescription(description);
}

void QuestManager::setQuestType(const std::string& questId, QuestType type) {
    Quest* q = getQuest(questId);
    if (!q) return;
    auto& oldVec = m_questsByType[q->getType()];
    oldVec.erase(std::remove(oldVec.begin(), oldVec.end(), q), oldVec.end());
    q->setType(type);
    m_questsByType[type].push_back(q);
}

void QuestManager::setQuestPriority(const std::string& questId, int priority) {
    Quest* q = getQuest(questId);
    if (q) q->setPriority(priority);
}

void QuestManager::setQuestTimeLimit(const std::string& questId, float seconds) {
    Quest* q = getQuest(questId);
    if (q) q->setTimeLimit(seconds);
}

void QuestManager::setQuestMaxRepeat(const std::string& questId, int maxRepeat) {
    Quest* q = getQuest(questId);
    if (q) q->setMaxRepeat(maxRepeat);
}

void QuestManager::setQuestAutoDetection(const std::string& questId, bool enabled) {
    Quest* q = getQuest(questId);
    if (q) q->setAutoDetectionEnabled(enabled);
}

void QuestManager::setQuestGiver(const std::string& questId, const std::string& npcId) {
    Quest* q = getQuest(questId);
    if (!q) return;
    auto& oldVec = m_questsByGiver[q->getGiverNPC()];
    oldVec.erase(std::remove(oldVec.begin(), oldVec.end(), q), oldVec.end());
    q->setGiverNPC(npcId);
    m_questsByGiver[npcId].push_back(q);
}

void QuestManager::setQuestTargetNPC(const std::string& questId, const std::string& npcId) {
    Quest* q = getQuest(questId);
    if (q) q->setTargetNPC(npcId);
}

void QuestManager::setQuestCompletionNPC(const std::string& questId, const std::string& npcId) {
    Quest* q = getQuest(questId);
    if (q) q->setCompletionNPC(npcId);
}

void QuestManager::addObjective(const std::string& questId, ObjectiveType type, const std::string& target, int required) {
    Quest* q = getQuest(questId);
    if (!q) return;

    QuestObjective obj;
    obj.type = type;
    obj.target = target;
    obj.required = required;
    obj.id = "obj_" + std::to_string(q->getObjectives().size());

    switch (type) {
        case ObjectiveType::Kill:
            obj.description = "Tuez " + std::to_string(required) + " " + target;
            break;
        case ObjectiveType::Collect:
            obj.description = "Collectez " + std::to_string(required) + " " + target;
            break;
        case ObjectiveType::Talk:
            obj.description = "Parlez à " + target;
            break;
        case ObjectiveType::Reach:
            obj.description = "Atteignez la zone";
            break;
        case ObjectiveType::Deliver:
            obj.description = "Livrez " + std::to_string(required) + " " + target;
            break;
        case ObjectiveType::UseItem:
            obj.description = "Utilisez " + std::to_string(required) + " " + target;
            break;
        case ObjectiveType::Interact:
            obj.description = "Interagissez avec " + target;
            break;
        case ObjectiveType::Timer:
            obj.description = "Survivez pendant " + std::to_string(required) + " secondes";
            break;
        default:
            obj.description = target;
            break;
    }

    q->addObjective(obj);
}

void QuestManager::addObjective(const std::string& questId, const QuestObjective& objective) {
    Quest* q = getQuest(questId);
    if (q) q->addObjective(objective);
}

void QuestManager::addOptionalObjective(const std::string& questId, ObjectiveType type, const std::string& target, int required) {
    Quest* q = getQuest(questId);
    if (!q) return;

    QuestObjective obj;
    obj.type = type;
    obj.target = target;
    obj.required = required;
    obj.optional = true;
    obj.id = "opt_" + std::to_string(q->getOptionalObjectives().size());
    q->addOptionalObjective(obj);
}

void QuestManager::addReachObjective(const std::string& questId, const sf::Vector2f& position, float radius) {
    Quest* q = getQuest(questId);
    if (!q) return;

    QuestObjective obj;
    obj.type = ObjectiveType::Reach;
    obj.position = position;
    obj.radius = radius;
    obj.required = 1;
    obj.description = "Atteignez la zone";
    q->addObjective(obj);
}

void QuestManager::addTalkObjective(const std::string& questId, const std::string& npcId) {
    addObjective(questId, ObjectiveType::Talk, npcId, 1);
}

void QuestManager::addCollectObjective(const std::string& questId, const std::string& itemId, int count) {
    addObjective(questId, ObjectiveType::Collect, itemId, count);
}

void QuestManager::addKillObjective(const std::string& questId, const std::string& enemyType, int count) {
    addObjective(questId, ObjectiveType::Kill, enemyType, count);
}

void QuestManager::addDeliverObjective(const std::string& questId, const std::string& itemId, const std::string& toNPC, int count) {
    Quest* q = getQuest(questId);
    if (!q) return;

    QuestObjective obj;
    obj.type = ObjectiveType::Deliver;
    obj.target = itemId;
    obj.required = count;
    obj.description = "Livrez " + std::to_string(count) + " " + itemId + " à " + toNPC;
    q->addObjective(obj);
}

void QuestManager::addTimerObjective(const std::string& questId, float seconds) {
    addObjective(questId, ObjectiveType::Timer, "", static_cast<int>(seconds));
}

void QuestManager::addUseItemObjective(const std::string& questId, const std::string& itemId, int count) {
    addObjective(questId, ObjectiveType::UseItem, itemId, count);
}

void QuestManager::addInteractObjective(const std::string& questId, const std::string& objectId, int count) {
    addObjective(questId, ObjectiveType::Interact, objectId, count);
}

void QuestManager::addDistanceObjective(const std::string& questId, float meters) {
    addObjective(questId, ObjectiveType::Distance, "", static_cast<int>(meters));
}

void QuestManager::addReward(const std::string& questId, RewardType type, const std::string& target, int amount) {
    Quest* q = getQuest(questId);
    if (!q) return;

    QuestReward reward;
    reward.type = type;
    reward.target = target;
    reward.amount = amount;
    q->addReward(reward);
}

void QuestManager::addRewardXP(const std::string& questId, int amount) {
    addReward(questId, RewardType::Experience, "", amount);
}

void QuestManager::addRewardGold(const std::string& questId, int amount) {
    addReward(questId, RewardType::Gold, "", amount);
}

void QuestManager::addRewardItem(const std::string& questId, const std::string& itemId, int count) {
    addReward(questId, RewardType::Item, itemId, count);
}

void QuestManager::addRewardSkill(const std::string& questId, const std::string& skillId) {
    addReward(questId, RewardType::Skill, skillId, 1);
}

void QuestManager::addRewardQuest(const std::string& questId, const std::string& nextQuestId) {
    addReward(questId, RewardType::Quest, nextQuestId, 1);
}

void QuestManager::addRewardReputation(const std::string& questId, const std::string& faction, int amount) {
    addReward(questId, RewardType::Reputation, faction, amount);
}

void QuestManager::addRewardRandomItem(const std::string& questId, const std::string& itemId, int minCount, int maxCount) {
    Quest* q = getQuest(questId);
    if (!q) return;

    QuestReward reward;
    reward.type = RewardType::Item;
    reward.target = itemId;
    reward.random = true;
    reward.minAmount = minCount;
    reward.maxAmount = maxCount;
    q->addReward(reward);
}

void QuestManager::addRewardChoice(const std::string& questId, const std::vector<QuestReward>& choices) {
    Quest* q = getQuest(questId);
    if (!q) return;

    QuestReward reward;
    reward.type = RewardType::Custom;
    reward.isChoice = true;
    reward.choices = choices;
    q->addReward(reward);
}

void QuestManager::addPrerequisite(const std::string& questId, ConditionType type, const std::string& target, int value) {
    Quest* q = getQuest(questId);
    if (!q) return;

    QuestCondition cond;
    cond.type = type;
    cond.target = target;
    cond.value = value;
    q->addPrerequisite(cond);
}

void QuestManager::addPrerequisiteLevel(const std::string& questId, int level) {
    addPrerequisite(questId, ConditionType::Level, "", level);
}

void QuestManager::addPrerequisiteQuest(const std::string& questId, const std::string& requiredQuestId) {
    addPrerequisite(questId, ConditionType::QuestComplete, requiredQuestId, 1);
}

void QuestManager::addPrerequisiteItem(const std::string& questId, const std::string& itemId, int count) {
    addPrerequisite(questId, ConditionType::HasItem, itemId, count);
}

void QuestManager::addPrerequisiteSkill(const std::string& questId, const std::string& skillId) {
    addPrerequisite(questId, ConditionType::HasSkill, skillId, 1);
}

void QuestManager::addPrerequisiteReputation(const std::string& questId, const std::string& faction, int amount) {
    addPrerequisite(questId, ConditionType::Reputation, faction, amount);
}

void QuestManager::addPrerequisiteGold(const std::string& questId, int amount) {
    addPrerequisite(questId, ConditionType::Gold, "", amount);
}

void QuestManager::addPrerequisiteClass(const std::string& questId, const std::string& className) {
    addPrerequisite(questId, ConditionType::Class, className, 1);
}

void QuestManager::addPrerequisiteRace(const std::string& questId, const std::string& race) {
    addPrerequisite(questId, ConditionType::Race, race, 1);
}

void QuestManager::addPrerequisiteFaction(const std::string& questId, const std::string& faction) {
    addPrerequisite(questId, ConditionType::Faction, faction, 1);
}

void QuestManager::addPrerequisiteStat(const std::string& questId, const std::string& statName, int value) {
    addPrerequisite(questId, ConditionType::Stat, statName, value);
}

void QuestManager::addPrerequisiteKillCount(const std::string& questId, const std::string& enemyType, int count) {
    addPrerequisite(questId, ConditionType::KillCount, enemyType, count);
}

void QuestManager::addFailureCondition(const std::string& questId, ConditionType type, const std::string& target, int value) {
    Quest* q = getQuest(questId);
    if (!q) return;

    QuestCondition cond;
    cond.type = type;
    cond.target = target;
    cond.value = value;
    q->addFailureCondition(cond);
}

void QuestManager::setQuestStartSound(const std::string& questId, const std::string& soundId) {
    Quest* q = getQuest(questId);
    if (q) q->setStartSound(soundId);
}

void QuestManager::setQuestCompleteSound(const std::string& questId, const std::string& soundId) {
    Quest* q = getQuest(questId);
    if (q) q->setCompleteSound(soundId);
}

void QuestManager::setQuestFailSound(const std::string& questId, const std::string& soundId) {
    Quest* q = getQuest(questId);
    if (q) q->setFailSound(soundId);
}

void QuestManager::setQuestUpdateSound(const std::string& questId, const std::string& soundId) {
    Quest* q = getQuest(questId);
    if (q) q->setUpdateSound(soundId);
}

void QuestManager::onQuestStart(const std::string& questId, std::function<void(Quest&)> callback) {
    Quest* q = getQuest(questId);
    if (q) q->onStart(callback);
}

void QuestManager::onQuestComplete(const std::string& questId, std::function<void(Quest&)> callback) {
    Quest* q = getQuest(questId);
    if (q) q->onComplete(callback);
}

void QuestManager::onQuestFail(const std::string& questId, std::function<void(Quest&)> callback) {
    Quest* q = getQuest(questId);
    if (q) q->onFail(callback);
}

void QuestManager::onQuestAbandon(const std::string& questId, std::function<void(Quest&)> callback) {
    Quest* q = getQuest(questId);
    if (q) q->onAbandon(callback);
}

void QuestManager::onQuestProgress(const std::string& questId, std::function<void(Quest&)> callback) {
    Quest* q = getQuest(questId);
    if (q) q->onProgress(callback);
}

void QuestManager::onObjectiveUpdate(const std::string& questId, std::function<void(Quest&, const QuestObjective&)> callback) {
    Quest* q = getQuest(questId);
    if (q) q->onObjectiveUpdate(callback);
}

void QuestManager::startQuestNow(const std::string& questId) {
    startQuest(questId);
}

void QuestManager::completeQuestNow(const std::string& questId) {
    completeQuest(questId);
}

void QuestManager::failQuestNow(const std::string& questId) {
    failQuest(questId);
}

void QuestManager::abandonQuestNow(const std::string& questId) {
    abandonQuest(questId);
}

bool QuestManager::isQuestActive(const std::string& questId) const {
    const Quest* q = getQuestConst(questId);
    return q && q->isActive();
}

bool QuestManager::isQuestCompleted(const std::string& questId) const {
    const Quest* q = getQuestConst(questId);
    return q && (q->getState() == QuestState::Completed || q->getState() == QuestState::Rewarded);
}

bool QuestManager::isQuestAvailable(const std::string& questId) const {
    const Quest* q = getQuestConst(questId);
    return q && q->isAvailable();
}

bool QuestManager::isQuestFailed(const std::string& questId) const {
    const Quest* q = getQuestConst(questId);
    return q && q->isFailed();
}

bool QuestManager::isQuestLocked(const std::string& questId) const {
    const Quest* q = getQuestConst(questId);
    return q && q->getState() == QuestState::Locked;
}

// =========================================================
// QUEST VIEWER IMPLEMENTATIONS
// =========================================================

QuestViewer::QuestViewer()
    : m_titleText(getDummyFont()),
      m_descriptionText(getDummyFont()),
      m_objectiveText(getDummyFont()),
      m_rewardText(getDummyFont()),
      m_progressText(getDummyFont()),
      m_statusText(getDummyFont())
{
    m_panel.setFillColor(sf::Color(20, 20, 40, 230));
    m_panel.setOutlineThickness(2);
    m_panel.setOutlineColor(sf::Color(100, 100, 150));

    m_selectedPanel.setFillColor(sf::Color(60, 60, 100, 200));

    m_titleText.setFillColor(sf::Color::Yellow);
    m_descriptionText.setFillColor(sf::Color(200, 200, 200));
    m_objectiveText.setFillColor(sf::Color(180, 180, 180));
    m_rewardText.setFillColor(sf::Color(100, 255, 100));
    m_progressText.setFillColor(sf::Color(150, 150, 150));
    m_statusText.setFillColor(sf::Color(200, 200, 100));

    m_titleText.setCharacterSize(24);
    m_descriptionText.setCharacterSize(14);
    m_objectiveText.setCharacterSize(16);
    m_rewardText.setCharacterSize(14);
    m_progressText.setCharacterSize(12);
    m_statusText.setCharacterSize(12);

    updateLayout();
}

void QuestViewer::setManager(QuestManager& manager) {
    m_manager = &manager;
    refreshList();
}

void QuestViewer::setFont(const sf::Font& font) {
    m_font = font;
    m_titleText.setFont(font);
    m_statusText.setFont(font);
    m_descriptionText.setFont(font);
    m_objectiveText.setFont(font);
    m_rewardText.setFont(font);
    m_progressText.setFont(font);
    updateTexts();
}

void QuestViewer::setPosition(const sf::Vector2f& pos) {
    m_position = pos;
    updateLayout();
}

void QuestViewer::setSize(const sf::Vector2f& size) {
    m_size = size;
    updateLayout();
}

void QuestViewer::show() {
    m_visible = true;
    refreshList();
}

void QuestViewer::hide() {
    m_visible = false;
}

void QuestViewer::toggle() {
    m_visible = !m_visible;
    if (m_visible) refreshList();
}

void QuestViewer::setShowCompleted(bool show) {
    m_showCompleted = show;
    refreshList();
}

void QuestViewer::setSearchFilter(const std::string& filter) {
    m_searchFilter = filter;
    refreshList();
}

void QuestViewer::setTypeFilter(QuestType type) {
    m_typeFilter = type;
    m_filterByType = true;
    refreshList();
}

void QuestViewer::clearTypeFilter() {
    m_filterByType = false;
    refreshList();
}

void QuestViewer::updateLayout() {
    m_panel.setPosition(m_position);
    m_panel.setSize(m_size);

    m_titleText.setPosition({m_position.x + 20, m_position.y + 20});
    m_statusText.setPosition({m_position.x + m_size.x - 120, m_position.y + 25});
    m_descriptionText.setPosition({m_position.x + 20, m_position.y + 60});
    m_objectiveText.setPosition({m_position.x + 20, m_position.y + 120});
    m_rewardText.setPosition({m_position.x + 20, m_position.y + 400});
    m_progressText.setPosition({m_position.x + 20, m_position.y + m_size.y - 50});
}

void QuestViewer::updateTexts() {
    if (m_font.getInfo().family.empty()) return;
    m_titleText.setFont(m_font);
    m_statusText.setFont(m_font);
    m_descriptionText.setFont(m_font);
    m_objectiveText.setFont(m_font);
    m_rewardText.setFont(m_font);
    m_progressText.setFont(m_font);
}

void QuestViewer::refreshList() {
    if (!m_manager) return;

    m_displayedQuests.clear();

    std::vector<Quest*> sourceQuests;
    if (m_showCompleted) {
        sourceQuests = m_manager->getCompletedQuests();
    } else {
        sourceQuests = m_manager->getActiveQuests();
        auto available = m_manager->getAvailableQuests();
        sourceQuests.insert(sourceQuests.end(), available.begin(), available.end());
    }

    for (Quest* q : sourceQuests) {
        if (!m_searchFilter.empty()) {
            if (q->getName().find(m_searchFilter) == std::string::npos &&
                q->getDescription().find(m_searchFilter) == std::string::npos) {
                continue;
            }
        }
        if (m_filterByType && q->getType() != m_typeFilter) continue;
        m_displayedQuests.push_back(q);
    }

    if (m_selectedIndex >= (int)m_displayedQuests.size()) {
        m_selectedIndex = m_displayedQuests.empty() ? -1 : (int)m_displayedQuests.size() - 1;
    }
    updateSelected();
}

void QuestViewer::updateSelected() {
    if (m_selectedIndex >= 0 && m_selectedIndex < (int)m_displayedQuests.size()) {
        Quest* q = m_displayedQuests[m_selectedIndex];
        m_titleText.setString(q->getName());
        m_descriptionText.setString(q->getDescription());
        m_statusText.setString(getStateString(q->getState()));

        std::string objText = "Objectifs:\n";
        for (const auto& obj : q->getObjectives()) {
            objText += "  " + getObjectiveText(obj) + "\n";
        }
        if (!q->getOptionalObjectives().empty()) {
            objText += "\nOptionnels:\n";
            for (const auto& obj : q->getOptionalObjectives()) {
                objText += "  " + getObjectiveText(obj) + "\n";
            }
        }
        m_objectiveText.setString(objText);

        m_rewardText.setString("Recompenses: XP + Or + Items");

        float progress = q->getProgress();
        std::string progressStr = "Progression: " + std::to_string((int)(progress * 100)) + "%";
        if (q->getCurrentObjective()) {
            progressStr += " " + getObjectiveText(*q->getCurrentObjective());
        }
        m_progressText.setString(progressStr);
    }
}

Quest* QuestViewer::getSelectedQuest() const {
    if (m_selectedIndex >= 0 && m_selectedIndex < (int)m_displayedQuests.size()) {
        return m_displayedQuests[m_selectedIndex];
    }
    return nullptr;
}

std::string QuestViewer::getObjectiveText(const QuestObjective& obj) const {
    std::string text = obj.description.empty() ? obj.target : obj.description;
    if (obj.type == ObjectiveType::Kill) text += " (" + std::to_string(obj.current) + "/" + std::to_string(obj.required) + ")";
    else if (obj.type == ObjectiveType::Collect) text += " (" + std::to_string(obj.current) + "/" + std::to_string(obj.required) + ")";
    else if (obj.type == ObjectiveType::Timer) text += " (" + std::to_string((int)obj.timeRemaining) + "s restant)";
    else if (obj.type == ObjectiveType::Distance) text += " (" + std::to_string(obj.current) + "/" + std::to_string(obj.required) + "m)";
    else if (obj.type != ObjectiveType::Reach && obj.type != ObjectiveType::Talk) {
        if (obj.required > 1) text += " (" + std::to_string(obj.current) + "/" + std::to_string(obj.required) + ")";
    }
    return text;
}

std::string QuestViewer::getStateString(QuestState state) const {
    switch (state) {
        case QuestState::Locked: return "VERROUILLEE";
        case QuestState::Available: return "DISPONIBLE";
        case QuestState::Active: return "ACTIVE";
        case QuestState::Completed: return "TERMINEE";
        case QuestState::Failed: return "ECHOUEE";
        case QuestState::Abandoned: return "ABANDONNEE";
        case QuestState::Rewarded: return "RECOMPENSEE";
        default: return "INCONNUE";
    }
}

void QuestViewer::selectNext() {
    if (m_selectedIndex + 1 < (int)m_displayedQuests.size()) {
        m_selectedIndex++;
        updateSelected();
    }
}

void QuestViewer::selectPrevious() {
    if (m_selectedIndex > 0) {
        m_selectedIndex--;
        updateSelected();
    }
}

void QuestViewer::selectQuest(int index) {
    if (index >= 0 && index < (int)m_displayedQuests.size()) {
        m_selectedIndex = index;
        updateSelected();
    }
}

void QuestViewer::handleEvent(const sf::Event& event, const sf::Vector2f& mousePos) {
    if (!m_visible) return;

    if (const auto* mouse = event.getIf<sf::Event::MouseButtonPressed>()) {
        if (mouse->button == sf::Mouse::Button::Left) {
            if (m_panel.getGlobalBounds().contains(mousePos)) {
                int itemHeight = 30;
                int startY = m_position.y + 20;
                int index = (itemHeight > 0) ? (((int)mousePos.y - startY) / itemHeight) : -1;
                if (index >= 0 && index < (int)m_displayedQuests.size()) {
                    selectQuest(index);
                }
            }
        }
    }
}

void QuestViewer::update(float dt) {
    static float timer = 0.f;
    timer += dt;
    if (timer >= 1.f) {
        timer = 0.f;
        if (m_visible) refreshList();
    }
}

void QuestViewer::render(sf::RenderWindow& window) {
    if (!m_visible || !m_manager) return;

    if (m_font.getInfo().family.empty()) return;

    window.draw(m_panel);

    int y = m_position.y + 20;
    int itemHeight = 30;
    for (int i = 0; i < (int)m_displayedQuests.size() && i < 15; i++) {
        sf::RectangleShape item({m_size.x - 40, (float)itemHeight});
        item.setPosition({m_position.x + 20, (float)y});

        if (i == m_selectedIndex) {
            item.setFillColor(sf::Color(80, 80, 120, 180));
        } else {
            item.setFillColor(sf::Color(40, 40, 60, 150));
        }
        window.draw(item);

        sf::Text questText(m_font, m_displayedQuests[i]->getName(), 16);
        questText.setFillColor(m_displayedQuests[i]->isActive() ? sf::Color::White : sf::Color(150, 150, 150));
        questText.setPosition({m_position.x + 25, (float)y + 5});
        window.draw(questText);

        float progress = m_displayedQuests[i]->getProgress();
        sf::RectangleShape progressBar({(m_size.x - 40) * progress, 4});
        progressBar.setPosition({m_position.x + 25, (float)y + 25});
        progressBar.setFillColor(sf::Color(0, 200, 0));
        window.draw(progressBar);

        y += itemHeight;
    }

    if (m_selectedIndex >= 0 && m_selectedIndex < (int)m_displayedQuests.size()) {
        window.draw(m_titleText);
        window.draw(m_statusText);
        window.draw(m_descriptionText);
        window.draw(m_objectiveText);
        window.draw(m_rewardText);
        window.draw(m_progressText);
    }
}

} // namespace Quest
} // namespace win