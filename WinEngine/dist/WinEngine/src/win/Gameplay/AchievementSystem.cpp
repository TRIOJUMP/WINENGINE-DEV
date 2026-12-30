// win/Gameplay/AchievementSystem.cpp
#include "win/Gameplay/AchievementSystem.hpp"
#include "win/Gameplay/InventorySystem.hpp"
#include "win/Audio/AudioManager.hpp"
#include "win/Utils/EventBus.hpp"
#include "win/Gameplay/QuestSystem.hpp"
#include <iostream>
#include <filesystem>
#include <chrono>
#include <random>
#include <cmath>
#include <algorithm>

namespace win {
namespace Achievement {

// =========================================================
// Dummy resources
// =========================================================
static sf::Texture& getDummyTexture() {
    static sf::Texture texture;
    static bool init = false;
    if (!init) {
        (void)texture.resize({1, 1});
        init = true;
    }
    return texture;
}

static sf::Font& getDummyFont() {
    static sf::Font font;
    static bool init = false;
    if (!init) init = true;
    return font;
}

static std::string getRarityNameStatic(AchievementRarity rarity) {
    switch (rarity) {
        case AchievementRarity::Common: return "Commun";
        case AchievementRarity::Uncommon: return "Peu Commun";
        case AchievementRarity::Rare: return "Rare";
        case AchievementRarity::Epic: return "Épique";
        case AchievementRarity::Legendary: return "Légendaire";
        case AchievementRarity::Mythic: return "Mythique";
        default: return "";
    }
}

static sf::Color getRarityColorStatic(AchievementRarity rarity) {
    switch (rarity) {
        case AchievementRarity::Common: return sf::Color(128,128,128);
        case AchievementRarity::Uncommon: return sf::Color(30,255,30);
        case AchievementRarity::Rare: return sf::Color(0,112,255);
        case AchievementRarity::Epic: return sf::Color(163,53,238);
        case AchievementRarity::Legendary: return sf::Color(255,128,0);
        case AchievementRarity::Mythic: return sf::Color(230,204,128);
        default: return sf::Color::White;
    }
}

// =========================================================
// AchievementReward
// =========================================================
void AchievementReward::give() const {
    if (customReward && type == RewardType::Custom) {
        customReward();
        return;
    }
    std::cout << "[Achievement] Reward given: " << static_cast<int>(type)
              << " target=" << target << " amount=" << amount << std::endl;
}

nlohmann::json AchievementReward::toJson() const {
    nlohmann::json j;
    j["type"] = static_cast<int>(type);
    j["target"] = target;
    j["amount"] = amount;
    j["minAmount"] = minAmount;
    j["maxAmount"] = maxAmount;
    j["random"] = random;
    j["chance"] = chance;
    j["isChoice"] = isChoice;
    if (isChoice && !choices.empty()) {
        for (const auto& c : choices) j["choices"].push_back(c.toJson());
    }
    return j;
}

AchievementReward AchievementReward::fromJson(const nlohmann::json& j) {
    AchievementReward r;
    r.type = static_cast<RewardType>(j.value("type",0));
    r.target = j.value("target","");
    r.amount = j.value("amount",1);
    r.minAmount = j.value("minAmount",1);
    r.maxAmount = j.value("maxAmount",1);
    r.random = j.value("random",false);
    r.chance = j.value("chance",1.f);
    r.isChoice = j.value("isChoice",false);
    if (r.isChoice && j.contains("choices")) {
        for (const auto& c : j["choices"]) r.choices.push_back(fromJson(c));
    }
    return r;
}

// =========================================================
// AchievementCondition
// =========================================================
bool AchievementCondition::check(bool rollRandom) const {
    bool result = false;
    if (!subConditions.empty()) {
        size_t ok = 0;
        for (const auto& s : subConditions) if (s.check(rollRandom)) ++ok;
        switch (logic) {
            case Logic::And: result = ok == subConditions.size(); break;
            case Logic::Or:  result = ok > 0; break;
            case Logic::Xor: result = ok == 1; break;
            case Logic::Not: result = ok == 0; break;
        }
        return inverted ? !result : result;
    }
    if (customCheck && type == AchievementType::Custom) return inverted ? !customCheck() : customCheck();

    switch (type) {
        case AchievementType::KillCount: case AchievementType::Level: case AchievementType::Quest:
        case AchievementType::Crafting: case AchievementType::Distance: case AchievementType::Collectibles:
        case AchievementType::Combo: case AchievementType::CriticalHit: case AchievementType::OneShot:
        case AchievementType::PerfectBattle: case AchievementType::Score:
            if (comparison == ">=") result = (current >= required);
            else if (comparison == ">") result = (current > required);
            else if (comparison == "<=") result = (current <= required);
            else if (comparison == "<") result = (current < required);
            else result = (current == required);
            break;
        case AchievementType::Random: {
            static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
            std::uniform_int_distribution<int> dist(0,99);
            result = rollRandom && dist(rng) < required;
            break;
        }
        default:
            result = (current >= required);
    }
    return inverted ? !result : result;
}

float AchievementCondition::getProgress() const {
    if (!subConditions.empty()) {
        float sum = 0.f, best = 0.f;
        for (const auto& s : subConditions) { float p = s.getProgress(); sum += p; best = std::max(best, p); }
        if (logic == Logic::Or) return best;
        if (logic == Logic::And) return sum / subConditions.size();
        return check() ? 1.f : 0.f;
    }
    if (required <= 0) return 1.f;
    return std::max(0.f, std::min(1.f, (float)current / required));
}

nlohmann::json AchievementCondition::toJson() const {
    nlohmann::json j;
    j["type"] = static_cast<int>(type);
    j["target"] = target;
    j["required"] = required;
    j["current"] = current;
    j["comparison"] = comparison;
    j["inverted"] = inverted;
    if (!subConditions.empty()) {
        for (const auto& c : subConditions) j["subConditions"].push_back(c.toJson());
    }
    j["logic"] = static_cast<int>(logic);
    return j;
}

AchievementCondition AchievementCondition::fromJson(const nlohmann::json& j) {
    AchievementCondition c;
    c.type = static_cast<AchievementType>(j.value("type",0));
    c.target = j.value("target","");
    c.required = j.value("required",1);
    c.current = j.value("current",0);
    c.comparison = j.value("comparison",">=");
    c.inverted = j.value("inverted",false);
    if (j.contains("subConditions")) {
        for (const auto& sc : j["subConditions"]) c.subConditions.push_back(fromJson(sc));
    }
    c.logic = static_cast<AchievementCondition::Logic>(j.value("logic",0));
    return c;
}

void AchievementCondition::toIni(CSimpleIniA& ini, const std::string& prefix) const {
    ini.SetLongValue(prefix.c_str(), "type", (int)type);
    ini.SetValue(prefix.c_str(), "target", target.c_str());
    ini.SetLongValue(prefix.c_str(), "required", required);
    ini.SetLongValue(prefix.c_str(), "current", current);
    ini.SetValue(prefix.c_str(), "comparison", comparison.c_str());
    ini.SetBoolValue(prefix.c_str(), "inverted", inverted);
}

AchievementCondition AchievementCondition::fromIni(CSimpleIniA& ini, const std::string& prefix) {
    AchievementCondition c;
    c.type = static_cast<AchievementType>(ini.GetLongValue(prefix.c_str(), "type",0));
    c.target = ini.GetValue(prefix.c_str(), "target","");
    c.required = (int)ini.GetLongValue(prefix.c_str(), "required",1);
    c.current = (int)ini.GetLongValue(prefix.c_str(), "current",0);
    c.comparison = ini.GetValue(prefix.c_str(), "comparison",">=");
    c.inverted = ini.GetBoolValue(prefix.c_str(), "inverted",false);
    return c;
}

// =========================================================
// PlayerStatistics
// =========================================================
void PlayerStatistics::reset() {
    totalKills = 0; totalDeaths = 0; totalDamageDealt = 0; totalDamageTaken = 0;
    maxDamageHit = 0; criticalHits = 0; perfectBattles = 0; combosMax = 0;
    oneShotKills = 0; score = 0;
    killsByEnemy.clear(); damageByEnemy.clear();
    totalDistance = 0.f; locationsDiscovered = 0; secretsFound = 0; chestsOpened = 0;
    currentLevel = 1; totalXP = 0; questsCompleted = 0; questsFailed = 0;
    itemsCrafted = 0; itemsUsed = 0; uniqueItemsCollected = 0; totalItemsCollected = 0;
    goldEarned = 0; goldSpent = 0; friendsAdded = 0; tradesCompleted = 0;
    multiplayerMatches = 0; playTimeHours = 0.f;
    customStats.clear();
}

void PlayerStatistics::save(nlohmann::json& j) const {
    j["totalKills"] = totalKills; j["totalDeaths"] = totalDeaths;
    j["totalDamageDealt"] = totalDamageDealt; j["totalDamageTaken"] = totalDamageTaken;
    j["maxDamageHit"] = maxDamageHit; j["criticalHits"] = criticalHits;
    j["perfectBattles"] = perfectBattles; j["combosMax"] = combosMax;
    j["oneShotKills"] = oneShotKills; j["score"] = score;
    j["totalDistance"] = totalDistance; j["locationsDiscovered"] = locationsDiscovered;
    j["secretsFound"] = secretsFound; j["chestsOpened"] = chestsOpened;
    j["currentLevel"] = currentLevel; j["totalXP"] = totalXP;
    j["questsCompleted"] = questsCompleted; j["questsFailed"] = questsFailed;
    j["itemsCrafted"] = itemsCrafted; j["itemsUsed"] = itemsUsed;
    j["uniqueItemsCollected"] = uniqueItemsCollected; j["totalItemsCollected"] = totalItemsCollected;
    j["goldEarned"] = goldEarned; j["goldSpent"] = goldSpent;
    j["friendsAdded"] = friendsAdded; j["tradesCompleted"] = tradesCompleted;
    j["multiplayerMatches"] = multiplayerMatches; j["playTimeHours"] = playTimeHours;
    for (const auto& [k,v] : killsByEnemy) j["killsByEnemy"][k] = v;
    for (const auto& [k,v] : damageByEnemy) j["damageByEnemy"][k] = v;
    for (const auto& [k,v] : customStats) j["customStats"][k] = v;
}

void PlayerStatistics::load(const nlohmann::json& j) {
    totalKills = j.value("totalKills",0); totalDeaths = j.value("totalDeaths",0);
    totalDamageDealt = j.value("totalDamageDealt",0); totalDamageTaken = j.value("totalDamageTaken",0);
    maxDamageHit = j.value("maxDamageHit",0); criticalHits = j.value("criticalHits",0);
    perfectBattles = j.value("perfectBattles",0); combosMax = j.value("combosMax",0);
    oneShotKills = j.value("oneShotKills",0); score = j.value("score",0);
    totalDistance = j.value("totalDistance",0.f); locationsDiscovered = j.value("locationsDiscovered",0);
    secretsFound = j.value("secretsFound",0); chestsOpened = j.value("chestsOpened",0);
    currentLevel = j.value("currentLevel",1); totalXP = j.value("totalXP",0);
    questsCompleted = j.value("questsCompleted",0); questsFailed = j.value("questsFailed",0);
    itemsCrafted = j.value("itemsCrafted",0); itemsUsed = j.value("itemsUsed",0);
    uniqueItemsCollected = j.value("uniqueItemsCollected",0); totalItemsCollected = j.value("totalItemsCollected",0);
    goldEarned = j.value("goldEarned",0); goldSpent = j.value("goldSpent",0);
    friendsAdded = j.value("friendsAdded",0); tradesCompleted = j.value("tradesCompleted",0);
    multiplayerMatches = j.value("multiplayerMatches",0); playTimeHours = j.value("playTimeHours",0.f);
    killsByEnemy.clear(); damageByEnemy.clear(); customStats.clear();
    if (j.contains("damageByEnemy")) for (auto& [k,v] : j["damageByEnemy"].items()) damageByEnemy[k] = v.get<int>();
    if (j.contains("killsByEnemy")) {
        for (auto& [k,v] : j["killsByEnemy"].items()) killsByEnemy[k] = v.get<int>();
    }
    if (j.contains("customStats")) {
        for (auto& [k,v] : j["customStats"].items()) customStats[k] = v.get<int>();
    }
}

void PlayerStatistics::toIni(CSimpleIniA& ini, const std::string& section) const {
    ini.SetLongValue(section.c_str(), "totalKills", totalKills);
    ini.SetLongValue(section.c_str(), "totalDeaths", totalDeaths);
    ini.SetLongValue(section.c_str(), "totalDamageDealt", totalDamageDealt);
    ini.SetLongValue(section.c_str(), "totalDamageTaken", totalDamageTaken);
    ini.SetLongValue(section.c_str(), "maxDamageHit", maxDamageHit);
    ini.SetLongValue(section.c_str(), "criticalHits", criticalHits);
    ini.SetLongValue(section.c_str(), "perfectBattles", perfectBattles);
    ini.SetLongValue(section.c_str(), "combosMax", combosMax);
    ini.SetLongValue(section.c_str(), "oneShotKills", oneShotKills);
    ini.SetLongValue(section.c_str(), "score", score);
    ini.SetDoubleValue(section.c_str(), "totalDistance", totalDistance);
    ini.SetLongValue(section.c_str(), "locationsDiscovered", locationsDiscovered);
    ini.SetLongValue(section.c_str(), "secretsFound", secretsFound);
    ini.SetLongValue(section.c_str(), "chestsOpened", chestsOpened);
    ini.SetLongValue(section.c_str(), "currentLevel", currentLevel);
    ini.SetLongValue(section.c_str(), "totalXP", totalXP);
    ini.SetLongValue(section.c_str(), "questsCompleted", questsCompleted);
    ini.SetLongValue(section.c_str(), "questsFailed", questsFailed);
    ini.SetLongValue(section.c_str(), "itemsCrafted", itemsCrafted);
    ini.SetLongValue(section.c_str(), "itemsUsed", itemsUsed);
    ini.SetLongValue(section.c_str(), "uniqueItemsCollected", uniqueItemsCollected);
    ini.SetLongValue(section.c_str(), "totalItemsCollected", totalItemsCollected);
    ini.SetLongValue(section.c_str(), "goldEarned", goldEarned);
    ini.SetLongValue(section.c_str(), "goldSpent", goldSpent);
    ini.SetLongValue(section.c_str(), "friendsAdded", friendsAdded);
    ini.SetLongValue(section.c_str(), "tradesCompleted", tradesCompleted);
    ini.SetLongValue(section.c_str(), "multiplayerMatches", multiplayerMatches);
    ini.SetDoubleValue(section.c_str(), "playTimeHours", playTimeHours);
    for (const auto& [k,v] : killsByEnemy) {
        ini.SetLongValue((section + "_kills").c_str(), k.c_str(), v);
    }
    for (const auto& [k,v] : customStats) {
        ini.SetLongValue((section + "_custom").c_str(), k.c_str(), v);
    }
}

void PlayerStatistics::fromIni(CSimpleIniA& ini, const std::string& section) {
    totalKills = (int)ini.GetLongValue(section.c_str(), "totalKills",0);
    totalDeaths = (int)ini.GetLongValue(section.c_str(), "totalDeaths",0);
    totalDamageDealt = (int)ini.GetLongValue(section.c_str(), "totalDamageDealt",0);
    totalDamageTaken = (int)ini.GetLongValue(section.c_str(), "totalDamageTaken",0);
    maxDamageHit = (int)ini.GetLongValue(section.c_str(), "maxDamageHit",0);
    criticalHits = (int)ini.GetLongValue(section.c_str(), "criticalHits",0);
    perfectBattles = (int)ini.GetLongValue(section.c_str(), "perfectBattles",0);
    combosMax = (int)ini.GetLongValue(section.c_str(), "combosMax",0);
    oneShotKills = (int)ini.GetLongValue(section.c_str(), "oneShotKills",0);
    score = (int)ini.GetLongValue(section.c_str(), "score",0);
    totalDistance = (float)ini.GetDoubleValue(section.c_str(), "totalDistance",0.0);
    locationsDiscovered = (int)ini.GetLongValue(section.c_str(), "locationsDiscovered",0);
    secretsFound = (int)ini.GetLongValue(section.c_str(), "secretsFound",0);
    chestsOpened = (int)ini.GetLongValue(section.c_str(), "chestsOpened",0);
    currentLevel = (int)ini.GetLongValue(section.c_str(), "currentLevel",1);
    totalXP = (int)ini.GetLongValue(section.c_str(), "totalXP",0);
    questsCompleted = (int)ini.GetLongValue(section.c_str(), "questsCompleted",0);
    questsFailed = (int)ini.GetLongValue(section.c_str(), "questsFailed",0);
    itemsCrafted = (int)ini.GetLongValue(section.c_str(), "itemsCrafted",0);
    itemsUsed = (int)ini.GetLongValue(section.c_str(), "itemsUsed",0);
    uniqueItemsCollected = (int)ini.GetLongValue(section.c_str(), "uniqueItemsCollected",0);
    totalItemsCollected = (int)ini.GetLongValue(section.c_str(), "totalItemsCollected",0);
    goldEarned = (int)ini.GetLongValue(section.c_str(), "goldEarned",0);
    goldSpent = (int)ini.GetLongValue(section.c_str(), "goldSpent",0);
    friendsAdded = (int)ini.GetLongValue(section.c_str(), "friendsAdded",0);
    tradesCompleted = (int)ini.GetLongValue(section.c_str(), "tradesCompleted",0);
    multiplayerMatches = (int)ini.GetLongValue(section.c_str(), "multiplayerMatches",0);
    playTimeHours = (float)ini.GetDoubleValue(section.c_str(), "playTimeHours",0.0);

    killsByEnemy.clear(); customStats.clear();
    CSimpleIniA::TNamesDepend keys;
    ini.GetAllKeys((section + "_kills").c_str(), keys);
    for (const auto& key : keys) {
        killsByEnemy[key.pItem] = (int)ini.GetLongValue((section+"_kills").c_str(), key.pItem,0);
    }
    ini.GetAllKeys((section + "_custom").c_str(), keys);
    for (const auto& key : keys) {
        customStats[key.pItem] = (int)ini.GetLongValue((section+"_custom").c_str(), key.pItem,0);
    }
}

// =========================================================
// Achievement
// =========================================================
Achievement::Achievement(const std::string& id, const std::string& name) : m_id(id), m_name(name) {}

bool Achievement::isAvailable() const {
    if (m_state != AchievementState::Locked && m_state != AchievementState::Hidden) return false;
    auto now = std::chrono::system_clock::now();
    if (m_availableAfter != std::chrono::system_clock::time_point{} && now < m_availableAfter) return false;
    if (m_expiresAt != std::chrono::system_clock::time_point{} && now > m_expiresAt) return false;
    return true;
}

Achievement& Achievement::addCondition(const AchievementCondition& cond) { m_conditions.push_back(cond); return *this; }
Achievement& Achievement::addConditions(const std::vector<AchievementCondition>& conds) { for (auto& c : conds) m_conditions.push_back(c); return *this; }
Achievement& Achievement::addReward(const AchievementReward& r) { m_rewards.push_back(r); return *this; }
Achievement& Achievement::addBonusReward(const AchievementReward& r) { m_bonusRewards.push_back(r); return *this; }

Achievement& Achievement::addKillCondition(const std::string& enemyType, int count) {
    AchievementCondition cond;
    cond.type = AchievementType::KillCount;
    cond.target = enemyType;
    cond.required = count;
    return addCondition(cond);
}

Achievement& Achievement::addLevelCondition(int level) {
    AchievementCondition cond;
    cond.type = AchievementType::Level;
    cond.required = level;
    return addCondition(cond);
}

Achievement& Achievement::addQuestCondition(int count) {
    AchievementCondition cond;
    cond.type = AchievementType::Quest;
    cond.required = count;
    return addCondition(cond);
}

Achievement& Achievement::addCraftCondition(int count) {
    AchievementCondition cond;
    cond.type = AchievementType::Crafting;
    cond.required = count;
    return addCondition(cond);
}

Achievement& Achievement::addDistanceCondition(float meters) {
    AchievementCondition cond;
    cond.type = AchievementType::Distance;
    cond.required = (int)meters;
    return addCondition(cond);
}

Achievement& Achievement::addCollectCondition(const std::string& itemId, int count) {
    AchievementCondition cond;
    cond.type = AchievementType::Collectibles;
    cond.target = itemId;
    cond.required = count;
    return addCondition(cond);
}

Achievement& Achievement::addComboCondition(int combo) {
    AchievementCondition cond;
    cond.type = AchievementType::Combo;
    cond.required = combo;
    return addCondition(cond);
}

Achievement& Achievement::addScoreCondition(int score) {
    AchievementCondition cond;
    cond.type = AchievementType::Score;
    cond.required = score;
    return addCondition(cond);
}

Achievement& Achievement::addCustomCondition(std::function<bool()> check) {
    AchievementCondition cond;
    cond.type = AchievementType::Custom;
    cond.customCheck = check;
    return addCondition(cond);
}

Achievement& Achievement::addXPReward(int amount) {
    AchievementReward r;
    r.type = AchievementReward::RewardType::Experience;
    r.amount = amount;
    return addReward(r);
}

Achievement& Achievement::addGoldReward(int amount) {
    AchievementReward r;
    r.type = AchievementReward::RewardType::Gold;
    r.amount = amount;
    return addReward(r);
}

Achievement& Achievement::addItemReward(const std::string& itemId, int count) {
    AchievementReward r;
    r.type = AchievementReward::RewardType::Item;
    r.target = itemId;
    r.amount = count;
    return addReward(r);
}

Achievement& Achievement::addSkillReward(const std::string& skillId) {
    AchievementReward r;
    r.type = AchievementReward::RewardType::Skill;
    r.target = skillId;
    return addReward(r);
}

Achievement& Achievement::addTitleReward(const std::string& title) {
    AchievementReward r;
    r.type = AchievementReward::RewardType::Title;
    r.target = title;
    return addReward(r);
}

Achievement& Achievement::addCustomReward(std::function<void()> callback) {
    AchievementReward r;
    r.type = AchievementReward::RewardType::Custom;
    r.customReward = callback;
    return addReward(r);
}

void Achievement::grant(const AchievementReward& r, int amount) {
    if (m_manager) m_manager->grantReward(*this, r, amount);
    else r.give();
}

void Achievement::giveRewards() {
    static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
    std::uniform_real_distribution<float> dist(0.f,1.f);
    for (const auto& r : m_rewards) {
        if (r.chance < 1.f && dist(rng) > r.chance) continue;
        if (r.isChoice) { for (const auto& c : r.choices) m_pendingChoices.push_back(c); continue; }
        int amount = r.amount;
        if (r.random) {
            std::uniform_int_distribution<int> d(std::min(r.minAmount, r.maxAmount), std::max(r.minAmount, r.maxAmount));
            amount = d(rng);
        }
        grant(r, amount);
    }
}

void Achievement::giveBonusRewards() {
    static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
    std::uniform_real_distribution<float> dist(0.f,1.f);
    for (const auto& r : m_bonusRewards) {
        if (r.chance < 1.f && dist(rng) > r.chance) continue;
        int amount = r.amount;
        if (r.random) {
            std::uniform_int_distribution<int> d(std::min(r.minAmount, r.maxAmount), std::max(r.minAmount, r.maxAmount));
            amount = d(rng);
        }
        grant(r, amount);
    }
}

void Achievement::updateProgress(int amount, const std::string& target) {
    if (m_state != AchievementState::Locked && m_state != AchievementState::Hidden) return;
    bool updated = false;
    for (auto& cond : m_conditions) {
        if (target.empty() || cond.target == target || cond.target.empty()) {
            if (cond.type == AchievementType::Combo ||
                cond.type == AchievementType::Level) {
                if (amount > cond.current) cond.current = amount;
                updated = true;
            } else if (cond.type == AchievementType::Incremental ||
                       cond.type == AchievementType::KillCount ||
                       cond.type == AchievementType::Quest ||
                       cond.type == AchievementType::Crafting ||
                       cond.type == AchievementType::Collectibles ||
                       cond.type == AchievementType::Score ||
                       cond.type == AchievementType::Distance ||
                       cond.type == AchievementType::DamageTaken ||
                       cond.type == AchievementType::CriticalHit ||
                       cond.type == AchievementType::PerfectBattle ||
                       cond.type == AchievementType::OneShot ||
                       cond.type == AchievementType::Locations ||
                       cond.type == AchievementType::Discovery ||
                       cond.type == AchievementType::Custom) {
                cond.current += amount;
                updated = true;
            }
        }
    }
    if (updated) {
        checkCompletion();
        if (m_onProgress) m_onProgress(*this);
    }
}

void Achievement::updateProgressByType(AchievementType type, const std::string& target, int amount) {
    if (m_state != AchievementState::Locked && m_state != AchievementState::Hidden) return;
    bool updated = false;
    for (auto& cond : m_conditions) {
        if (cond.type == type && (target.empty() || cond.target == target)) {
            cond.current += amount;
            updated = true;
        }
    }
    if (updated) {
        checkCompletion();
        if (m_onProgress) m_onProgress(*this);
    }
}

void Achievement::setProgress(float progress) {
    if (m_conditions.empty()) return;
    m_conditions[0].current = (int)(progress * m_conditions[0].required);
    checkCompletion();
}

bool Achievement::hasConditionOfType(AchievementType type) const {
    for (const auto& c : m_conditions) if (c.type == type) return true;
    return false;
}

static bool applyToCondition(AchievementCondition& c, AchievementType evType, AchievementType achType,
                             const std::string& target, int amount, bool absolute) {
    bool updated = false;
    for (auto& s : c.subConditions) updated |= applyToCondition(s, evType, achType, target, amount, absolute);
    bool typeMatch = c.type == evType || (c.type == AchievementType::Incremental && achType == evType && evType != AchievementType::Incremental);
    if (!typeMatch) return updated;
    if (!c.target.empty() && c.target != target) return updated;
    if (absolute) c.current = std::max(c.current, amount); else c.current += amount;
    return true;
}

bool Achievement::applyEvent(AchievementType type, const std::string& target, int amount, bool absolute) {
    if (m_state != AchievementState::Locked && m_state != AchievementState::Hidden) return false;
    bool updated = false;
    for (auto& c : m_conditions) updated |= applyToCondition(c, type, m_type, target, amount, absolute);
    if (updated) {
        checkCompletion();
        if (m_onProgress) m_onProgress(*this);
    }
    return updated;
}

void Achievement::checkCompletion(bool rollRandom) {
    if (m_state != AchievementState::Locked && m_state != AchievementState::Hidden) return;
    if (m_conditions.empty()) return;
    bool all = true;
    float total = 0.f;
    for (auto& c : m_conditions) { if (!c.check(rollRandom)) all = false; total += c.getProgress(); }
    m_progress = total / m_conditions.size();
    if (all) unlock();
}

void Achievement::unlock() {
    if (m_state != AchievementState::Locked && m_state != AchievementState::Hidden) return;
    m_state = AchievementState::Unlocked;
    m_progress = 1.f;
    m_unlockTime = std::chrono::system_clock::now();
    if (m_onUnlock) m_onUnlock(*this);
    giveRewards();
    if (m_manager) m_manager->notifyAchievement(this);
}

void Achievement::restoreState(const nlohmann::json& j) {
    AchievementState state = m_state;
    float progress = m_progress;
    auto unlockTime = m_unlockTime;
    auto claimTime = m_claimTime;
    auto conditions = m_conditions;
    std::vector<AchievementReward> pendingChoices;
    try {
        state = (AchievementState)j.value("state", (int)state);
        progress = j.value("progress", 0.f);
        unlockTime = std::chrono::system_clock::time_point(std::chrono::seconds(j.value("unlockTime", 0LL)));
        claimTime = std::chrono::system_clock::time_point(std::chrono::seconds(j.value("claimTime", 0LL)));
        if (j.contains("conditions") && j["conditions"].is_array()) {
            // recursif : les sous-conditions (And/Or...) gardent aussi leur progression
            std::function<void(AchievementCondition&, const nlohmann::json&)> restore =
                [&](AchievementCondition& c, const nlohmann::json& saved) {
                    c.current = saved.value("current", 0);
                    if (saved.contains("subConditions") && saved["subConditions"].is_array())
                        for (size_t k = 0; k < std::min(c.subConditions.size(), saved["subConditions"].size()); ++k)
                            restore(c.subConditions[k], saved["subConditions"][k]);
                };
            size_t n = std::min(conditions.size(), j["conditions"].size());
            for (size_t i = 0; i < n; ++i) restore(conditions[i], j["conditions"][i]);
        }
        if (j.contains("pendingChoices") && j["pendingChoices"].is_array()) {
            for (const auto& saved : j["pendingChoices"]) {
                // on reprend la recompense declaree dans le code, pour garder son eventuel callback
                const AchievementReward* declared = nullptr;
                for (const auto& r : m_rewards)
                    for (const auto& c : r.choices)
                        if (!declared && c.toJson() == saved) declared = &c;
                pendingChoices.push_back(declared ? *declared : AchievementReward::fromJson(saved));
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Failed to restore achievement state: " << e.what() << std::endl;
        return;
    }

    m_state = state;
    m_progress = progress;
    m_unlockTime = unlockTime;
    m_claimTime = claimTime;
    m_conditions = std::move(conditions);
    m_pendingChoices = std::move(pendingChoices);
}

void Achievement::restoreStateFromIni(CSimpleIniA& ini, const std::string& section) {
    m_state = (AchievementState)ini.GetLongValue(section.c_str(), "state", (long)m_state);
    m_progress = (float)ini.GetDoubleValue(section.c_str(), "progress", 0.0);
    m_unlockTime = std::chrono::system_clock::time_point(std::chrono::seconds(ini.GetLongValue(section.c_str(), "unlockTime", 0)));
    for (size_t i = 0; i < m_conditions.size(); ++i)
        m_conditions[i].current = (int)ini.GetLongValue((section + "_cond_" + std::to_string(i)).c_str(), "current", 0);
}

void Achievement::claim() {
    if (m_state != AchievementState::Unlocked) return;
    m_state = AchievementState::Claimed;
    m_claimTime = std::chrono::system_clock::now();
    giveBonusRewards();
    if (m_onClaim) m_onClaim(*this);
}

void Achievement::reset() {
    m_state = AchievementState::Locked;
    for (auto& c : m_conditions) c.current = 0;
    m_pendingChoices.clear();
    m_progress = 0.f;
}

void Achievement::hide() { if (m_state == AchievementState::Locked) m_state = AchievementState::Hidden; }
void Achievement::reveal() { if (m_state == AchievementState::Hidden) m_state = AchievementState::Locked; }

nlohmann::json Achievement::toJson() const {
    nlohmann::json j;
    j["id"] = m_id; j["name"] = m_name; j["description"] = m_description;
    j["flavorText"] = m_flavorText; j["type"] = (int)m_type; j["rarity"] = (int)m_rarity;
    j["state"] = (int)m_state; j["progress"] = m_progress; j["iconId"] = m_iconId;
    j["unlockTime"] = std::chrono::duration_cast<std::chrono::seconds>(m_unlockTime.time_since_epoch()).count();
    j["claimTime"] = std::chrono::duration_cast<std::chrono::seconds>(m_claimTime.time_since_epoch()).count();
    for (auto& c : m_conditions) j["conditions"].push_back(c.toJson());
    for (auto& r : m_rewards) j["rewards"].push_back(r.toJson());
    for (auto& r : m_pendingChoices) j["pendingChoices"].push_back(r.toJson());   // choix pas encore faits
    return j;
}

bool Achievement::loadFromJson(const nlohmann::json& j) {
    std::string id;
    std::string name;
    std::string description;
    std::string flavorText;
    AchievementType type = AchievementType::Incremental;
    AchievementRarity rarity = AchievementRarity::Common;
    AchievementState state = AchievementState::Locked;
    float progress = 0.f;
    std::string iconId;
    std::vector<AchievementCondition> conditions;
    std::vector<AchievementReward> rewards;
    try {
        id = j.value("id", "");
        name = j.value("name", "");
        description = j.value("description", "");
        flavorText = j.value("flavorText", "");
        type = (AchievementType)j.value("type", 0);
        rarity = (AchievementRarity)j.value("rarity", 0);
        state = (AchievementState)j.value("state", 0);
        progress = j.value("progress", 0.f);
        iconId = j.value("iconId", "");
        if (j.contains("conditions"))
            for (const auto& c : j["conditions"]) conditions.push_back(AchievementCondition::fromJson(c));
        if (j.contains("rewards"))
            for (const auto& r : j["rewards"]) rewards.push_back(AchievementReward::fromJson(r));
    } catch (const std::exception& e) {
        std::cerr << "Failed to load achievement: " << e.what() << std::endl;
        return false;
    }
    m_id = std::move(id);
    m_name = std::move(name);
    m_description = std::move(description);
    m_flavorText = std::move(flavorText);
    m_type = type;
    m_rarity = rarity;
    m_state = state;
    m_progress = progress;
    m_iconId = std::move(iconId);
    m_conditions = std::move(conditions);
    m_rewards = std::move(rewards);
    return true;
}

bool Achievement::saveToFile(const std::string& p) const { std::ofstream f(p); if(!f) return false; f << toJson().dump(4); return true; }
bool Achievement::loadFromFile(const std::string& p) { std::ifstream f(p); if(!f) return false; const auto j = nlohmann::json::parse(f, nullptr, false); return !j.is_discarded() && loadFromJson(j); }

void Achievement::toIni(CSimpleIniA& ini, const std::string& section) const {
    ini.SetValue(section.c_str(), "id", m_id.c_str()); ini.SetValue(section.c_str(), "name", m_name.c_str());
    ini.SetValue(section.c_str(), "description", m_description.c_str());
    ini.SetLongValue(section.c_str(), "type", (int)m_type); ini.SetLongValue(section.c_str(), "rarity", (int)m_rarity);
    ini.SetValue(section.c_str(), "iconId", m_iconId.c_str());
    ini.SetLongValue(section.c_str(), "state", (int)m_state);
    ini.SetDoubleValue(section.c_str(), "progress", m_progress);
    ini.SetLongValue(section.c_str(), "unlockTime", (long)std::chrono::duration_cast<std::chrono::seconds>(m_unlockTime.time_since_epoch()).count());
    for (size_t i=0; i<m_conditions.size(); ++i) m_conditions[i].toIni(ini, section+"_cond_"+std::to_string(i));
}

bool Achievement::loadFromIni(CSimpleIniA& ini, const std::string& section) {
    try {
        m_id = ini.GetValue(section.c_str(), "id",""); m_name = ini.GetValue(section.c_str(), "name","");
        m_description = ini.GetValue(section.c_str(), "description","");
        m_type = (AchievementType)ini.GetLongValue(section.c_str(), "type",0);
        m_rarity = (AchievementRarity)ini.GetLongValue(section.c_str(), "rarity",0);
        m_iconId = ini.GetValue(section.c_str(), "iconId","");
        m_conditions.clear();
        int idx=0;
        while(1) {
            std::string prefix = section+"_cond_"+std::to_string(idx);
            if(!ini.GetValue(prefix.c_str(), "type", nullptr)) break;
            m_conditions.push_back(AchievementCondition::fromIni(ini, prefix));
            idx++;
        }
        return true;
    } catch(...) { return false; }
}

Achievement Achievement::fromJson(const nlohmann::json& j) { Achievement a; a.loadFromJson(j); return a; }
Achievement Achievement::fromIni(CSimpleIniA& ini, const std::string& section) { Achievement a; a.loadFromIni(ini,section); return a; }

// =========================================================
// AchievementPresets (implémentations de base)
// =========================================================
Achievement AchievementPresets::createKillAchievement(const std::string& enemyType, int count) {
    Achievement a("kill_"+enemyType, "Chasseur de "+enemyType);
    a.setDescription("Tuez "+std::to_string(count)+" "+enemyType);
    a.setType(AchievementType::KillCount);
    a.setRarity(count>100 ? AchievementRarity::Rare : AchievementRarity::Common);
    AchievementCondition cond; cond.type = AchievementType::KillCount; cond.target = enemyType; cond.required = count;
    a.addCondition(cond);
    AchievementReward r; r.type = AchievementReward::RewardType::Experience; r.amount = count*10;
    a.addReward(r);
    return a;
}

Achievement AchievementPresets::createLevelAchievement(int level) {
    Achievement a("level_"+std::to_string(level), "Héros niveau "+std::to_string(level));
    a.setDescription("Atteignez le niveau "+std::to_string(level));
    a.setType(AchievementType::Level);
    a.setRarity(level>50 ? AchievementRarity::Epic : level>30 ? AchievementRarity::Rare : level>10 ? AchievementRarity::Uncommon : AchievementRarity::Common);
    AchievementCondition cond; cond.type = AchievementType::Level; cond.required = level;
    a.addCondition(cond);
    return a;
}

Achievement AchievementPresets::createQuestAchievement(int count) {
    Achievement a("quest_master_"+std::to_string(count), "Maître des quêtes");
    a.setDescription("Complétez "+std::to_string(count)+" quêtes");
    a.setType(AchievementType::Quest);
    a.setRarity(count>100 ? AchievementRarity::Legendary : count>50 ? AchievementRarity::Epic : count>20 ? AchievementRarity::Rare : AchievementRarity::Uncommon);
    AchievementCondition cond; cond.type = AchievementType::Quest; cond.required = count;
    a.addCondition(cond);
    return a;
}

Achievement AchievementPresets::createCraftAchievement(int count) {
    Achievement a("crafter_"+std::to_string(count), "Artisan accompli");
    a.setDescription("Fabriquez "+std::to_string(count)+" objets");
    a.setType(AchievementType::Crafting);
    AchievementCondition cond; cond.type = AchievementType::Crafting; cond.required = count;
    a.addCondition(cond);
    return a;
}

Achievement AchievementPresets::createExploreAchievement(float distance) {
    Achievement a("explorer", "Grand explorateur");
    a.setDescription("Parcourez "+std::to_string((int)distance)+" mètres");
    a.setType(AchievementType::Distance);
    AchievementCondition cond; cond.type = AchievementType::Distance; cond.required = (int)distance;
    a.addCondition(cond);
    return a;
}

Achievement AchievementPresets::createCollectAchievement(const std::string& itemId, int count) {
    Achievement a("collector_"+itemId, "Collectionneur de "+itemId);
    a.setDescription("Collectez "+std::to_string(count)+" "+itemId);
    a.setType(AchievementType::Collectibles);
    AchievementCondition cond; cond.type = AchievementType::Collectibles; cond.target = itemId; cond.required = count;
    a.addCondition(cond);
    return a;
}

Achievement AchievementPresets::createPerfectBattleAchievement() {
    Achievement a("perfect_battle", "Guerrier parfait");
    a.setDescription("Réalisez un combat sans subir de dégâts");
    a.setType(AchievementType::PerfectBattle);
    a.setRarity(AchievementRarity::Epic);
    AchievementCondition cond; cond.type = AchievementType::PerfectBattle; cond.required = 1;
    a.addCondition(cond);
    return a;
}

Achievement AchievementPresets::createComboAchievement(int combo) {
    Achievement a("combo_"+std::to_string(combo), "Maître des combos");
    a.setDescription("Atteignez un combo de "+std::to_string(combo));
    a.setType(AchievementType::Combo);
    a.setRarity(combo>100 ? AchievementRarity::Legendary : combo>50 ? AchievementRarity::Epic : AchievementRarity::Rare);
    AchievementCondition cond; cond.type = AchievementType::Combo; cond.required = combo;
    a.addCondition(cond);
    return a;
}

Achievement AchievementPresets::createSpeedrunAchievement(float seconds, const std::string& level) {
    Achievement a("speedrun_"+level, "Speedrunner");
    a.setDescription("Terminez "+level+" en moins de "+std::to_string((int)seconds)+" secondes");
    a.setType(AchievementType::TimeBased);
    a.setRarity(AchievementRarity::Legendary);
    AchievementCondition cond; cond.type = AchievementType::TimeBased; cond.target = level; cond.required = (int)seconds;
    a.addCondition(cond);
    return a;
}

Achievement AchievementPresets::createSecretAchievement(const std::string& name, const std::string& description) {
    Achievement a("secret_"+name, name);
    a.setDescription(description);
    a.setType(AchievementType::Discovery);
    a.setRarity(AchievementRarity::Legendary);
    a.hide();
    return a;
}

Achievement AchievementPresets::createSeasonalAchievement(const std::string& eventName, int seasonId) {
    Achievement a("seasonal_"+eventName, "Événement "+eventName);
    a.setDescription("Participez à l'événement "+eventName);
    a.setType(AchievementType::Seasonal);
    a.setRarity(AchievementRarity::Rare);
    a.setSeasonal(seasonId);
    return a;
}

Achievement AchievementPresets::createRngAchievement(float chance, const std::string& name) {
    Achievement a("lucky_"+name, "Tent chanceux");
    a.setDescription("Débloquez ce succès par chance pure ("+std::to_string((int)(chance*100))+"% de chance)");
    a.setType(AchievementType::Random);
    a.setRarity(AchievementRarity::Mythic);
    AchievementCondition cond; cond.type = AchievementType::Random; cond.required = (int)(chance*100);
    a.addCondition(cond);
    return a;
}

Achievement AchievementPresets::createScoreAchievement(int score) {
    Achievement a("high_score_"+std::to_string(score), "Score élevé");
    a.setDescription("Atteignez "+std::to_string(score)+" points");
    a.setType(AchievementType::Score);
    a.setRarity(score>10000 ? AchievementRarity::Legendary : score>5000 ? AchievementRarity::Epic : score>1000 ? AchievementRarity::Rare : AchievementRarity::Uncommon);
    AchievementCondition cond; cond.type = AchievementType::Score; cond.required = score;
    a.addCondition(cond);
    AchievementReward r; r.type = AchievementReward::RewardType::Gold; r.amount = score/10;
    a.addReward(r);
    return a;
}

// =========================================================
// AchievementManager
// =========================================================
AchievementManager::AchievementManager() : m_rng(std::chrono::steady_clock::now().time_since_epoch().count()) {}
AchievementManager::~AchievementManager() = default;

void AchievementManager::playSound(const std::string& soundId, float volume) {
    if (m_audio && !soundId.empty() && m_audio->isLoaded(soundId)) m_audio->playSFX(soundId, volume);
}

void AchievementManager::registerAchievement(std::unique_ptr<Achievement> ach) {
    if (!ach) return;
    ach->m_manager = this;
    std::string id = ach->getId();
    if (m_achievements.find(id) != m_achievements.end()) {
        unregisterAchievement(id);
    }
    Achievement* ptr = ach.get();
    ++m_generation;
    m_achievements[id] = std::move(ach);
    if (ptr->isHidden()) m_hiddenAchievements.push_back(ptr);
    syncFromStats(*ptr);
}
void AchievementManager::registerAchievement(const Achievement& a) { registerAchievement(std::make_unique<Achievement>(a)); }
void AchievementManager::unregisterAchievement(const std::string& id) {
    auto it = m_achievements.find(id);
    if (it != m_achievements.end()) {
        Achievement* ptr = it->second.get();
        m_unlockedAchievements.erase(std::remove(m_unlockedAchievements.begin(), m_unlockedAchievements.end(), ptr), m_unlockedAchievements.end());
        m_hiddenAchievements.erase(std::remove(m_hiddenAchievements.begin(), m_hiddenAchievements.end(), ptr), m_hiddenAchievements.end());
        m_recentUnlocks.erase(std::remove(m_recentUnlocks.begin(), m_recentUnlocks.end(), ptr), m_recentUnlocks.end());
        m_notifications.erase(std::remove_if(m_notifications.begin(), m_notifications.end(),
            [ptr](const Notification& n) { return n.achievement == ptr; }), m_notifications.end());
        m_achievements.erase(it);
        ++m_generation;
    }
}
Achievement* AchievementManager::getAchievement(const std::string& id) {
    auto it = m_achievements.find(id);
    return it != m_achievements.end() ? it->second.get() : nullptr;
}

const Achievement* AchievementManager::getAchievementConst(const std::string& id) const {
    auto it = m_achievements.find(id);
    return it != m_achievements.end() ? it->second.get() : nullptr;
}
bool AchievementManager::hasAchievement(const std::string& id) const { return m_achievements.find(id) != m_achievements.end(); }
void AchievementManager::clearAchievements() { ++m_generation; m_notifications.clear(); m_achievements.clear(); m_unlockedAchievements.clear(); m_hiddenAchievements.clear(); m_recentUnlocks.clear(); }

std::vector<Achievement*> AchievementManager::getAchievementsByRarity(AchievementRarity r) const {
    std::vector<Achievement*> res; for(auto& p : m_achievements) if(p.second->getRarity()==r) res.push_back(p.second.get()); return res;
}
std::vector<Achievement*> AchievementManager::getAchievementsByType(AchievementType t) const {
    std::vector<Achievement*> res; for(auto& p : m_achievements) if(p.second->getType()==t) res.push_back(p.second.get()); return res;
}
std::vector<Achievement*> AchievementManager::getAchievementsByState(AchievementState s) const {
    std::vector<Achievement*> res; for(auto& p : m_achievements) if(p.second->getState()==s) res.push_back(p.second.get()); return res;
}
std::vector<Achievement*> AchievementManager::getRecentUnlocks(int count) const {
    std::vector<Achievement*> res;
    int start = std::max(0, (int)m_recentUnlocks.size()-count);
    for(size_t i=start; i<m_recentUnlocks.size(); ++i) res.push_back(m_recentUnlocks[i]);
    return res;
}

void AchievementManager::onKill(const std::string& enemyType, int amount) {
    m_stats.totalKills += amount; m_stats.killsByEnemy[enemyType] += amount;
    dispatch(AchievementType::KillCount, enemyType, amount);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onDamageDealt(int amount, const std::string& targetType) {
    m_stats.totalDamageDealt += amount;
    if(amount > m_stats.maxDamageHit) m_stats.maxDamageHit = amount;
    if(!targetType.empty()) m_stats.damageByEnemy[targetType] += amount;
    dispatch(AchievementType::DamageDealt, targetType, amount);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onDamageTaken(int amount, const std::string& sourceType) {
    m_stats.totalDamageTaken += amount;
    dispatch(AchievementType::DamageTaken, sourceType, amount);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onCriticalHit(int damage) {
    m_stats.criticalHits++;
    if (damage > m_stats.maxDamageHit) m_stats.maxDamageHit = damage;
    dispatch(AchievementType::CriticalHit, "", 1);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onPerfectBattle() {
    m_stats.perfectBattles++; dispatch(AchievementType::PerfectBattle, "", 1);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onCombo(int comboCount) {
    if(comboCount > m_stats.combosMax) m_stats.combosMax = comboCount;
    dispatch(AchievementType::Combo, "", comboCount, true);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onOneShotKill(const std::string& enemyType) {
    m_stats.oneShotKills++; dispatch(AchievementType::OneShot, enemyType, 1);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onScore(int points) {
    m_stats.score += points;
    dispatch(AchievementType::Score, "", points);
    dispatch(AchievementType::Incremental, "score", points);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onDistanceTraveled(float meters) {
    if (meters <= 0.f) return;
    m_stats.totalDistance += meters;
    m_distFrac += meters;
    int whole = (int)m_distFrac;
    if (whole > 0) { m_distFrac -= whole; dispatch(AchievementType::Distance, "", whole); }
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onLocationDiscovered(const std::string& locationId) {
    m_stats.locationsDiscovered++;
    dispatch(AchievementType::Locations, locationId, 1);
    dispatch(AchievementType::Discovery, locationId, 1);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onSecretFound() {
    m_stats.secretsFound++; dispatch(AchievementType::Discovery, "", 1);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onLevelUp(int newLevel) {
    m_stats.currentLevel = newLevel; dispatch(AchievementType::Level, "", newLevel, true);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onQuestCompleted(const std::string& questId) {
    m_stats.questsCompleted++; dispatch(AchievementType::Quest, questId, 1);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onItemCrafted(const std::string& recipeId) {
    m_stats.itemsCrafted++; dispatch(AchievementType::Crafting, recipeId, 1);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onItemCollected(const std::string& itemId, int count) {
    m_stats.totalItemsCollected += count;
    if (m_inventory && m_inventory->getItemCount(itemId) == count) m_stats.uniqueItemsCollected++;
    dispatch(AchievementType::Collectibles, itemId, count);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onFriendAdded() {
    m_stats.friendsAdded++; dispatch(AchievementType::Multiplayer, "friend", 1);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onTradeCompleted() {
    m_stats.tradesCompleted++; dispatch(AchievementType::Trading, "", 1);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::onMultiplayerMatch() {
    m_stats.multiplayerMatches++; dispatch(AchievementType::Multiplayer, "", 1);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
void AchievementManager::updatePlayTime(float dt) {
    m_stats.playTimeHours += dt / 3600.f;
}

void AchievementManager::onCustomEvent(const std::string& eventName, int amount) {
    dispatch(AchievementType::Custom, eventName, amount);
}
void AchievementManager::incrementCustomStat(const std::string& statName, int amount) {
    m_stats.customStats[statName] += amount;
    dispatch(AchievementType::Incremental, statName, amount);
    if(m_onStatsUpdated) m_onStatsUpdated(m_stats);
}

void AchievementManager::notifyAchievement(Achievement* achievement) {
    if (!achievement) return;
    if (std::find(m_unlockedAchievements.begin(), m_unlockedAchievements.end(), achievement) != m_unlockedAchievements.end()) return;
    m_unlockedAchievements.push_back(achievement);
    m_recentUnlocks.push_back(achievement);
    if (m_recentUnlocks.size() > 10) m_recentUnlocks.erase(m_recentUnlocks.begin());
    if (m_showNotifications) {
        Notification notif;
        notif.achievement = achievement; notif.displayTime = 0.f; notif.duration = m_notificationDuration;
        m_notifications.push_back(notif);
    }
    playSound(achievement->getSoundUnlock(), 0.7f);
    if (m_onAchievementUnlocked) m_onAchievementUnlocked(*achievement);
}

bool AchievementManager::unlockAchievement(const std::string& id) {
    auto* a = getAchievement(id);
    if (!a || a->isUnlocked()) return false;
    a->unlock();
    return a->isUnlocked();
}

bool AchievementManager::claimAchievement(const std::string& id) {
    auto* a = getAchievement(id);
    if (!a || a->getState() != AchievementState::Unlocked) return false;
    a->claim();
    if (!a->isClaimed()) return false;
    playSound(a->getSoundClaim(), 0.6f);
    if (m_onAchievementClaimed) m_onAchievementClaimed(*a);
    return true;
}

void AchievementManager::checkAllAchievements() {
    std::vector<Achievement*> all;
    for (auto& p : m_achievements) all.push_back(p.second.get());
    for (auto* a : all) if (!a->isUnlocked() && a->isAvailable()) a->checkCompletion();
}

void AchievementManager::updateProgressForAll(const std::string& target, int amount) {
    std::vector<Achievement*> all;
    for (auto& p : m_achievements) all.push_back(p.second.get());
    for (auto* a : all) if (!a->isUnlocked() && a->isAvailable()) a->updateProgress(amount, target);
}

void AchievementManager::dispatch(AchievementType type, const std::string& target, int amount, bool absolute) {
    std::vector<Achievement*> all;
    for (auto& p : m_achievements) all.push_back(p.second.get());
    for (auto* a : all) {
        if (a->isUnlocked() || !a->isAvailable()) continue;
        a->applyEvent(type, target, amount, absolute);
    }
}

void AchievementManager::rollRandomAchievements() {
    std::vector<Achievement*> all;
    for (auto& p : m_achievements) all.push_back(p.second.get());
    for (auto* a : all)
        if (!a->isUnlocked() && a->isAvailable() && a->hasConditionOfType(AchievementType::Random)) a->checkCompletion(true);
}

void AchievementManager::grantReward(const Achievement& source, const AchievementReward& r, int amount) {
    using RT = AchievementReward::RewardType;
    if (r.type == RT::Custom) { if (r.customReward) r.customReward(); return; }
    if (r.type == RT::None) return;
    if (m_rewardHandler && m_rewardHandler(source, r, amount)) return;
    switch (r.type) {
        case RT::Experience: m_stats.totalXP += amount; break;
        case RT::Gold:
            if (m_inventory) m_inventory->addGold(amount);
            else if (m_questManager) m_questManager->addPlayerGold(amount);
            m_stats.goldEarned += amount;
            break;
        case RT::Item:
            if (m_inventory) m_inventory->addItem(r.target, amount);
            else if (m_questManager) m_questManager->addItemCount(r.target, amount);
            break;
        case RT::Skill: if (m_questManager) m_questManager->learnSkill(r.target); break;
        case RT::Quest: if (m_questManager) m_questManager->startQuest(r.target); break;
        case RT::Title:
            if (std::find(m_titles.begin(), m_titles.end(), r.target) == m_titles.end()) m_titles.push_back(r.target);
            break;
        default: m_stats.customStats["reward_" + r.target] += amount; break;
    }
}

bool AchievementManager::chooseReward(const std::string& achievementId, int index) {
    Achievement* a = getAchievement(achievementId);
    if (!a || index < 0 || index >= (int)a->m_pendingChoices.size()) return false;
    AchievementReward r = a->m_pendingChoices[index];
    a->m_pendingChoices.clear();
    grantReward(*a, r, r.amount);
    return true;
}

bool AchievementManager::resetAchievement(const std::string& id) {
    Achievement* a = getAchievement(id);
    if (!a) return false;
    a->reset();
    a->m_pendingChoices.clear();
    m_unlockedAchievements.erase(std::remove(m_unlockedAchievements.begin(), m_unlockedAchievements.end(), a), m_unlockedAchievements.end());
    m_hiddenAchievements.erase(std::remove(m_hiddenAchievements.begin(), m_hiddenAchievements.end(), a), m_hiddenAchievements.end());
    m_recentUnlocks.erase(std::remove(m_recentUnlocks.begin(), m_recentUnlocks.end(), a), m_recentUnlocks.end());
    m_notifications.erase(std::remove_if(m_notifications.begin(), m_notifications.end(),
        [a](const Notification& n) { return n.achievement == a; }), m_notifications.end());
    ++m_generation;
    return true;
}

void AchievementManager::syncFromStats(Achievement& a) {
    std::function<void(AchievementCondition&)> sync = [&](AchievementCondition& c) {
        for (auto& s : c.subConditions) sync(s);
        int v = -1;
        switch (c.type) {
            case AchievementType::KillCount:
                if (c.target.empty()) v = m_stats.totalKills;
                else { auto it = m_stats.killsByEnemy.find(c.target); v = it != m_stats.killsByEnemy.end() ? it->second : 0; }
                break;
            case AchievementType::Level: v = m_stats.currentLevel; break;
            case AchievementType::Quest: if (c.target.empty()) v = m_stats.questsCompleted; break;
            case AchievementType::Crafting: if (c.target.empty()) v = m_stats.itemsCrafted; break;
            case AchievementType::Distance: v = (int)m_stats.totalDistance; break;
            case AchievementType::Combo: v = m_stats.combosMax; break;
            case AchievementType::CriticalHit: v = m_stats.criticalHits; break;
            case AchievementType::OneShot: if (c.target.empty()) v = m_stats.oneShotKills; break;
            case AchievementType::PerfectBattle: v = m_stats.perfectBattles; break;
            case AchievementType::Score: v = m_stats.score; break;
            case AchievementType::Locations: if (c.target.empty()) v = m_stats.locationsDiscovered; break;
            case AchievementType::Discovery: if (c.target.empty()) v = m_stats.secretsFound; break;
            case AchievementType::DamageDealt: if (c.target.empty()) v = m_stats.totalDamageDealt; break;
            case AchievementType::DamageTaken: if (c.target.empty()) v = m_stats.totalDamageTaken; break;
            case AchievementType::Trading: v = m_stats.tradesCompleted; break;
            case AchievementType::Multiplayer: if (c.target.empty()) v = m_stats.multiplayerMatches; break;
            case AchievementType::Collectibles: if (c.target.empty()) v = m_stats.totalItemsCollected; break;
            case AchievementType::Incremental: {
                auto it = m_stats.customStats.find(c.target);
                if (it != m_stats.customStats.end()) v = it->second;
                break;
            }
            default: break;
        }
        if (v > c.current) c.current = v;
    };
    if (a.isUnlocked()) return;
    for (auto& c : a.m_conditions) sync(c);
}

void AchievementManager::syncAllFromStats() { for (auto& p : m_achievements) syncFromStats(*p.second); }

size_t AchievementManager::getUnlockedCount() const {
    size_t n = 0;
    for (const auto& p : m_achievements) if (p.second->isUnlocked()) ++n;
    return n;
}

size_t AchievementManager::getHiddenCount() const {
    size_t n = 0;
    for (const auto& p : m_achievements) if (p.second->isHidden()) ++n;
    return n;
}

void AchievementManager::scanAchievements() { checkAllAchievements(); }
void AchievementManager::autoSaveCheck(float dt) {
    if (!m_autoSave) return;
    m_autoSaveTimer += dt;
    if (m_autoSaveTimer >= m_autoSaveInterval) {
        m_autoSaveTimer = 0.f;
        save();
    }
}
void AchievementManager::updateAutoScan(float dt) {
    if (!m_autoCheckEnabled) return;
    m_autoScanTimer += dt;
    if (m_autoScanTimer >= m_autoScanInterval) {
        m_autoScanTimer = 0.f;
        scanAchievements();
    }
}
void AchievementManager::updateNotifications(float dt) {
    for (auto it=m_notifications.begin(); it!=m_notifications.end();) {
        it->displayTime += dt;
        if (it->displayTime >= it->duration) it=m_notifications.erase(it);
        else ++it;
    }
}
void AchievementManager::clearNotifications() { m_notifications.clear(); }
const AchievementManager::Notification& AchievementManager::getNextNotification() const { static Notification empty; return m_notifications.empty()? empty : m_notifications.front(); }
void AchievementManager::update(float dt) { updateAutoScan(dt); autoSaveCheck(dt); updateNotifications(dt); updatePlayTime(dt); }

void AchievementManager::resetStats() {
    m_stats.reset();
    if (m_onStatsUpdated) m_onStatsUpdated(m_stats);
}

int AchievementManager::getStat(const std::string& statName) const {
    if (statName == "totalKills") return m_stats.totalKills;
    if (statName == "totalDeaths") return m_stats.totalDeaths;
    if (statName == "totalDamageDealt") return m_stats.totalDamageDealt;
    if (statName == "totalDamageTaken") return m_stats.totalDamageTaken;
    if (statName == "maxDamageHit") return m_stats.maxDamageHit;
    if (statName == "criticalHits") return m_stats.criticalHits;
    if (statName == "perfectBattles") return m_stats.perfectBattles;
    if (statName == "combosMax") return m_stats.combosMax;
    if (statName == "oneShotKills") return m_stats.oneShotKills;
    if (statName == "score") return m_stats.score;
    if (statName == "locationsDiscovered") return m_stats.locationsDiscovered;
    if (statName == "secretsFound") return m_stats.secretsFound;
    if (statName == "chestsOpened") return m_stats.chestsOpened;
    if (statName == "currentLevel") return m_stats.currentLevel;
    if (statName == "totalXP") return m_stats.totalXP;
    if (statName == "questsCompleted") return m_stats.questsCompleted;
    if (statName == "questsFailed") return m_stats.questsFailed;
    if (statName == "itemsCrafted") return m_stats.itemsCrafted;
    if (statName == "itemsUsed") return m_stats.itemsUsed;
    if (statName == "uniqueItemsCollected") return m_stats.uniqueItemsCollected;
    if (statName == "totalItemsCollected") return m_stats.totalItemsCollected;
    if (statName == "goldEarned") return m_stats.goldEarned;
    if (statName == "goldSpent") return m_stats.goldSpent;
    if (statName == "friendsAdded") return m_stats.friendsAdded;
    if (statName == "tradesCompleted") return m_stats.tradesCompleted;
    if (statName == "multiplayerMatches") return m_stats.multiplayerMatches;
    auto it = m_stats.customStats.find(statName);
    return it != m_stats.customStats.end() ? it->second : 0;
}
void AchievementManager::setStat(const std::string& statName, int value) {
    if (statName == "totalKills") m_stats.totalKills = value;
    else if (statName == "currentLevel") m_stats.currentLevel = value;
    else if (statName == "totalXP") m_stats.totalXP = value;
    else if (statName == "score") m_stats.score = value;
    else m_stats.customStats[statName] = value;
    if (m_onStatsUpdated) m_onStatsUpdated(m_stats);
}

size_t AchievementManager::getClaimedCount() const {
    size_t count = 0;
    for (const auto& p : m_achievements) if (p.second->isClaimed()) count++;
    return count;
}
float AchievementManager::getCompletionPercentage() const {
    if (m_achievements.empty()) return 0.f;
    return (float)getUnlockedCount() / (float)m_achievements.size() * 100.f;
}
void AchievementManager::printStats() const {
    std::cout << "\n=== ACHIEVEMENT MANAGER STATS ===" << std::endl;
    std::cout << "Total Achievements: " << m_achievements.size() << std::endl;
    std::cout << "Unlocked: " << m_unlockedAchievements.size() << std::endl;
    std::cout << "Claimed: " << getClaimedCount() << std::endl;
    std::cout << "Hidden: " << m_hiddenAchievements.size() << std::endl;
    std::cout << "Completion: " << getCompletionPercentage() << "%" << std::endl;
    std::cout << "Player Level: " << m_stats.currentLevel << std::endl;
    std::cout << "Total Kills: " << m_stats.totalKills << std::endl;
    std::cout << "Total Score: " << m_stats.score << std::endl;
    std::cout << "Play Time: " << m_stats.playTimeHours << " hours" << std::endl;
    std::cout << "================================" << std::endl;
}
void AchievementManager::resetAll() {
    clearAchievements();
    m_titles.clear();
    resetStats();
}

bool AchievementManager::save() {
    if (m_savePath.empty()) return false;
    return saveToFile(m_savePath);
}
bool AchievementManager::load() {
    if (m_savePath.empty()) return false;
    return loadFromFile(m_savePath);
}
bool AchievementManager::saveToFile(const std::string& filePath) {
    try {
        const std::string tmp = filePath + ".tmp";
        {
            std::ofstream file(tmp);
            if (!file.is_open()) return false;
            file << toJson().dump(4);
            if (!file.good()) return false;
        }
        std::error_code ec;
        std::filesystem::rename(tmp, filePath, ec);
        if (ec) { std::filesystem::remove(filePath, ec); std::filesystem::rename(tmp, filePath, ec); }
        return !ec;
    } catch (...) { return false; }
}
bool AchievementManager::loadFromFile(const std::string& filePath) {
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        fromJson(j);
        return true;
    } catch (...) { return false; }
}
bool AchievementManager::saveStats(const std::string& filePath) {
    try {
        nlohmann::json j;
        m_stats.save(j);
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << j.dump(4);
        return true;
    } catch (...) { return false; }
}
bool AchievementManager::loadStats(const std::string& filePath) {
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        PlayerStatistics stats = m_stats;
        stats.load(j);
        m_stats = stats;
        if (m_onStatsUpdated) m_onStatsUpdated(m_stats);
        return true;
    } catch (...) { return false; }
}
nlohmann::json AchievementManager::toJson() const {
    nlohmann::json j;
    for (const auto& p : m_achievements) j["achievements"][p.first] = p.second->toJson();
    m_stats.save(j["stats"]);
    j["titles"] = m_titles;
    return j;
}
void AchievementManager::fromJson(const nlohmann::json& j) {
    // Lire avant de modifier : une erreur ici ne laisse pas des statistiques a moitie chargees.
    PlayerStatistics stats = m_stats;
    if (j.contains("stats")) stats.load(j["stats"]);
    std::vector<std::string> titles = m_titles;
    if (j.contains("titles")) titles = j["titles"].get<std::vector<std::string>>();
    m_titles = std::move(titles);
    if (j.contains("stats")) {
        m_stats = stats;
        if (m_onStatsUpdated) m_onStatsUpdated(m_stats);
    }
    if (j.contains("achievements")) {
        m_unlockedAchievements.clear();
        m_notifications.clear();
        for (auto& [id, achJson] : j["achievements"].items()) {
            if (auto* ach = getAchievement(id)) {
                ach->restoreState(achJson);
                if (ach->isUnlocked()) m_unlockedAchievements.push_back(ach);
            }
        }
    }
    syncAllFromStats();
}
bool AchievementManager::saveToIniFile(const std::string& filePath) {
    CSimpleIniA ini; ini.SetUnicode();
    toIni(ini);
    return ini.SaveFile(filePath.c_str()) >= 0;
}
bool AchievementManager::loadFromIniFile(const std::string& filePath) {
    CSimpleIniA ini; ini.SetUnicode();
    if (ini.LoadFile(filePath.c_str()) < 0) return false;
    fromIni(ini);
    return true;
}
void AchievementManager::toIni(CSimpleIniA& ini) const {
    for (const auto& p : m_achievements) p.second->toIni(ini, "Achievement_"+p.first);
    m_stats.toIni(ini, "PlayerStats");
}
void AchievementManager::fromIni(CSimpleIniA& ini) {
    m_stats.fromIni(ini, "PlayerStats");
    m_unlockedAchievements.clear();
    CSimpleIniA::TNamesDepend sections;
    ini.GetAllSections(sections);
    for (const auto& section : sections) {
        std::string sectionName = section.pItem;
        if (sectionName.find("Achievement_") != 0 || sectionName.find("_cond_") != std::string::npos) continue;
        if (auto* ach = getAchievement(sectionName.substr(12))) {
            ach->restoreStateFromIni(ini, sectionName);
            if (ach->isUnlocked()) m_unlockedAchievements.push_back(ach);
        }
    }
    syncAllFromStats();
    if (m_onStatsUpdated) m_onStatsUpdated(m_stats);
}
std::string AchievementManager::exportToJsonString() const { return toJson().dump(4); }
bool AchievementManager::importFromJsonString(const std::string& jsonString) {
    try { nlohmann::json j = nlohmann::json::parse(jsonString); fromJson(j); return true; }
    catch(...) { return false; }
}

Achievement* AchievementManager::generateKillAchievement(const std::string& enemyType, int count) {
    auto ach = std::make_unique<Achievement>("auto_kill_"+enemyType+"_"+std::to_string(m_rng()), "Chasseur de "+enemyType);
    ach->setDescription("Tuez "+std::to_string(count)+" "+enemyType);
    ach->setType(AchievementType::KillCount);
    ach->setRarity(count>100 ? AchievementRarity::Rare : AchievementRarity::Common);
    ach->addCondition({AchievementType::KillCount, enemyType, count});
    AchievementReward r; r.type = AchievementReward::RewardType::Experience; r.amount = count*10;
    ach->addReward(r);
    Achievement* ptr = ach.get();
    registerAchievement(std::move(ach));
    return ptr;
}

Achievement* AchievementManager::generateDiscoveryAchievement(const std::string& locationId) {
    auto ach = std::make_unique<Achievement>("auto_discover_"+locationId, "Explorateur de "+locationId);
    ach->setDescription("Découvrez "+locationId);
    ach->setType(AchievementType::Discovery);
    ach->setRarity(AchievementRarity::Uncommon);
    ach->addCondition({AchievementType::Locations, locationId, 1});
    Achievement* ptr = ach.get();
    registerAchievement(std::move(ach));
    return ptr;
}

Achievement* AchievementManager::generateGrindAchievement(const std::string& action, int count) {
    auto ach = std::make_unique<Achievement>("auto_grind_"+action+"_"+std::to_string(m_rng()), "Dévoué à "+action);
    ach->setDescription("Effectuez "+std::to_string(count)+" "+action);
    ach->setType(AchievementType::Incremental);
    ach->setRarity(count>1000 ? AchievementRarity::Epic : count>500 ? AchievementRarity::Rare : AchievementRarity::Uncommon);
    ach->addCondition({AchievementType::Incremental, action, count});
    Achievement* ptr = ach.get();
    registerAchievement(std::move(ach));
    return ptr;
}

Achievement* AchievementManager::generateRandomAchievement(AchievementRarity rarity) {
    static std::vector<std::string> names = {"Chanceux", "Héroïque", "Légendaire", "Épique", "Mystérieux"};
    std::uniform_int_distribution<int> dist(0, names.size()-1);
    std::string name = names[dist(m_rng)] + " " + std::to_string(m_rng() % 1000);
    auto ach = std::make_unique<Achievement>("auto_random_"+std::to_string(m_rng()), name);
    ach->setDescription("Un succès rare et mystérieux");
    ach->setType(AchievementType::Random);
    ach->setRarity(rarity);
    if (rarity == AchievementRarity::Mythic) ach->hide();
    AchievementCondition cond; cond.type = AchievementType::Random; cond.required = (int)(100 * (1.f/((int)rarity+1)));
    ach->addCondition(cond);
    Achievement* ptr = ach.get();
    registerAchievement(std::move(ach));
    return ptr;
}

// =========================================================
// AchievementViewer
// =========================================================
AchievementViewer::AchievementViewer()
    : m_titleText(getDummyFont(), "", 24)
    , m_descriptionText(getDummyFont(), "", 14)
    , m_progressText(getDummyFont(), "", 12)
    , m_rarityText(getDummyFont(), "", 14)
    , m_rewardText(getDummyFont(), "", 14)
    , m_statusText(getDummyFont(), "", 12)
{
    m_panel.setFillColor(sf::Color(20,20,40,230));
    m_panel.setOutlineThickness(2);
    m_panel.setOutlineColor(sf::Color(100,100,150));
    m_selectedPanel.setFillColor(sf::Color(60,60,100,200));
    m_titleText.setFillColor(sf::Color::Yellow);
    m_descriptionText.setFillColor(sf::Color(200,200,200));
    m_progressText.setFillColor(sf::Color(150,150,150));
    m_rarityText.setFillColor(sf::Color(255,215,0));
    m_rewardText.setFillColor(sf::Color(100,255,100));
    m_statusText.setFillColor(sf::Color(200,200,100));
    m_titleText.setCharacterSize(24);
    m_descriptionText.setCharacterSize(14);
    m_progressText.setCharacterSize(12);
    m_rarityText.setCharacterSize(14);
    m_rewardText.setCharacterSize(14);
    m_statusText.setCharacterSize(12);
    updateLayout();
}

void AchievementViewer::setManager(AchievementManager& manager) { m_manager = &manager; refreshList(); }
void AchievementViewer::setFont(const sf::Font& font) { m_font = font; m_titleText.setFont(font); m_descriptionText.setFont(font); m_progressText.setFont(font); m_rarityText.setFont(font); m_rewardText.setFont(font); m_statusText.setFont(font); updateTexts(); }
void AchievementViewer::setPosition(const sf::Vector2f& pos) { m_position = pos; updateLayout(); }
void AchievementViewer::setSize(const sf::Vector2f& size) { m_size = size; updateLayout(); }
void AchievementViewer::show() { m_visible = true; refreshList(); }
void AchievementViewer::hide() { m_visible = false; }
void AchievementViewer::toggle() { if (m_visible) hide(); else show(); }
void AchievementViewer::setRarityFilter(AchievementRarity rarity) { m_rarityFilter = rarity; m_filterByRarity = true; refreshList(); }
void AchievementViewer::clearRarityFilter() { m_filterByRarity = false; refreshList(); }
void AchievementViewer::setSearchFilter(const std::string& filter) { m_searchFilter = filter; refreshList(); }
void AchievementViewer::clearSearch() { m_searchFilter.clear(); refreshList(); }

void AchievementViewer::updateLayout() {
    float x = m_position.x, y = m_position.y;
    m_panel.setPosition({x,y}); m_panel.setSize(m_size);
    m_titleText.setPosition({x+20,y+20});
    m_rarityText.setPosition({x+m_size.x-120,y+25});
    m_descriptionText.setPosition({x+20,y+60});
    m_progressText.setPosition({x+20,y+m_size.y-80});
    m_rewardText.setPosition({x+20,y+m_size.y-50});
    m_statusText.setPosition({x+m_size.x-120,y+m_size.y-40});
}

void AchievementViewer::updateTexts() { if (m_font.getInfo().family.empty()) return; m_titleText.setFont(m_font); m_descriptionText.setFont(m_font); m_progressText.setFont(m_font); m_rarityText.setFont(m_font); m_rewardText.setFont(m_font); m_statusText.setFont(m_font); }

bool AchievementViewer::isStale() const { return m_manager && m_seenGeneration != m_manager->generation(); }

void AchievementViewer::refreshList() {
    if (!m_manager) return;
    m_seenGeneration = m_manager->generation();
    m_displayedAchievements.clear();
    auto all = m_manager->getAchievementsByState(AchievementState::Unlocked);
    if (m_showClaimed) { auto cl = m_manager->getAchievementsByState(AchievementState::Claimed); all.insert(all.end(), cl.begin(), cl.end()); }
    auto locked = m_manager->getAchievementsByState(AchievementState::Locked);
    all.insert(all.end(), locked.begin(), locked.end());
    if (m_showLocked) {
        auto hidden = m_manager->getAchievementsByState(AchievementState::Hidden);
        all.insert(all.end(), hidden.begin(), hidden.end());
    }
    for (Achievement* a : all) {
        if (!m_showLocked && !a->isUnlocked()) continue;
        if (!m_showClaimed && a->isClaimed()) continue;
        if (!m_searchFilter.empty() && a->getName().find(m_searchFilter)==std::string::npos && a->getDescription().find(m_searchFilter)==std::string::npos) continue;
        if (m_filterByRarity && a->getRarity() != m_rarityFilter) continue;
        m_displayedAchievements.push_back(a);
    }
    if (m_selectedIndex >= (int)m_displayedAchievements.size()) m_selectedIndex = m_displayedAchievements.empty() ? -1 : (int)m_displayedAchievements.size()-1;
    updateSelected();
}

void AchievementViewer::updateSelected() {
    if (m_selectedIndex >=0 && m_selectedIndex < (int)m_displayedAchievements.size()) {
        Achievement* a = m_displayedAchievements[m_selectedIndex];
        m_titleText.setString(a->getName());
        m_descriptionText.setString(a->getDescription());
        m_rarityText.setString(getRarityNameStatic(a->getRarity()));
        m_rarityText.setFillColor(getRarityColorStatic(a->getRarity()));
        float p = a->getProgress();
        m_progressText.setString("Progression: "+std::to_string((int)(p*100))+"%");
        if (a->isClaimed()) m_rewardText.setString("Récompenses réclamées !");
        else if (a->isUnlocked()) m_rewardText.setString("Appuyez sur ESPACE pour réclamer vos récompenses !");
        else m_rewardText.setString("Verrouillé");
        m_statusText.setString(a->isUnlocked() ? "DÉBLOQUÉ" : "VERROUILLÉ");
    }
}

Achievement* AchievementViewer::getSelectedAchievement() const {
    if (isStale()) return nullptr;
    if (m_selectedIndex >=0 && m_selectedIndex < (int)m_displayedAchievements.size()) return m_displayedAchievements[m_selectedIndex];
    return nullptr;
}

void AchievementViewer::selectNext() { if (isStale()) refreshList(); if (m_selectedIndex+1 < (int)m_displayedAchievements.size()) { m_selectedIndex++; updateSelected(); } }
void AchievementViewer::selectPrevious() { if (isStale()) refreshList(); if (m_selectedIndex > 0) { m_selectedIndex--; updateSelected(); } }
void AchievementViewer::selectAchievement(int i) { if (isStale()) refreshList(); if (i>=0 && i<(int)m_displayedAchievements.size()) { m_selectedIndex=i; updateSelected(); } }

void AchievementViewer::handleEvent(const sf::Event& e, const sf::Vector2f& mousePos) {
    if (!m_visible) return;
    if (isStale()) refreshList();
    if (const auto* mouse = e.getIf<sf::Event::MouseButtonPressed>()) {
        if (mouse->button == sf::Mouse::Button::Left && m_panel.getGlobalBounds().contains(mousePos)) {
            int itemH = 30, startY = (int)m_position.y+20;
            int idx = ((int)mousePos.y - startY)/itemH;
            if (idx>=0 && idx<(int)m_displayedAchievements.size()) selectAchievement(idx);
        }
    }
    if (const auto* key = e.getIf<sf::Event::KeyPressed>()) {
        if (key->code == sf::Keyboard::Key::Up) selectPrevious();
        else if (key->code == sf::Keyboard::Key::Down) selectNext();
        else if (key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Space) {
            Achievement* a = getSelectedAchievement();
            if (a && a->isUnlocked() && !a->isClaimed()) m_manager->claimAchievement(a->getId());
        }
    }
}

void AchievementViewer::update(float dt) { static float t=0; t+=dt; if (t>=1.f) { t=0.f; if (m_visible) refreshList(); } }
void AchievementViewer::render(sf::RenderWindow& window) {
    if (!m_visible || !m_manager || m_font.getInfo().family.empty()) return;
    if (isStale()) refreshList();
    window.draw(m_panel);
    int y = (int)m_position.y+20, itemH=30;
    for (int i=0; i<(int)m_displayedAchievements.size() && i<15; ++i) {
        sf::RectangleShape item({m_size.x-40, (float)itemH});
        item.setPosition({m_position.x+20, (float)y});
        item.setFillColor((i==m_selectedIndex) ? sf::Color(80,80,120,180) : sf::Color(40,40,60,150));
        window.draw(item);
        sf::Text txt(m_font, m_displayedAchievements[i]->getName(), 16);
        txt.setFillColor(m_displayedAchievements[i]->isUnlocked() ? sf::Color::White : sf::Color(150,150,150));
        txt.setPosition({m_position.x+25, (float)y+5});
        window.draw(txt);
        sf::Text rt(m_font, getRarityNameStatic(m_displayedAchievements[i]->getRarity()), 10);
        rt.setFillColor(getRarityColorStatic(m_displayedAchievements[i]->getRarity()));
        rt.setPosition({m_position.x+m_size.x-80, (float)y+5});
        window.draw(rt);
        float p = m_displayedAchievements[i]->getProgress();
        sf::RectangleShape pb({(m_size.x-40)*p, 4});
        pb.setPosition({m_position.x+25, (float)y+25});
        pb.setFillColor(sf::Color(0,200,0));
        window.draw(pb);
        y += itemH;
    }
    if (m_selectedIndex >=0 && m_selectedIndex < (int)m_displayedAchievements.size()) {
        window.draw(m_titleText);
        window.draw(m_rarityText);
        window.draw(m_descriptionText);
        window.draw(m_progressText);
        window.draw(m_rewardText);
        window.draw(m_statusText);
    }
}

// =========================================================
// AchievementNotificationWidget
// =========================================================
AchievementNotificationWidget::AchievementNotificationWidget()
    : m_iconSprite(getDummyTexture())   // meme ordre que les declarations dans le .hpp (-Wreorder)
    , m_titleText(getDummyFont(), "", 16)
    , m_descriptionText(getDummyFont(), "", 12)
    , m_rarityText(getDummyFont(), "", 10)
{
    m_background.setFillColor(sf::Color(0,0,0,220));
    m_background.setOutlineThickness(2);
    m_background.setOutlineColor(sf::Color::White);
    m_titleText.setFillColor(sf::Color::Yellow);
    m_descriptionText.setFillColor(sf::Color(200,200,200));
    setSize({350,80});
}

void AchievementNotificationWidget::setFont(const sf::Font& font) {
    m_font = font;
    m_titleText.setFont(font);
    m_descriptionText.setFont(font);
    m_rarityText.setFont(font);
}
void AchievementNotificationWidget::setPosition(const sf::Vector2f& pos) { m_position = pos; updateLayout(); }
void AchievementNotificationWidget::setSize(const sf::Vector2f& size) { m_size = size; m_background.setSize(size); updateLayout(); }
void AchievementNotificationWidget::updateLayout() {
    m_background.setPosition(m_position);
    m_titleText.setPosition({m_position.x+70, m_position.y+15});
    m_descriptionText.setPosition({m_position.x+70, m_position.y+40});
    m_rarityText.setPosition({m_position.x+m_size.x-80, m_position.y+10});
    m_iconSprite.setPosition({m_position.x+15, m_position.y+15});
}
sf::Color AchievementNotificationWidget::getRarityColor(AchievementRarity r) const { return getRarityColorStatic(r); }
std::string AchievementNotificationWidget::getRarityName(AchievementRarity r) const { return getRarityNameStatic(r); }

void AchievementNotificationWidget::show(Achievement* a) {
    if (!a) return;
    m_currentAchievement = a;
    m_titleText.setString("SUCCÈS DÉBLOQUÉ !");
    m_descriptionText.setString(a->getName());
    m_rarityText.setString(getRarityName(a->getRarity()));
    m_rarityText.setFillColor(getRarityColor(a->getRarity()));
    m_timer=0.f; m_animationTime=0.f; m_visible=true; updateLayout();
}
void AchievementNotificationWidget::hide() { m_visible=false; m_currentAchievement=nullptr; }

void AchievementNotificationWidget::update(float dt) {
    if (!m_visible) return;
    m_timer += dt;
    m_animationTime += dt*5.f;
    if (m_timer >= m_duration) { hide(); return; }
    float alpha = 1.f;
    if (m_timer < 0.2f) alpha = m_timer/0.2f;
    else if (m_timer > m_duration-0.5f) alpha = (m_duration-m_timer)/0.5f;
    m_background.setFillColor(sf::Color(0,0,0,(uint8_t)(220*alpha)));
    m_titleText.setFillColor(sf::Color(255,255,0,(uint8_t)(255*alpha)));
    m_descriptionText.setFillColor(sf::Color(200,200,200,(uint8_t)(255*alpha)));
    m_rarityText.setFillColor(sf::Color(m_rarityText.getFillColor().r, m_rarityText.getFillColor().g, m_rarityText.getFillColor().b, (uint8_t)(255*alpha)));
    float bounce = std::abs(std::sin(m_animationTime*10.f))*5.f;
    m_iconSprite.setScale({1.f+bounce/100.f, 1.f+bounce/100.f});
}
void AchievementNotificationWidget::render(sf::RenderWindow& w) {
    if (m_visible) {
        w.draw(m_background);
        w.draw(m_iconSprite);
        w.draw(m_titleText);
        w.draw(m_descriptionText);
        w.draw(m_rarityText);
    }
}

} // namespace Achievement
} // namespace win