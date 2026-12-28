// win/Gameplay/SkillTree.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <memory>
#include <queue>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <random>
#include <cmath>

namespace win {

namespace Inventory { class Inventory; }

// =========================================================
// TYPES D'EFFETS
// =========================================================
enum class SkillEffectType {
    FlatBonus,      // Bonus fixe (+5)
    PercentBonus,   // Bonus pourcentage (+10%)
    Multiplier,     // Multiplicateur (x2)
    UnlockFeature,  // Débloque une fonctionnalité
    Custom
};

enum class SkillTarget {
    Self, Team, Entity, Global, Skill
};

// =========================================================
// EFFET D'UNE COMPÉTENCE
// =========================================================
class SkillEffect {
private:
    SkillEffectType m_type = SkillEffectType::FlatBonus;
    std::string m_target;
    float m_value = 0.f;
    float m_minValue = 0.f;
    float m_maxValue = 0.f;
    bool m_isRandom = false;
    int m_stackLimit = 1;
    SkillTarget m_targetType = SkillTarget::Self;
    std::function<void(void* userData)> m_customEffect;

public:
    SkillEffect() = default;

    // Getters
    SkillEffectType getType() const { return m_type; }
    const std::string& getTarget() const { return m_target; }
    float getValue() const { return m_value; }
    float getEffectiveValue() const { return m_isRandom ? (m_minValue + m_maxValue) * 0.5f : m_value; }
    float getMinValue() const { return m_minValue; }
    float getMaxValue() const { return m_maxValue; }
    bool isRandom() const { return m_isRandom; }
    int getStackLimit() const { return m_stackLimit; }
    SkillTarget getTargetType() const { return m_targetType; }

    // Setters avec chaînage
    SkillEffect& setType(SkillEffectType type) { m_type = type; return *this; }
    SkillEffect& setTarget(const std::string& target) { m_target = target; return *this; }
    SkillEffect& setValue(float value) { m_value = value; return *this; }
    SkillEffect& setMinValue(float value) { m_minValue = value; return *this; }
    SkillEffect& setMaxValue(float value) { m_maxValue = value; return *this; }
    SkillEffect& setRandom(bool random) { m_isRandom = random; return *this; }
    SkillEffect& setStackLimit(int limit) { m_stackLimit = limit; return *this; }
    SkillEffect& setTargetType(SkillTarget target) { m_targetType = target; return *this; }
    SkillEffect& setCustom(std::function<void(void*)> cb) { m_customEffect = cb; m_type = SkillEffectType::Custom; return *this; }

    void apply(void* userData = nullptr) const;

    nlohmann::json toJson() const;
    static SkillEffect fromJson(const nlohmann::json& j);

    static SkillEffect flat(const std::string& target, float value);
    static SkillEffect percent(const std::string& target, float value);
    static SkillEffect multiplier(const std::string& target, float value);
    static SkillEffect random(const std::string& target, float minVal, float maxVal);
    static SkillEffect custom(std::function<void(void*)> cb);
};

// =========================================================
// CONDITION DE DÉBLOCAGE
// =========================================================
class SkillCondition {
private:
    std::string m_type;
    std::string m_target;
    int m_intValue = 0;
    float m_floatValue = 0.f;
    std::function<bool()> m_customCheck;

public:
    SkillCondition() = default;

    const std::string& getType() const { return m_type; }
    const std::string& getTarget() const { return m_target; }
    int getIntValue() const { return m_intValue; }
    float getFloatValue() const { return m_floatValue; }

    SkillCondition& setType(const std::string& type) { m_type = type; return *this; }
    SkillCondition& setTarget(const std::string& target) { m_target = target; return *this; }
    SkillCondition& setIntValue(int value) { m_intValue = value; return *this; }
    SkillCondition& setFloatValue(float value) { m_floatValue = value; return *this; }
    SkillCondition& setCustom(std::function<bool()> cb) { m_customCheck = cb; return *this; }

    bool check() const;
    bool checkCustom() const { return m_customCheck ? m_customCheck() : false; }

    nlohmann::json toJson() const;
    static SkillCondition fromJson(const nlohmann::json& j);

    static SkillCondition level(int lvl);
    static SkillCondition points(int pts);
    static SkillCondition skill(const std::string& skillId);
    static SkillCondition skillLevel(const std::string& skillId, int level);
    static SkillCondition gold(int amount);
    static SkillCondition quest(const std::string& questId);
    static SkillCondition kill(const std::string& enemyType, int count);
    static SkillCondition time(float hours);
    static SkillCondition custom(std::function<bool()> cb);
};

// =========================================================
// COÛT D'UNE COMPÉTENCE
// =========================================================
class SkillCost {
private:
    int m_skillPoints = 1;
    int m_gold = 0;
    int m_level = 0;
    std::unordered_map<std::string, int> m_items;
    std::string m_requiredQuest;

public:
    SkillCost() = default;

    int getSkillPoints() const { return m_skillPoints; }
    int getGold() const { return m_gold; }
    int getLevel() const { return m_level; }
    const std::unordered_map<std::string, int>& getItems() const { return m_items; }
    const std::string& getRequiredQuest() const { return m_requiredQuest; }

    SkillCost& setSkillPoints(int points) { m_skillPoints = points; return *this; }
    SkillCost& setGold(int gold) { m_gold = gold; return *this; }
    SkillCost& setLevel(int level) { m_level = level; return *this; }
    SkillCost& addItem(const std::string& itemId, int quantity) { m_items[itemId] = quantity; return *this; }
    SkillCost& setRequiredQuest(const std::string& questId) { m_requiredQuest = questId; return *this; }

    nlohmann::json toJson() const;
    static SkillCost fromJson(const nlohmann::json& j);

    static SkillCost points(int pts);
    static SkillCost gold(int amount);
    static SkillCost level(int lvl);
    static SkillCost item(const std::string& itemId, int quantity);
};

// =========================================================
// COMPÉTENCE
// =========================================================
class Skill {
public:
    enum class Type { Passive, Active, Toggle, Upgrade, Threshold, Mastery };
private:
    std::string m_id;
    std::string m_name;
    std::string m_description;
    std::string m_flavorText;
    std::string m_iconId;

    Type m_type = Type::Passive;

    std::vector<SkillEffect> m_effects;
    std::vector<SkillCondition> m_conditions;
    std::vector<std::string> m_prerequisites;
    std::vector<std::string> m_children;

    SkillCost m_cost;
    int m_maxLevel = 1;
    int m_currentLevel = 0;
    float m_cooldown = 0.f;
    float m_currentCooldown = 0.f;

    sf::Vector2f m_position;
    sf::Color m_color = sf::Color(100, 100, 200);
    std::string m_soundId;

    bool m_isActive = false;
    bool m_visible = true;
    bool m_isNew = false;

    std::function<void(Skill&, int newLevel)> m_onLearn;
    std::function<void(Skill&, int oldLevel, int newLevel)> m_onUpgrade;
    std::function<void(Skill&)> m_onActivate;
    std::function<void(Skill&)> m_onDeactivate;

public:
    Skill() = default;
    Skill(const std::string& id, const std::string& name);

    // Getters
    const std::string& getId() const { return m_id; }
    const std::string& getName() const { return m_name; }
    const std::string& getDescription() const { return m_description; }
    const std::string& getFlavorText() const { return m_flavorText; }
    const std::string& getIconId() const { return m_iconId; }
    Type getType() const { return m_type; }
    const std::vector<SkillEffect>& getEffects() const { return m_effects; }
    const std::vector<SkillCondition>& getConditions() const { return m_conditions; }
    const std::vector<std::string>& getPrerequisites() const { return m_prerequisites; }
    const std::vector<std::string>& getChildren() const { return m_children; }
    const SkillCost& getCost() const { return m_cost; }
    int getMaxLevel() const { return m_maxLevel; }
    int getCurrentLevel() const { return m_currentLevel; }
    float getCooldown() const { return m_cooldown; }
    float getCurrentCooldown() const { return m_currentCooldown; }
    const sf::Vector2f& getPosition() const { return m_position; }
    const sf::Color& getColor() const { return m_color; }
    const std::string& getSoundId() const { return m_soundId; }
    bool isUnlocked() const { return m_currentLevel > 0; }
    bool isMaxLevel() const { return m_currentLevel >= m_maxLevel; }
    bool isOnCooldown() const { return m_currentCooldown > 0.f; }
    bool isActive() const { return m_isActive; }
    bool isVisible() const { return m_visible; }
    bool isNew() const { return m_isNew; }
    bool isToggle() const { return m_type == Type::Toggle; }
    bool isActiveSkill() const { return m_type == Type::Active; }
    bool isPassive() const { return m_type == Type::Passive; }
    bool isMastery() const { return m_type == Type::Mastery; }

    // Setters avec chaînage
    Skill& setId(const std::string& id) { m_id = id; return *this; }
    Skill& setName(const std::string& name) { m_name = name; return *this; }
    Skill& setDescription(const std::string& desc) { m_description = desc; return *this; }
    Skill& setFlavorText(const std::string& text) { m_flavorText = text; return *this; }
    Skill& setIcon(const std::string& iconId) { m_iconId = iconId; return *this; }
    Skill& setType(Type type) { m_type = type; return *this; }
    Skill& setCost(const SkillCost& cost) { m_cost = cost; return *this; }
    Skill& setMaxLevel(int level) { m_maxLevel = level; return *this; }
    Skill& setCooldown(float seconds) { m_cooldown = seconds; return *this; }
    Skill& setPosition(float x, float y) { m_position = {x, y}; return *this; }
    Skill& setColor(const sf::Color& color) { m_color = color; return *this; }
    Skill& setSound(const std::string& soundId) { m_soundId = soundId; return *this; }
    Skill& setVisible(bool visible) { m_visible = visible; return *this; }
    Skill& setNew(bool isNew) { m_isNew = isNew; return *this; }

    // Ajouts
    Skill& addEffect(const SkillEffect& effect) { m_effects.push_back(effect); return *this; }
    Skill& addCondition(const SkillCondition& condition) { m_conditions.push_back(condition); return *this; }
    Skill& addPrerequisite(const std::string& skillId) { m_prerequisites.push_back(skillId); return *this; }
    Skill& addChild(const std::string& skillId) { m_children.push_back(skillId); return *this; }

    // Callbacks
    Skill& onLearn(std::function<void(Skill&, int)> cb) { m_onLearn = cb; return *this; }
    Skill& onUpgrade(std::function<void(Skill&, int, int)> cb) { m_onUpgrade = cb; return *this; }
    Skill& onActivate(std::function<void(Skill&)> cb) { m_onActivate = cb; return *this; }
    Skill& onDeactivate(std::function<void(Skill&)> cb) { m_onDeactivate = cb; return *this; }

    // Actions
    bool canLearn(const std::vector<std::string>& ownedSkills, int playerLevel, int availablePoints, int gold) const;
    bool learn();
    bool upgrade();
    bool activate();
    bool deactivate();
    void updateCooldown(float dt);
    void reset();
    void setLevelUnchecked(int level, bool active) { m_currentLevel = level; m_isActive = active && level > 0; m_currentCooldown = 0.f; }

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);

    static Skill create(const std::string& id, const std::string& name);
};

// =========================================================
// STATS JOUEUR
// =========================================================
struct PlayerSkillStats {
    int level = 1;
    int totalPoints = 0;
    int spentPoints = 0;
    int gold = 0;
    float playTimeHours = 0.f;
    std::unordered_map<std::string, int> kills;
    std::unordered_map<std::string, int> questsCompleted;
    std::unordered_map<std::string, int> itemsCollected;
    std::unordered_map<std::string, float> customStats;
    std::string playerClass;
    std::string race;
    std::string faction;

    void reset();
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// ARBRE DE COMPÉTENCES
// =========================================================
class SkillTree {
private:
    std::unordered_map<std::string, Skill> m_skills;
    std::vector<std::string> m_rootSkills;
    std::vector<std::string> m_learnedSkills;
    PlayerSkillStats m_stats;
    std::string m_name;
    std::string m_version = "1.0";
    win::Inventory::Inventory* m_inventory = nullptr;
    std::function<bool(const SkillCondition&)> m_conditionHandler;

    // Callbacks globaux
    std::function<void(const std::string&, int)> m_onSkillLearned;
    std::function<void(const std::string&, int, int)> m_onSkillUpgraded;
    std::function<void(const std::string&, float)> m_onSkillActivated;
    std::function<void(const SkillEffect&)> m_onEffectApplied;
    std::function<void(int, int)> m_onPointsChanged;

    // Méthodes internes
    void updateLearnedList();
    bool checkPrerequisites(const Skill& skill) const;
    bool checkCost(const SkillCost& cost) const;
    void applyCost(const SkillCost& cost);
    void applyEffects(const Skill& skill);
    void triggerEvent(const std::string& eventName);

public:
    SkillTree() = default;
    ~SkillTree() = default;

    // =========================================================
    // CONSTRUCTION
    // =========================================================
    void setInventory(win::Inventory::Inventory& inv) { m_inventory = &inv; }          // coûts en objets
    void setConditionHandler(std::function<bool(const SkillCondition&)> h) { m_conditionHandler = std::move(h); }   // types inconnus (réputation, flag...)
    bool checkCondition(const SkillCondition& cond) const;
    nlohmann::json saveProgress() const;                    // niveaux + stats seulement
    bool loadProgress(const nlohmann::json& j);             // ne remplace pas les compétences du code
    float computeStat(const std::string& target, float base) const;   // (base + fixe) x (1 + %/100) x multiplicateurs

    void setName(const std::string& name) { m_name = name; }
    void setVersion(const std::string& version) { m_version = version; }
    void clear();

    Skill& addSkill(const std::string& id, const std::string& name);
    bool addRoot(const std::string& skillId);
    bool addConnection(const std::string& from, const std::string& to);
    bool setRoots(const std::vector<std::string>& rootIds);

    // =========================================================
    // CHARGEMENT (JSON)
    // =========================================================
    bool loadFromFile(const std::string& filePath);
    bool saveToFile(const std::string& filePath) const;
    bool loadFromJson(const nlohmann::json& j);
    nlohmann::json toJson() const;

    // =========================================================
    // STATS JOUEUR
    // =========================================================
    PlayerSkillStats& getStats() { return m_stats; }
    const PlayerSkillStats& getStats() const { return m_stats; }
    void setStats(const PlayerSkillStats& stats);
    void addKill(const std::string& enemyType, int count = 1);
    void addQuestCompleted(const std::string& questId);
    void addItemCollected(const std::string& itemId, int count = 1);
    void addGold(int amount);
    void addPlayTime(float dt);
    void setLevel(int level);
    void setPlayerClass(const std::string& className);
    void setRace(const std::string& race);
    void setFaction(const std::string& faction);
    void setCustomStat(const std::string& key, float value);
    float getCustomStat(const std::string& key) const;

    // =========================================================
    // POINTS
    // =========================================================
    void addPoints(int amount);
    void removePoints(int amount);
    void setTotalPoints(int points);
    int getTotalPoints() const { return m_stats.totalPoints; }
    int getSpentPoints() const { return m_stats.spentPoints; }
    int getAvailablePoints() const { return m_stats.totalPoints - m_stats.spentPoints; }
    int getPlayerLevel() const { return m_stats.level; }
    int getPlayerGold() const { return m_stats.gold; }

    // =========================================================
    // APPRENTISSAGE
    // =========================================================
    bool canLearn(const std::string& skillId) const;
    bool canUpgrade(const std::string& skillId) const;
    bool learnSkill(const std::string& skillId);
    bool upgradeSkill(const std::string& skillId);
    bool activateSkill(const std::string& skillId);
    bool deactivateSkill(const std::string& skillId);
    void reset();
    void resetTree();

    // =========================================================
    // ACCÈS
    // =========================================================
    Skill* getSkill(const std::string& id);
    const Skill* getSkill(const std::string& id) const;
    bool hasSkill(const std::string& id) const;
    int getSkillLevel(const std::string& id) const;
    float getSkillCooldown(const std::string& id) const;
    bool isSkillOnCooldown(const std::string& id) const;
    const std::vector<std::string>& getLearnedSkills() const { return m_learnedSkills; }
    const std::unordered_map<std::string, Skill>& getAllSkills() const { return m_skills; }
    const std::vector<std::string>& getRootSkills() const { return m_rootSkills; }
    std::vector<std::string> getAvailableSkills() const;
    float getCompletionPercentage() const;
    size_t getSkillCount() const { return m_skills.size(); }

    // =========================================================
    // EFFETS
    // =========================================================
    float getEffectValue(const std::string& target, SkillEffectType type = SkillEffectType::FlatBonus) const;
    std::vector<SkillEffect> getEffectsByTarget(const std::string& target) const;
    std::vector<SkillEffect> getEffectsByType(SkillEffectType type) const;
    void applyAllEffects();
    void applyEffect(const SkillEffect& effect);

    // =========================================================
    // UPDATE
    // =========================================================
    void update(float dt);

    // =========================================================
    // CALLBACKS
    // =========================================================
    void onSkillLearned(std::function<void(const std::string&, int)> cb) { m_onSkillLearned = cb; }
    void onSkillUpgraded(std::function<void(const std::string&, int, int)> cb) { m_onSkillUpgraded = cb; }
    void onSkillActivated(std::function<void(const std::string&, float)> cb) { m_onSkillActivated = cb; }
    void onEffectApplied(std::function<void(const SkillEffect&)> cb) { m_onEffectApplied = cb; }
    void onPointsChanged(std::function<void(int, int)> cb) { m_onPointsChanged = cb; }

    // =========================================================
    // DEBUG
    // =========================================================
    void print() const;
    void validate() const;
};

// =========================================================
// VUE DE L'ARBRE (UI)
// =========================================================
class SkillTreeView {
private:
    SkillTree* m_tree = nullptr;
    sf::Font* m_font = nullptr;
    sf::RectangleShape m_background;
    sf::RectangleShape m_detailPanel;
    sf::Text m_titleText;
    sf::Text m_pointsText;
    sf::Text m_selectedName;
    sf::Text m_selectedDesc;
    sf::Text m_selectedEffect;
    sf::Text m_selectedCost;
    sf::Text m_buttonText;

    std::string m_selectedId;
    sf::Vector2f m_viewOffset = {0, 0};
    float m_zoom = 1.f;
    bool m_visible = false;
    sf::Vector2f m_position = {100, 100};
    sf::Vector2f m_size = {900, 700};

    float m_buttonCooldown = 0.f;
    std::string m_hoveredId;

    std::function<void(const std::string&)> m_onLearn;
    std::function<void(const std::string&)> m_onUpgrade;
    std::function<void()> m_onClose;

    void updateLayout();
    void drawNode(sf::RenderWindow& window, const Skill& skill);
    void drawConnection(sf::RenderWindow& window, const sf::Vector2f& from, const sf::Vector2f& to);
    sf::Color getNodeColor(const Skill& skill) const;
    std::string getNodeStatus(const Skill& skill) const;
    sf::Vector2f worldToScreen(const sf::Vector2f& world) const;
    sf::Vector2f screenToWorld(const sf::Vector2f& screen) const;

public:
    SkillTreeView();
    ~SkillTreeView() = default;

    void setTree(SkillTree& tree);
    void setFont(sf::Font& font);
    void setPosition(const sf::Vector2f& pos);
    void setSize(const sf::Vector2f& size);

    void show();
    void hide();
    void toggle();
    bool isVisible() const { return m_visible; }

    void setZoom(float zoom);
    void setViewOffset(const sf::Vector2f& offset);
    void centerOnNode(const std::string& skillId);
    void resetView();

    void setOnLearn(std::function<void(const std::string&)> cb) { m_onLearn = cb; }
    void setOnUpgrade(std::function<void(const std::string&)> cb) { m_onUpgrade = cb; }
    void setOnClose(std::function<void()> cb) { m_onClose = cb; }
    bool learnOrUpgradeSelected();

    void handleEvent(const sf::Event& event, const sf::Vector2f& mousePos);
    void update(float dt);
    void render(sf::RenderWindow& window);
};

} // namespace win