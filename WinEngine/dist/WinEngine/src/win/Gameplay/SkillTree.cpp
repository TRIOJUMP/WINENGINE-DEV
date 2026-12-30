// win/Gameplay/SkillTree.cpp
#include <win/Gameplay/SkillTree.hpp>
#include <win/Utils/Logger.hpp>
#include <win/Gameplay/InventorySystem.hpp>
#include <chrono>
#include <fstream>
#include <cmath>
#include <random>

namespace win {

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
        (void)texture.resize({1, 1});
        initialized = true;
    }
    return texture;
}

// =========================================================
// SKILL EFFECT
// =========================================================
void SkillEffect::apply(void* userData) const {
    if (m_customEffect) {
        m_customEffect(userData);
        return;
    }

    float finalValue = m_value;
    if (m_isRandom) {
        static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
        std::uniform_real_distribution<float> dist(m_minValue, m_maxValue);
        finalValue = dist(rng);
    }

    WIN_LOG_DEBUG("Apply effect: " + m_target + " = " + std::to_string(finalValue));
}

nlohmann::json SkillEffect::toJson() const {
    nlohmann::json j;
    j["type"] = static_cast<int>(m_type);
    j["target"] = m_target;
    j["value"] = m_value;
    j["minValue"] = m_minValue;
    j["maxValue"] = m_maxValue;
    j["isRandom"] = m_isRandom;
    j["stackLimit"] = m_stackLimit;
    j["targetType"] = static_cast<int>(m_targetType);
    return j;
}

SkillEffect SkillEffect::fromJson(const nlohmann::json& j) {
    SkillEffect e;
    e.m_type = static_cast<SkillEffectType>(j.value("type", 0));
    e.m_target = j.value("target", "");
    e.m_value = j.value("value", 0.f);
    e.m_minValue = j.value("minValue", 0.f);
    e.m_maxValue = j.value("maxValue", 0.f);
    e.m_isRandom = j.value("isRandom", false);
    e.m_stackLimit = j.value("stackLimit", 1);
    e.m_targetType = static_cast<SkillTarget>(j.value("targetType", 0));
    return e;
}

SkillEffect SkillEffect::flat(const std::string& target, float value) {
    SkillEffect e;
    e.m_type = SkillEffectType::FlatBonus;
    e.m_target = target;
    e.m_value = value;
    return e;
}

SkillEffect SkillEffect::percent(const std::string& target, float value) {
    SkillEffect e;
    e.m_type = SkillEffectType::PercentBonus;
    e.m_target = target;
    e.m_value = value;
    return e;
}

SkillEffect SkillEffect::multiplier(const std::string& target, float value) {
    SkillEffect e;
    e.m_type = SkillEffectType::Multiplier;
    e.m_target = target;
    e.m_value = value;
    return e;
}

SkillEffect SkillEffect::random(const std::string& target, float minVal, float maxVal) {
    SkillEffect e;
    e.m_type = SkillEffectType::FlatBonus;
    e.m_target = target;
    e.m_minValue = minVal;
    e.m_maxValue = maxVal;
    e.m_isRandom = true;
    return e;
}

SkillEffect SkillEffect::custom(std::function<void(void*)> cb) {
    SkillEffect e;
    e.m_type = SkillEffectType::Custom;
    e.m_customEffect = cb;
    return e;
}

// =========================================================
// SKILL CONDITION
// =========================================================
bool SkillCondition::check() const {
    if (m_customCheck) return m_customCheck();
    return true;
}

nlohmann::json SkillCondition::toJson() const {
    nlohmann::json j;
    j["type"] = m_type;
    j["target"] = m_target;
    j["intValue"] = m_intValue;
    j["floatValue"] = m_floatValue;
    return j;
}

SkillCondition SkillCondition::fromJson(const nlohmann::json& j) {
    SkillCondition c;
    c.m_type = j.value("type", "");
    c.m_target = j.value("target", "");
    c.m_intValue = j.value("intValue", 0);
    c.m_floatValue = j.value("floatValue", 0.f);
    return c;
}

SkillCondition SkillCondition::level(int lvl) {
    SkillCondition c;
    c.m_type = "level";
    c.m_intValue = lvl;
    return c;
}

SkillCondition SkillCondition::points(int pts) {
    SkillCondition c;
    c.m_type = "points";
    c.m_intValue = pts;
    return c;
}

SkillCondition SkillCondition::skill(const std::string& skillId) {
    SkillCondition c;
    c.m_type = "skill";
    c.m_target = skillId;
    c.m_intValue = 1;
    return c;
}

SkillCondition SkillCondition::skillLevel(const std::string& skillId, int level) {
    SkillCondition c;
    c.m_type = "skillLevel";
    c.m_target = skillId;
    c.m_intValue = level;
    return c;
}

SkillCondition SkillCondition::gold(int amount) {
    SkillCondition c;
    c.m_type = "gold";
    c.m_intValue = amount;
    return c;
}

SkillCondition SkillCondition::quest(const std::string& questId) {
    SkillCondition c;
    c.m_type = "quest";
    c.m_target = questId;
    c.m_intValue = 1;
    return c;
}

SkillCondition SkillCondition::kill(const std::string& enemyType, int count) {
    SkillCondition c;
    c.m_type = "kill";
    c.m_target = enemyType;
    c.m_intValue = count;
    return c;
}

SkillCondition SkillCondition::time(float hours) {
    SkillCondition c;
    c.m_type = "time";
    c.m_floatValue = hours;
    return c;
}

SkillCondition SkillCondition::custom(std::function<bool()> cb) {
    SkillCondition c;
    c.m_type = "custom";
    c.m_customCheck = cb;
    return c;
}

// =========================================================
// SKILL COST
// =========================================================
nlohmann::json SkillCost::toJson() const {
    nlohmann::json j;
    j["skillPoints"] = m_skillPoints;
    j["gold"] = m_gold;
    j["level"] = m_level;
    j["items"] = m_items;
    j["requiredQuest"] = m_requiredQuest;
    return j;
}

SkillCost SkillCost::fromJson(const nlohmann::json& j) {
    SkillCost cost;
    cost.m_skillPoints = j.value("skillPoints", 1);
    cost.m_gold = j.value("gold", 0);
    cost.m_level = j.value("level", 0);
    if (j.contains("items")) {
        for (auto& [key, val] : j["items"].items()) {
            cost.m_items[key] = val.get<int>();
        }
    }
    cost.m_requiredQuest = j.value("requiredQuest", "");
    return cost;
}

SkillCost SkillCost::points(int pts) {
    SkillCost cost;
    cost.m_skillPoints = pts;
    return cost;
}

SkillCost SkillCost::gold(int amount) {
    SkillCost cost;
    cost.m_gold = amount;
    return cost;
}

SkillCost SkillCost::level(int lvl) {
    SkillCost cost;
    cost.m_level = lvl;
    return cost;
}

SkillCost SkillCost::item(const std::string& itemId, int quantity) {
    SkillCost cost;
    cost.m_items[itemId] = quantity;
    return cost;
}

// =========================================================
// SKILL
// =========================================================
Skill::Skill(const std::string& id, const std::string& name) : m_id(id), m_name(name) {}

bool Skill::canLearn(const std::vector<std::string>& ownedSkills, int playerLevel, int availablePoints, int gold) const {
    if (m_currentLevel >= m_maxLevel) return false;
    if (availablePoints < m_cost.getSkillPoints()) return false;
    if (gold < m_cost.getGold()) return false;
    if (playerLevel < m_cost.getLevel()) return false;

    for (const auto& prereq : m_prerequisites) {
        if (std::find(ownedSkills.begin(), ownedSkills.end(), prereq) == ownedSkills.end()) return false;
    }

    for (const auto& cond : m_conditions) {
        if (!cond.check()) return false;
    }

    return true;
}

bool Skill::learn() {
    if (m_currentLevel >= m_maxLevel) return false;
    if (m_currentLevel > 0) return false;       // avant : remettait le niveau à 1
    m_currentLevel = 1;
    m_currentCooldown = 0.f;
    // les effets sont appliqués par SkillTree::applyEffects (avant : appliqués deux fois)

    if (m_onLearn) m_onLearn(*this, m_currentLevel);
    return true;
}

bool Skill::upgrade() {
    if (m_currentLevel >= m_maxLevel) return false;
    if (m_currentLevel == 0) return learn();

    int oldLevel = m_currentLevel;
    m_currentLevel++;

    if (m_onUpgrade) m_onUpgrade(*this, oldLevel, m_currentLevel);
    return true;
}

bool Skill::activate() {
    if (m_currentLevel == 0) return false;
    if (m_type == Type::Toggle && m_isActive) return deactivate();
    if (m_currentCooldown > 0.f) return false;

    m_currentCooldown = m_cooldown;
    m_isActive = true;

    for (const auto& effect : m_effects) effect.apply();

    if (m_onActivate) m_onActivate(*this);
    return true;
}

bool Skill::deactivate() {
    if (!m_isActive) return false;

    m_isActive = false;

    if (m_onDeactivate) m_onDeactivate(*this);
    return true;
}

void Skill::updateCooldown(float dt) {
    if (m_currentCooldown > 0.f) {
        m_currentCooldown -= dt;
        if (m_currentCooldown < 0.f) m_currentCooldown = 0.f;
    }
}

void Skill::reset() {
    m_currentLevel = 0;
    m_currentCooldown = 0.f;
    m_isActive = false;
}

nlohmann::json Skill::toJson() const {
    nlohmann::json j;
    j["id"] = m_id;
    j["name"] = m_name;
    j["description"] = m_description;
    j["flavorText"] = m_flavorText;
    j["iconId"] = m_iconId;
    j["type"] = static_cast<int>(m_type);
    j["maxLevel"] = m_maxLevel;
    j["currentLevel"] = m_currentLevel;
    j["cooldown"] = m_cooldown;
    j["position"] = {{"x", m_position.x}, {"y", m_position.y}};
    j["color"] = {{"r", m_color.r}, {"g", m_color.g}, {"b", m_color.b}, {"a", m_color.a}};
    j["soundId"] = m_soundId;
    j["visible"] = m_visible;

    for (const auto& effect : m_effects) j["effects"].push_back(effect.toJson());
    for (const auto& cond : m_conditions) j["conditions"].push_back(cond.toJson());
    j["prerequisites"] = m_prerequisites;
    j["children"] = m_children;
    j["cost"] = m_cost.toJson();

    return j;
}

void Skill::fromJson(const nlohmann::json& j) {
    m_id = j.value("id", "");
    m_name = j.value("name", "");
    m_description = j.value("description", "");
    m_flavorText = j.value("flavorText", "");
    m_iconId = j.value("iconId", "");
    m_type = static_cast<Type>(j.value("type", 0));
    m_maxLevel = j.value("maxLevel", 1);
    m_currentLevel = j.value("currentLevel", 0);
    m_cooldown = j.value("cooldown", 0.f);
    m_soundId = j.value("soundId", "");
    m_visible = j.value("visible", true);

    if (j.contains("position")) {
        m_position.x = j["position"].value("x", 0.f);
        m_position.y = j["position"].value("y", 0.f);
    }
    if (j.contains("color")) {
        m_color.r = j["color"].value("r", 100);
        m_color.g = j["color"].value("g", 100);
        m_color.b = j["color"].value("b", 200);
        m_color.a = j["color"].value("a", 255);
    }

    if (j.contains("effects")) {
        for (const auto& e : j["effects"]) m_effects.push_back(SkillEffect::fromJson(e));
    }
    if (j.contains("conditions")) {
        for (const auto& c : j["conditions"]) m_conditions.push_back(SkillCondition::fromJson(c));
    }
    if (j.contains("prerequisites")) {
        for (const auto& p : j["prerequisites"]) m_prerequisites.push_back(p.get<std::string>());
    }
    if (j.contains("children")) {
        for (const auto& c : j["children"]) m_children.push_back(c.get<std::string>());
    }
    if (j.contains("cost")) m_cost = SkillCost::fromJson(j["cost"]);
}

Skill Skill::create(const std::string& id, const std::string& name) {
    return Skill(id, name);
}

// =========================================================
// PLAYER SKILL STATS
// =========================================================
void PlayerSkillStats::reset() {
    level = 1;
    totalPoints = 0;
    spentPoints = 0;
    gold = 0;
    playTimeHours = 0.f;
    kills.clear();
    questsCompleted.clear();
    itemsCollected.clear();
    customStats.clear();
    playerClass.clear();
    race.clear();
    faction.clear();
}

nlohmann::json PlayerSkillStats::toJson() const {
    nlohmann::json j;
    j["level"] = level;
    j["totalPoints"] = totalPoints;
    j["spentPoints"] = spentPoints;
    j["gold"] = gold;
    j["playTimeHours"] = playTimeHours;
    j["kills"] = kills;
    j["questsCompleted"] = questsCompleted;
    j["itemsCollected"] = itemsCollected;
    j["customStats"] = customStats;
    j["playerClass"] = playerClass;
    j["race"] = race;
    j["faction"] = faction;
    return j;
}

void PlayerSkillStats::fromJson(const nlohmann::json& j) {
    level = j.value("level", 1);
    totalPoints = j.value("totalPoints", 0);
    spentPoints = j.value("spentPoints", 0);
    gold = j.value("gold", 0);
    playTimeHours = j.value("playTimeHours", 0.f);
    playerClass = j.value("playerClass", "");
    race = j.value("race", "");
    faction = j.value("faction", "");
    kills.clear(); questsCompleted.clear(); itemsCollected.clear(); customStats.clear();

    if (j.contains("kills")) {
        for (auto& [key, val] : j["kills"].items()) kills[key] = val.get<int>();
    }
    if (j.contains("questsCompleted")) {
        for (auto& [key, val] : j["questsCompleted"].items()) questsCompleted[key] = val.get<int>();
    }
    if (j.contains("itemsCollected")) {
        for (auto& [key, val] : j["itemsCollected"].items()) itemsCollected[key] = val.get<int>();
    }
    if (j.contains("customStats")) {
        for (auto& [key, val] : j["customStats"].items()) customStats[key] = val.get<float>();
    }
}

// =========================================================
// SKILL TREE
// =========================================================
void SkillTree::clear() {
    m_skills.clear();
    m_rootSkills.clear();
    m_learnedSkills.clear();
    m_stats.reset();
}

Skill& SkillTree::addSkill(const std::string& id, const std::string& name) {
    Skill skill(id, name);
    m_skills[id] = skill;
    return m_skills[id];
}

bool SkillTree::addRoot(const std::string& skillId) {
    if (m_skills.find(skillId) == m_skills.end()) return false;
    if (std::find(m_rootSkills.begin(), m_rootSkills.end(), skillId) == m_rootSkills.end()) {
        m_rootSkills.push_back(skillId);
    }
    return true;
}

bool SkillTree::addConnection(const std::string& from, const std::string& to) {
    auto fromIt = m_skills.find(from);
    auto toIt = m_skills.find(to);
    if (fromIt == m_skills.end() || toIt == m_skills.end()) return false;

    if (std::find(fromIt->second.getChildren().begin(), fromIt->second.getChildren().end(), to) == fromIt->second.getChildren().end()) {
        fromIt->second.addChild(to);
    }
    if (std::find(toIt->second.getPrerequisites().begin(), toIt->second.getPrerequisites().end(), from) == toIt->second.getPrerequisites().end()) {
        toIt->second.addPrerequisite(from);
    }
    return true;
}

bool SkillTree::setRoots(const std::vector<std::string>& rootIds) {
    m_rootSkills.clear();
    for (const auto& id : rootIds) {
        if (!addRoot(id)) return false;
    }
    return true;
}

bool SkillTree::loadFromFile(const std::string& filePath) {
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        return loadFromJson(j);
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to load skill tree: " + std::string(e.what()));
        return false;
    }
}

bool SkillTree::saveToFile(const std::string& filePath) const {
    try {
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to save skill tree: " + std::string(e.what()));
        return false;
    }
}

bool SkillTree::loadFromJson(const nlohmann::json& j) {
    // Copie de secours : un fichier abime ne doit pas effacer l'arbre en cours.
    const auto oldName = m_name;
    const auto oldVersion = m_version;
    const auto oldStats = m_stats;
    const auto oldSkills = m_skills;
    const auto oldRoots = m_rootSkills;
    const auto oldLearned = m_learnedSkills;
    try {
        clear();
        m_name = j.value("name", "");
        m_version = j.value("version", "1.0");
        if (j.contains("stats")) m_stats.fromJson(j["stats"]);
        if (j.contains("skills")) {
            for (const auto& [id, skillJson] : j["skills"].items()) {
                Skill skill;
                skill.fromJson(skillJson);
                skill.setId(id);
                if (skill.getCurrentLevel() > skill.getMaxLevel()) {
                    nlohmann::json fixed = skillJson;
                    fixed["currentLevel"] = skill.getMaxLevel();
                    skill = Skill();
                    skill.fromJson(fixed);
                    skill.setId(id);
                }
                m_skills[id] = skill;
            }
        }
        if (j.contains("roots")) for (const auto& root : j["roots"]) m_rootSkills.push_back(root.get<std::string>());
        updateLearnedList();
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR(std::string("SkillTree::loadFromJson: ") + e.what());
        m_name = oldName; m_version = oldVersion; m_stats = oldStats;
        m_skills = oldSkills; m_rootSkills = oldRoots; m_learnedSkills = oldLearned;
        return false;
    }
}

nlohmann::json SkillTree::toJson() const {
    nlohmann::json j;
    j["name"] = m_name;
    j["version"] = m_version;
    j["stats"] = m_stats.toJson();

    for (const auto& [id, skill] : m_skills) {
        j["skills"][id] = skill.toJson();
    }

    j["roots"] = m_rootSkills;

    return j;
}

void SkillTree::setStats(const PlayerSkillStats& stats) {
    m_stats = stats;
    updateLearnedList();
}

void SkillTree::addKill(const std::string& enemyType, int count) {
    m_stats.kills[enemyType] += count;
}

void SkillTree::addQuestCompleted(const std::string& questId) {
    m_stats.questsCompleted[questId] += 1;
}

void SkillTree::addItemCollected(const std::string& itemId, int count) {
    m_stats.itemsCollected[itemId] += count;
}

void SkillTree::addGold(int amount) {
    m_stats.gold += amount;
}

void SkillTree::addPlayTime(float dt) {
    m_stats.playTimeHours += dt / 3600.f;
}

void SkillTree::setLevel(int level) {
    m_stats.level = level;
}

void SkillTree::setPlayerClass(const std::string& className) {
    m_stats.playerClass = className;
}

void SkillTree::setRace(const std::string& race) {
    m_stats.race = race;
}

void SkillTree::setFaction(const std::string& faction) {
    m_stats.faction = faction;
}

void SkillTree::setCustomStat(const std::string& key, float value) {
    m_stats.customStats[key] = value;
}

float SkillTree::getCustomStat(const std::string& key) const {
    auto it = m_stats.customStats.find(key);
    return it != m_stats.customStats.end() ? it->second : 0.f;
}

void SkillTree::addPoints(int amount) {
    m_stats.totalPoints += amount;
    if (m_onPointsChanged) m_onPointsChanged(m_stats.totalPoints, m_stats.spentPoints);
}

void SkillTree::removePoints(int amount) {
    m_stats.totalPoints = std::max(0, m_stats.totalPoints - amount);
    if (m_onPointsChanged) m_onPointsChanged(m_stats.totalPoints, m_stats.spentPoints);
}

void SkillTree::setTotalPoints(int points) {
    m_stats.totalPoints = points;
    if (m_onPointsChanged) m_onPointsChanged(m_stats.totalPoints, m_stats.spentPoints);
}

void SkillTree::updateLearnedList() {
    m_learnedSkills.clear();
    for (const auto& [id, skill] : m_skills) {
        if (skill.getCurrentLevel() > 0) {
            m_learnedSkills.push_back(id);
        }
    }
}

bool SkillTree::checkPrerequisites(const Skill& skill) const {
    for (const auto& prereqId : skill.getPrerequisites()) {
        auto it = m_skills.find(prereqId);
        if (it == m_skills.end() || it->second.getCurrentLevel() == 0) return false;
    }
    for (const auto& cond : skill.getConditions()) if (!checkCondition(cond)) return false;
    return true;
}

bool SkillTree::checkCondition(const SkillCondition& cond) const {
    const std::string& t = cond.getType();
    if (t.empty() || t == "none") return true;
    if (t == "custom") return cond.checkCustom();
    if (t == "level") return m_stats.level >= cond.getIntValue();
    if (t == "points") return getAvailablePoints() >= cond.getIntValue();
    if (t == "gold") return m_stats.gold >= cond.getIntValue();
    if (t == "skill") return hasSkill(cond.getTarget());
    if (t == "skillLevel") return getSkillLevel(cond.getTarget()) >= cond.getIntValue();
    if (t == "quest") { auto it = m_stats.questsCompleted.find(cond.getTarget()); return it != m_stats.questsCompleted.end() && it->second > 0; }
    if (t == "kill") {
        if (cond.getTarget().empty()) { int total = 0; for (const auto& [k, v] : m_stats.kills) total += v; return total >= cond.getIntValue(); }
        auto it = m_stats.kills.find(cond.getTarget());
        return it != m_stats.kills.end() && it->second >= cond.getIntValue();
    }
    if (t == "time") return m_stats.playTimeHours >= cond.getFloatValue();
    if (t == "class") return m_stats.playerClass == cond.getTarget();
    if (t == "race") return m_stats.race == cond.getTarget();
    if (t == "faction") return m_stats.faction == cond.getTarget();
    if (t == "stat") return getCustomStat(cond.getTarget()) >= cond.getFloatValue();
    if (m_conditionHandler) return m_conditionHandler(cond);
    WIN_LOG_WARNING("SkillTree: condition inconnue '" + t + "' (refusee)");
    return false;
}

bool SkillTree::checkCost(const SkillCost& cost) const {
    if (cost.getSkillPoints() > 0 && getAvailablePoints() < cost.getSkillPoints()) return false;
    if (cost.getGold() > 0 && m_stats.gold < cost.getGold()) return false;
    if (cost.getLevel() > 0 && m_stats.level < cost.getLevel()) return false;
    if (!cost.getRequiredQuest().empty()) {
        auto it = m_stats.questsCompleted.find(cost.getRequiredQuest());
        if (it == m_stats.questsCompleted.end() || it->second <= 0) return false;
    }
    for (const auto& [itemId, qty] : cost.getItems()) {
        if (qty <= 0) continue;
        if (!m_inventory || m_inventory->getItemCount(itemId) < qty) return false;
    }
    return true;
}

void SkillTree::applyCost(const SkillCost& cost) {
    if (cost.getSkillPoints() > 0) {
        m_stats.spentPoints += cost.getSkillPoints();
        if (m_onPointsChanged) m_onPointsChanged(m_stats.totalPoints, m_stats.spentPoints);
    }
    if (cost.getGold() > 0) m_stats.gold = std::max(0, m_stats.gold - cost.getGold());
    if (m_inventory) {
        for (const auto& [itemId, qty] : cost.getItems()) if (qty > 0) m_inventory->removeItem(itemId, qty);
    }
}

void SkillTree::applyEffects(const Skill& skill) {
    for (const auto& effect : skill.getEffects()) {
        effect.apply();
        if (m_onEffectApplied) m_onEffectApplied(effect);
    }
}

void SkillTree::triggerEvent(const std::string& eventName) {
    WIN_LOG_DEBUG("Skill tree event: " + eventName);
}

bool SkillTree::canLearn(const std::string& skillId) const {
    auto it = m_skills.find(skillId);
    if (it == m_skills.end()) return false;

    const auto& skill = it->second;
    if (skill.getCurrentLevel() >= skill.getMaxLevel()) return false;
    if (!checkPrerequisites(skill)) return false;
    if (!checkCost(skill.getCost())) return false;

    return true;
}

bool SkillTree::canUpgrade(const std::string& skillId) const {
    auto it = m_skills.find(skillId);
    if (it == m_skills.end()) return false;

    const auto& skill = it->second;
    if (skill.getCurrentLevel() >= skill.getMaxLevel()) return false;
    if (skill.getCurrentLevel() == 0) return canLearn(skillId);

    return checkCost(skill.getCost());
}

bool SkillTree::learnSkill(const std::string& skillId) {
    if (getSkillLevel(skillId) > 0) return false;      // déjà appris : upgradeSkill
    if (!canLearn(skillId)) return false;

    auto it = m_skills.find(skillId);
    if (it == m_skills.end()) return false;

    if (it->second.learn()) {
        applyCost(it->second.getCost());
        updateLearnedList();
        applyEffects(it->second);
        if (m_onSkillLearned) m_onSkillLearned(skillId, it->second.getCurrentLevel());
        triggerEvent("skill_learned:" + skillId);
        return true;
    }
    return false;
}

bool SkillTree::upgradeSkill(const std::string& skillId) {
    if (!canUpgrade(skillId)) return false;

    auto it = m_skills.find(skillId);
    if (it == m_skills.end()) return false;

    int oldLevel = it->second.getCurrentLevel();
    if (it->second.upgrade()) {
        applyCost(it->second.getCost());
        updateLearnedList();
        applyEffects(it->second);
        if (m_onSkillUpgraded) m_onSkillUpgraded(skillId, oldLevel, it->second.getCurrentLevel());
        triggerEvent("skill_upgraded:" + skillId);
        return true;
    }
    return false;
}

bool SkillTree::activateSkill(const std::string& skillId) {
    auto it = m_skills.find(skillId);
    if (it == m_skills.end()) return false;

    if (it->second.activate()) {
        if (m_onSkillActivated) m_onSkillActivated(skillId, it->second.getCooldown());
        triggerEvent("skill_activated:" + skillId);
        return true;
    }
    return false;
}

bool SkillTree::deactivateSkill(const std::string& skillId) {
    auto it = m_skills.find(skillId);
    if (it == m_skills.end()) return false;
    return it->second.deactivate();
}

void SkillTree::reset() {
    for (auto& [id, skill] : m_skills) {
        skill.reset();
    }
    m_stats.spentPoints = 0;
    updateLearnedList();
    if (m_onPointsChanged) m_onPointsChanged(m_stats.totalPoints, m_stats.spentPoints);
}

void SkillTree::resetTree() {
    reset();
    m_stats.totalPoints = 0;
    if (m_onPointsChanged) m_onPointsChanged(0, 0);
}

Skill* SkillTree::getSkill(const std::string& id) {
    auto it = m_skills.find(id);
    return it != m_skills.end() ? &it->second : nullptr;
}

const Skill* SkillTree::getSkill(const std::string& id) const {
    auto it = m_skills.find(id);
    return it != m_skills.end() ? &it->second : nullptr;
}

bool SkillTree::hasSkill(const std::string& id) const {
    auto it = m_skills.find(id);
    return it != m_skills.end() && it->second.getCurrentLevel() > 0;
}

int SkillTree::getSkillLevel(const std::string& id) const {
    auto it = m_skills.find(id);
    return it != m_skills.end() ? it->second.getCurrentLevel() : 0;
}

float SkillTree::getSkillCooldown(const std::string& id) const {
    auto it = m_skills.find(id);
    return it != m_skills.end() ? it->second.getCurrentCooldown() : 0.f;
}

bool SkillTree::isSkillOnCooldown(const std::string& id) const {
    return getSkillCooldown(id) > 0.f;
}

std::vector<std::string> SkillTree::getAvailableSkills() const {
    std::vector<std::string> result;
    for (const auto& [id, skill] : m_skills) {
        if (skill.getCurrentLevel() == 0 && canLearn(id)) {
            result.push_back(id);
        }
    }
    return result;
}

float SkillTree::getCompletionPercentage() const {
    if (m_skills.empty()) return 0.f;

    int totalLevels = 0;
    int earnedLevels = 0;

    for (const auto& [id, skill] : m_skills) {
        totalLevels += skill.getMaxLevel();
        earnedLevels += skill.getCurrentLevel();
    }

    return totalLevels > 0 ? (float)earnedLevels / totalLevels * 100.f : 0.f;
}

float SkillTree::getEffectValue(const std::string& target, SkillEffectType type) const {
    float total = (type == SkillEffectType::Multiplier) ? 1.f : 0.f;
    for (const auto& skillId : m_learnedSkills) {
        auto it = m_skills.find(skillId);
        if (it == m_skills.end()) continue;
        int lvl = it->second.getCurrentLevel();
        for (const auto& effect : it->second.getEffects()) {
            if (effect.getTarget() != target || effect.getType() != type) continue;
            float v = effect.getEffectiveValue();
            if (type == SkillEffectType::Multiplier) total *= std::pow(v, (float)lvl);
            else total += v * lvl;
        }
    }
    return total;
}

float SkillTree::computeStat(const std::string& target, float base) const {
    return (base + getEffectValue(target, SkillEffectType::FlatBonus))
         * (1.f + getEffectValue(target, SkillEffectType::PercentBonus) / 100.f)
         * getEffectValue(target, SkillEffectType::Multiplier);
}

nlohmann::json SkillTree::saveProgress() const {
    nlohmann::json j;
    j["stats"] = m_stats.toJson();
    for (const auto& [id, s] : m_skills)
        if (s.getCurrentLevel() > 0 || s.isActive()) j["skills"][id] = {{"level", s.getCurrentLevel()}, {"active", s.isActive()}};
    return j;
}

bool SkillTree::loadProgress(const nlohmann::json& j) {
    const auto oldSkills = m_skills;
    const auto oldStats = m_stats;
    try {
        for (auto& [id, s] : m_skills) s.reset();
        if (j.contains("stats")) m_stats.fromJson(j["stats"]);
        if (j.contains("skills")) {
            for (const auto& [id, sj] : j["skills"].items()) {
                auto it = m_skills.find(id);
                if (it == m_skills.end()) continue;
                const int maxLevel = std::max(0, it->second.getMaxLevel());
                const int level = std::clamp(sj.value("level", 0), 0, maxLevel);
                it->second.setLevelUnchecked(level, sj.value("active", false));
            }
        }
        updateLearnedList();
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR(std::string("SkillTree::loadProgress: ") + e.what());
        m_skills = oldSkills; m_stats = oldStats;
        updateLearnedList();
        return false;
    }
}

std::vector<SkillEffect> SkillTree::getEffectsByTarget(const std::string& target) const {
    std::vector<SkillEffect> result;

    for (const auto& skillId : m_learnedSkills) {
        auto it = m_skills.find(skillId);
        if (it != m_skills.end()) {
            for (const auto& effect : it->second.getEffects()) {
                if (effect.getTarget() == target) {
                    result.push_back(effect);
                }
            }
        }
    }

    return result;
}

std::vector<SkillEffect> SkillTree::getEffectsByType(SkillEffectType type) const {
    std::vector<SkillEffect> result;

    for (const auto& skillId : m_learnedSkills) {
        auto it = m_skills.find(skillId);
        if (it != m_skills.end()) {
            for (const auto& effect : it->second.getEffects()) {
                if (effect.getType() == type) {
                    result.push_back(effect);
                }
            }
        }
    }

    return result;
}

void SkillTree::applyAllEffects() {
    for (const auto& skillId : m_learnedSkills) {
        auto it = m_skills.find(skillId);
        if (it != m_skills.end()) {
            applyEffects(it->second);
        }
    }
}

void SkillTree::applyEffect(const SkillEffect& effect) {
    effect.apply();
    if (m_onEffectApplied) m_onEffectApplied(effect);
}

void SkillTree::update(float dt) {
    for (auto& [id, skill] : m_skills) {
        skill.updateCooldown(dt);
    }
}

void SkillTree::print() const {
    WIN_LOG_INFO("=== Skill Tree: " + m_name + " ===");
    WIN_LOG_INFO("Version: " + m_version);
    WIN_LOG_INFO("Total Points: " + std::to_string(m_stats.totalPoints));
    WIN_LOG_INFO("Spent Points: " + std::to_string(m_stats.spentPoints));
    WIN_LOG_INFO("Available Points: " + std::to_string(getAvailablePoints()));
    WIN_LOG_INFO("Player Level: " + std::to_string(m_stats.level));
    WIN_LOG_INFO("Completion: " + std::to_string(getCompletionPercentage()) + "%");
    WIN_LOG_INFO("Learned Skills: " + std::to_string(m_learnedSkills.size()));

    for (const auto& id : m_learnedSkills) {
        auto it = m_skills.find(id);
        if (it != m_skills.end()) {
            WIN_LOG_INFO("  - " + id + ": " + it->second.getName() + " (lvl " + std::to_string(it->second.getCurrentLevel()) + ")");
        }
    }
}

void SkillTree::validate() const {
    WIN_LOG_INFO("Validating skill tree: " + m_name);

    // Vérifier les racines
    if (m_rootSkills.empty()) {
        WIN_LOG_WARNING("No root skills defined!");
    }

    // Vérifier les références circulaires
    std::unordered_map<std::string, bool> visited;
    std::function<bool(const std::string&)> hasCycle = [&](const std::string& id) -> bool {
        visited[id] = true;
        auto it = m_skills.find(id);
        if (it != m_skills.end()) {
            for (const auto& childId : it->second.getChildren()) {
                if (visited.find(childId) != visited.end()) {
                    return true;
                }
                if (hasCycle(childId)) return true;
            }
        }
        visited.erase(id);
        return false;
    };

    for (const auto& rootId : m_rootSkills) {
        visited.clear();
        if (hasCycle(rootId)) {
            WIN_LOG_ERROR("Cycle detected in skill tree!");
            return;
        }
    }

    WIN_LOG_INFO("Skill tree validation passed!");
}

// =========================================================
// SKILL TREE VIEW
// =========================================================
SkillTreeView::SkillTreeView()
    : m_titleText(getDummyFont()), m_pointsText(getDummyFont()),
      m_selectedName(getDummyFont()), m_selectedDesc(getDummyFont()),
      m_selectedEffect(getDummyFont()), m_selectedCost(getDummyFont()),
      m_buttonText(getDummyFont()) {

    m_background.setFillColor(sf::Color(30, 30, 40, 230));
    m_background.setOutlineThickness(2);
    m_background.setOutlineColor(sf::Color(100, 100, 150));

    m_detailPanel.setFillColor(sf::Color(20, 20, 30, 240));
    m_detailPanel.setOutlineThickness(1);
    m_detailPanel.setOutlineColor(sf::Color(80, 80, 120));

    m_titleText.setFillColor(sf::Color::Yellow);
    m_pointsText.setFillColor(sf::Color(255, 215, 0));
    m_selectedName.setFillColor(sf::Color::Yellow);
    m_selectedDesc.setFillColor(sf::Color(200, 200, 200));
    m_selectedEffect.setFillColor(sf::Color(150, 255, 150));
    m_selectedCost.setFillColor(sf::Color(255, 150, 150));
    m_buttonText.setFillColor(sf::Color::White);

    m_titleText.setCharacterSize(24);
    m_pointsText.setCharacterSize(18);
    m_selectedName.setCharacterSize(20);
    m_selectedDesc.setCharacterSize(14);
    m_selectedEffect.setCharacterSize(14);
    m_selectedCost.setCharacterSize(14);
    m_buttonText.setCharacterSize(16);
}

void SkillTreeView::setTree(SkillTree& tree) {
    m_tree = &tree;
}

void SkillTreeView::setFont(sf::Font& font) {
    m_font = &font;
    m_titleText.setFont(font);
    m_pointsText.setFont(font);
    m_selectedName.setFont(font);
    m_selectedDesc.setFont(font);
    m_selectedEffect.setFont(font);
    m_selectedCost.setFont(font);
    m_buttonText.setFont(font);
}

void SkillTreeView::setPosition(const sf::Vector2f& pos) {
    m_position = pos;
    updateLayout();
}

void SkillTreeView::setSize(const sf::Vector2f& size) {
    m_size = size;
    updateLayout();
}

void SkillTreeView::updateLayout() {
    m_background.setPosition(m_position);
    m_background.setSize(m_size);

    m_detailPanel.setPosition({m_position.x + m_size.x - 250, m_position.y + 20});
    m_detailPanel.setSize({230, m_size.y - 40});

    m_titleText.setPosition({m_position.x + 20, m_position.y + 20});
    m_pointsText.setPosition({m_position.x + m_size.x - 200, m_position.y + 25});

    m_selectedName.setPosition({m_position.x + m_size.x - 240, m_position.y + 50});
    m_selectedDesc.setPosition({m_position.x + m_size.x - 240, m_position.y + 85});
    m_selectedEffect.setPosition({m_position.x + m_size.x - 240, m_position.y + 140});
    m_selectedCost.setPosition({m_position.x + m_size.x - 240, m_position.y + 200});
    m_buttonText.setPosition({m_position.x + m_size.x - 180, m_position.y + m_size.y - 60});
}

void SkillTreeView::show() {
    m_visible = true;
    resetView();
}

void SkillTreeView::hide() {
    m_visible = false;
    if (m_onClose) m_onClose();
}

void SkillTreeView::toggle() {
    if (m_visible) hide();
    else show();
}

void SkillTreeView::setZoom(float zoom) {
    m_zoom = std::max(0.25f, std::min(2.f, zoom));
}

void SkillTreeView::setViewOffset(const sf::Vector2f& offset) {
    m_viewOffset = offset;
}

void SkillTreeView::centerOnNode(const std::string& skillId) {
    if (!m_tree) return;
    auto* skill = m_tree->getSkill(skillId);
    if (skill) {
        m_viewOffset = -skill->getPosition();
    }
}

void SkillTreeView::resetView() {
    m_zoom = 1.f;
    m_viewOffset = {0, 0};
}

sf::Vector2f SkillTreeView::worldToScreen(const sf::Vector2f& world) const {
    return (world + m_viewOffset) * m_zoom + sf::Vector2f(m_position.x + 20, m_position.y + 60);
}

sf::Vector2f SkillTreeView::screenToWorld(const sf::Vector2f& screen) const {
    float safeZoom = (m_zoom > 1e-4f) ? m_zoom : 1.f;
    return (screen - sf::Vector2f(m_position.x + 20, m_position.y + 60)) / safeZoom - m_viewOffset;
}

sf::Color SkillTreeView::getNodeColor(const Skill& skill) const {
    if (skill.getCurrentLevel() >= skill.getMaxLevel()) {
        return sf::Color(255, 215, 0); // Or - max level
    } else if (skill.getCurrentLevel() > 0) {
        return sf::Color(0, 200, 0); // Vert - débloqué
    } else if (m_tree && m_tree->canLearn(skill.getId())) {
        return sf::Color(0, 150, 255); // Bleu - disponible
    }
    return sf::Color(80, 80, 80); // Gris - verrouillé
}

std::string SkillTreeView::getNodeStatus(const Skill& skill) const {
    if (skill.getCurrentLevel() >= skill.getMaxLevel()) return "MAX";
    if (skill.getCurrentLevel() > 0) return "Lvl " + std::to_string(skill.getCurrentLevel());
    if (m_tree && m_tree->canLearn(skill.getId())) return "Available";
    return "Locked";
}

void SkillTreeView::drawConnection(sf::RenderWindow& window, const sf::Vector2f& from, const sf::Vector2f& to) {
    sf::Vertex line[] = {
        sf::Vertex{worldToScreen(from), sf::Color(100, 100, 150, 150)},
        sf::Vertex{worldToScreen(to),   sf::Color(100, 100, 150, 150)}
    };
    window.draw(line, 2, sf::PrimitiveType::Lines);
}

void SkillTreeView::drawNode(sf::RenderWindow& window, const Skill& skill) {
    sf::Vector2f screenPos = worldToScreen(skill.getPosition());
    float radius = 30.f;

    sf::CircleShape circle(radius);
    circle.setOrigin({radius, radius});
    circle.setPosition(screenPos);
    circle.setFillColor(getNodeColor(skill));
    circle.setOutlineThickness(2);
    circle.setOutlineColor(sf::Color::White);
    window.draw(circle);

    sf::Text statusText(getDummyFont(), getNodeStatus(skill), 12);
    if (m_font) statusText.setFont(*m_font);
    statusText.setFillColor(sf::Color::White);
    sf::FloatRect bounds = statusText.getLocalBounds();
    statusText.setOrigin({bounds.size.x / 2.f, bounds.size.y / 2.f});
    statusText.setPosition(screenPos);
    window.draw(statusText);

    if (m_hoveredId == skill.getId()) {
        sf::Text nameText(getDummyFont(), skill.getName(), 14);
        if (m_font) nameText.setFont(*m_font);
        nameText.setFillColor(sf::Color::Yellow);
        nameText.setOrigin({nameText.getLocalBounds().size.x / 2.f, 0});
        nameText.setPosition({screenPos.x, screenPos.y - radius - 5});
        window.draw(nameText);
    }
}

void SkillTreeView::handleEvent(const sf::Event& event, const sf::Vector2f& mousePos) {
    if (!m_visible || !m_tree) return;

    if (const auto* mouse = event.getIf<sf::Event::MouseButtonPressed>()) {
        if (mouse->button == sf::Mouse::Button::Left) {
            if (!m_selectedId.empty()) {
                sf::FloatRect b = m_buttonText.getGlobalBounds();
                b.position -= {8.f, 8.f}; b.size += {16.f, 16.f};
                if (b.contains(mousePos) && learnOrUpgradeSelected()) return;
            }
            for (const auto& [id, skill] : m_tree->getAllSkills()) {
                sf::Vector2f screenPos = worldToScreen(skill.getPosition());
                if (std::hypot(mousePos.x - screenPos.x, mousePos.y - screenPos.y) <= 30.f) {
                    m_selectedId = id;

                    m_selectedName.setString(skill.getName());
                    m_selectedDesc.setString(skill.getDescription());

                    std::string effectText = "Effects:";
                    for (const auto& e : skill.getEffects()) {
                        effectText += "\n  " + e.getTarget() + ": +" + std::to_string(e.getValue());
                        if (e.getType() == SkillEffectType::PercentBonus) effectText += "%";
                    }
                    m_selectedEffect.setString(effectText);

                    std::string costText = "Cost: " + std::to_string(skill.getCost().getSkillPoints()) + " SP";
                    if (skill.getCost().getGold() > 0) costText += " + " + std::to_string(skill.getCost().getGold()) + " Gold";
                    if (skill.getCost().getLevel() > 0) costText += " (Lvl " + std::to_string(skill.getCost().getLevel()) + " required)";
                    m_selectedCost.setString(costText);
                    break;
                }
            }
        }
    }

    if (event.getIf<sf::Event::MouseMoved>()) {
        m_hoveredId.clear();
        for (const auto& [id, skill] : m_tree->getAllSkills()) {
            sf::Vector2f screenPos = worldToScreen(skill.getPosition());
            if (std::hypot(mousePos.x - screenPos.x, mousePos.y - screenPos.y) <= 30.f) {
                m_hoveredId = id;
                break;
            }
        }
    }

    if (const auto* scroll = event.getIf<sf::Event::MouseWheelScrolled>()) {
        setZoom(m_zoom + scroll->delta * 0.1f);
    }
}

bool SkillTreeView::learnOrUpgradeSelected() {
    if (!m_tree || m_selectedId.empty() || m_buttonCooldown > 0.f) return false;
    bool learned = m_tree->getSkillLevel(m_selectedId) == 0;
    bool ok = learned ? m_tree->learnSkill(m_selectedId) : m_tree->upgradeSkill(m_selectedId);
    if (!ok) return false;
    m_buttonCooldown = 0.15f;
    if (learned) { if (m_onLearn) m_onLearn(m_selectedId); }
    else if (m_onUpgrade) m_onUpgrade(m_selectedId);
    return true;
}

void SkillTreeView::update(float dt) {
    if (!m_visible || !m_tree) return;

    if (m_buttonCooldown > 0.f) {
        m_buttonCooldown -= dt;
    }

    if (m_tree) {
        m_pointsText.setString("Points: " + std::to_string(m_tree->getAvailablePoints()));
    }
}

void SkillTreeView::render(sf::RenderWindow& window) {
    if (!m_visible || !m_tree) return;

    window.draw(m_background);

    // Dessiner les connexions
    for (const auto& [id, skill] : m_tree->getAllSkills()) {
        for (const auto& childId : skill.getChildren()) {
            auto* child = m_tree->getSkill(childId);
            if (child) {
                drawConnection(window, skill.getPosition(), child->getPosition());
            }
        }
    }

    // Dessiner les nœuds
    for (const auto& [id, skill] : m_tree->getAllSkills()) {
        drawNode(window, skill);
    }

    // Panel de détails
    if (!m_selectedId.empty()) {
        window.draw(m_detailPanel);
        window.draw(m_selectedName);
        window.draw(m_selectedDesc);
        window.draw(m_selectedEffect);
        window.draw(m_selectedCost);

        auto* skill = m_tree->getSkill(m_selectedId);
        if (skill && m_buttonCooldown <= 0.f) {
            if (skill->getCurrentLevel() == 0 && m_tree->canLearn(m_selectedId)) {
                m_buttonText.setString("LEARN (" + std::to_string(skill->getCost().getSkillPoints()) + " SP)");
                m_buttonText.setFillColor(sf::Color(100, 255, 100));
            } else if (skill->getCurrentLevel() < skill->getMaxLevel() && m_tree->canUpgrade(m_selectedId)) {
                m_buttonText.setString("UPGRADE (" + std::to_string(skill->getCost().getSkillPoints()) + " SP)");
                m_buttonText.setFillColor(sf::Color(255, 215, 0));
            } else {
                m_buttonText.setString("LOCKED");
                m_buttonText.setFillColor(sf::Color(150, 150, 150));
            }
            window.draw(m_buttonText);
        }
    }

    window.draw(m_titleText);
    window.draw(m_pointsText);
}

} // namespace win