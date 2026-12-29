// win/Gameplay/QuestSystem.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <memory>
#include <random>
#include <chrono>
#include <fstream>
#include <sstream>
#include <nlohmann/json.hpp>
#include <SimpleIni.h>

// Forward declaration pour AudioManager
namespace win {
    class AudioManager;
}

namespace win {
namespace Quest {

// =========================================================
// ÉNUMÉRATIONS
// =========================================================

enum class QuestState {
    Locked, Available, Active, Completed, Failed, Abandoned, Rewarded
};

enum class QuestType {
    Main, Side, Daily, Weekly, Event, Repeatable, Dynamic, Custom
};

enum class ObjectiveType {
    Collect, Reach, Timer, Talk, UseItem, Currency, Level, Score, Distance, Interact, Any,
    Kill, Damage, Heal, Combo, Headshot, Critical, Perfect, NoDamage,
    Craft, Cook, Upgrade, Merge,
    Win, Lose, Rank, HighScore, Lap, Position, Overtake, Drift, Boost,
    Puzzle, Hint, Mistake, TimePuzzle,
    Trade, Party, Assist, Compete,
    Deliver,
    Custom
};

enum class RewardType {
    Experience, Gold, Item, Skill, Reputation, Quest, Title, Achievement,
    StatBoost, Currency, Recipe, Key, Custom
};

enum class ConditionType {
    Level, QuestComplete, QuestActive, Reputation, HasItem, HasSkill,
    KillCount, TimeOfDay, Random, Faction, Class, Race, Gender, Stat,
    Gold, Party, Solo, Location, Custom,
    GameDay   // value = premier jour, value2 = dernier jour (0 : sans fin). Ajoute en fin : sauvegardes intactes.
};

// =========================================================
// STRUCTURES EXISTANTES
// =========================================================

struct QuestObjective {
    std::string id;
    ObjectiveType type = ObjectiveType::Collect;
    std::string target;
    int required = 1;
    int current = 0;
    std::string description;
    sf::Vector2f position;
    float radius = 100.f;
    bool optional = false;
    bool hidden = false;
    float timeLimit = 0.f;
    float timeRemaining = 0.f;

    std::function<void(int, int)> onProgress;
    std::function<void()> onComplete;
    std::function<bool()> customCheck;
    std::vector<QuestObjective> subObjectives;

    float getProgress() const { return required > 0 ? (float)current / required : 1.f; }
    bool isComplete() const { return current >= required; }

    nlohmann::json toJson() const;
    static QuestObjective fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& prefix) const;
    static QuestObjective fromIni(CSimpleIniA& ini, const std::string& prefix);
};

class QuestManager;

struct QuestCondition {
    ConditionType type = ConditionType::Level;
    std::string target;
    int value = 0;
    int value2 = 0;
    std::string strValue;
    std::function<bool()> customCheck;
    bool inverted = false;

    bool check() const;
    bool check(const QuestManager* manager) const;   // evalue vraiment la condition
    nlohmann::json toJson() const;
    static QuestCondition fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& prefix) const;
    static QuestCondition fromIni(CSimpleIniA& ini, const std::string& prefix);
};

struct QuestReward {
    RewardType type = RewardType::Experience;
    std::string target;
    int amount = 1;
    int minAmount = 1;
    int maxAmount = 1;
    bool random = false;
    float chance = 1.f;
    bool isChoice = false;
    std::vector<QuestReward> choices;
    std::function<void()> customReward;

    void give() const;
    nlohmann::json toJson() const;
    static QuestReward fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& prefix) const;
    static QuestReward fromIni(CSimpleIniA& ini, const std::string& prefix);
};

// =========================================================
// PRESETS (conservés)
// =========================================================

class QuestPresets {
public:
    static QuestObjective collect(std::string item, int count);
    static QuestObjective reach(sf::Vector2f pos, float radius = 50.f);
    static QuestObjective wait(float seconds);
    static QuestObjective talkTo(std::string npcId);
    static QuestObjective useItem(std::string itemId, int count = 1);
    static QuestObjective earnGold(int amount);
    static QuestObjective reachLevel(int level);
    static QuestObjective reachScore(int score);
    static QuestObjective travelDistance(float meters);
    static QuestObjective interact(std::string objectId, int count = 1);
    static QuestObjective any(std::string name, int count);
    static QuestObjective deliver(std::string itemId, std::string toNPC, int count = 1);

    static QuestReward giveXP(int amount);
    static QuestReward giveGold(int amount);
    static QuestReward giveItem(std::string itemId, int count = 1);
    static QuestReward unlockAchievement(std::string name);
    static QuestReward giveRandomItem(std::string itemId, int min, int max);

    static QuestCondition hasItem(std::string itemId, int count = 1);
    static QuestCondition hasLevel(int level);
    static QuestCondition hasGold(int amount);
    static QuestCondition randomChance(int percent);
};

// =========================================================
// CLASSE QUÊTE (conservée)
// =========================================================

class Quest {
private:
    std::string m_id;
    std::string m_name;
    std::string m_description;
    std::string m_objectiveText;
    QuestType m_type = QuestType::Side;
    QuestState m_state = QuestState::Locked;

    std::vector<QuestObjective> m_objectives;
    std::vector<QuestObjective> m_optionalObjectives;
    int m_currentObjectiveIndex = 0;

    std::vector<QuestCondition> m_prerequisites;
    std::vector<QuestCondition> m_completionConditions;
    std::vector<QuestCondition> m_failureConditions;

    std::vector<QuestReward> m_rewards;
    std::vector<QuestReward> m_bonusRewards;

    std::string m_giverNPC;
    std::string m_targetNPC;
    std::string m_completionNPC;

    float m_timeLimit = 0.f;
    float m_timeRemaining = 0.f;
    int m_priority = 0;
    int m_repeatCount = 0;
    int m_maxRepeat = 1;

    std::chrono::system_clock::time_point m_availableAfter;
    std::chrono::system_clock::time_point m_expiresAt;

    // Temps de JEU, en heures depuis le jour 1 a 00:00 (-1 : non utilise)
    double m_gameAvailableAfter = -1.0;
    double m_gameExpiresAt = -1.0;       // l'offre disparait apres cette heure
    float m_gameDuration = 0.f;          // delai accorde apres acceptation
    double m_gameDeadline = -1.0;        // echeance de la quete en cours
    bool m_generated = false;            // creee par un QuestBoard (pas de reset quotidien)

    std::function<void(Quest&)> m_onStart;
    std::function<void(Quest&)> m_onComplete;
    std::function<void(Quest&)> m_onFail;
    std::function<void(Quest&)> m_onAbandon;
    std::function<void(Quest&, const QuestObjective&)> m_onObjectiveUpdate;
    std::function<void(Quest&)> m_onProgress;

    std::string m_startSound;
    std::string m_completeSound;
    std::string m_failSound;
    std::string m_updateSound;

    std::unordered_map<std::string, std::any> m_customData;
    QuestManager* m_manager = nullptr;
    std::vector<QuestReward> m_pendingChoices;

    float m_lastAutoUpdate = 0.f;
    bool m_autoDetectionEnabled = true;

public:
    Quest() = default;
    void setManager(QuestManager* manager) { m_manager = manager; }
    const std::vector<QuestReward>& getPendingChoices() const { return m_pendingChoices; }   // choix de recompense : QuestManager::grantReward(choix)
    void setProgressByType(ObjectiveType type, int value);   // progression absolue
    void updatePosition(const sf::Vector2f& pos);            // objectifs Reach
    Quest(const std::string& id, const std::string& name);

    // Getters (conservés)
    const std::string& getId() const { return m_id; }
    const std::string& getName() const { return m_name; }
    const std::string& getDescription() const { return m_description; }
    const std::string& getGiverNPC() const { return m_giverNPC; }
    const std::string& getTargetNPC() const { return m_targetNPC; }
    const std::string& getCompletionNPC() const { return m_completionNPC; }
    QuestType getType() const { return m_type; }
    QuestState getState() const { return m_state; }
    int getPriority() const { return m_priority; }
    float getProgress() const;
    bool isComplete() const;
    bool isFailed() const { return m_state == QuestState::Failed; }
    bool isActive() const { return m_state == QuestState::Active; }
    bool isAvailable() const;

    // Setters (conservés)
    void setId(const std::string& id) { m_id = id; }
    void setName(const std::string& name) { m_name = name; }
    void setDescription(const std::string& desc) { m_description = desc; }
    void setState(QuestState state) { m_state = state; }
    void setType(QuestType type) { m_type = type; }
    void setPriority(int priority) { m_priority = priority; }
    void setGiverNPC(const std::string& npc) { m_giverNPC = npc; }
    void setTargetNPC(const std::string& npc) { m_targetNPC = npc; }
    void setCompletionNPC(const std::string& npc) { m_completionNPC = npc; }
    void setTimeLimit(float seconds) { m_timeLimit = seconds; m_timeRemaining = seconds; }
    void setAvailableAfter(const std::chrono::system_clock::time_point& time) { m_availableAfter = time; }
    void setExpiresAt(const std::chrono::system_clock::time_point& time) { m_expiresAt = time; }
    void setMaxRepeat(int max) { m_maxRepeat = max; }
    // Necessite QuestManager::setGameTime
    void setGameAvailableAfter(double gameHours) { m_gameAvailableAfter = gameHours; }
    void setGameExpiresAt(double gameHours) { m_gameExpiresAt = gameHours; }
    void setGameDuration(float gameHours) { m_gameDuration = gameHours; }
    void setGenerated(bool generated) { m_generated = generated; }
    bool isGenerated() const { return m_generated; }
    double getGameExpiresAt() const { return m_gameExpiresAt; }
    double getGameDeadline() const { return m_gameDeadline; }
    void setAutoDetectionEnabled(bool enabled) { m_autoDetectionEnabled = enabled; }

    // Sons (conservés)
    void setStartSound(const std::string& soundId) { m_startSound = soundId; }
    void setCompleteSound(const std::string& soundId) { m_completeSound = soundId; }
    void setFailSound(const std::string& soundId) { m_failSound = soundId; }
    void setUpdateSound(const std::string& soundId) { m_updateSound = soundId; }
    const std::string& getStartSound() const { return m_startSound; }
    const std::string& getCompleteSound() const { return m_completeSound; }
    const std::string& getFailSound() const { return m_failSound; }
    const std::string& getUpdateSound() const { return m_updateSound; }

    // Objectifs (conservés)
    Quest& addObjective(const QuestObjective& objective);
    Quest& addOptionalObjective(const QuestObjective& objective);
    Quest& addSubObjective(int objectiveIndex, const QuestObjective& subObjective);

    void updateObjective(const std::string& objectiveId, int amount = 1);
    void updateObjectiveByTarget(const std::string& target, int amount = 1);
    void updateObjectiveByType(ObjectiveType type, const std::string& target, int amount = 1);
    void updateAnyObjective(int amount = 1);
    void completeObjective(int index);
    void completeCurrentObjective();

    const std::vector<QuestObjective>& getObjectives() const { return m_objectives; }
    const std::vector<QuestObjective>& getOptionalObjectives() const { return m_optionalObjectives; }
    QuestObjective* getObjective(const std::string& id);
    QuestObjective* getCurrentObjective();
    int getCurrentObjectiveIndex() const { return m_currentObjectiveIndex; }

    // Conditions (conservées)
    Quest& addPrerequisite(const QuestCondition& condition);
    Quest& addCompletionCondition(const QuestCondition& condition);
    Quest& addFailureCondition(const QuestCondition& condition);

    bool checkPrerequisites() const;
    bool checkCompletionConditions() const;
    bool checkFailureConditions() const;

    // Récompenses (conservées)
    Quest& addReward(const QuestReward& reward);
    Quest& addBonusReward(const QuestReward& reward);
    void giveRewards();
    void giveBonusRewards();

    // Cycle de vie (conservé)
    void start();
    void update(float dt);
    void complete();
    void fail();
    void abandon();
    void reset();
    void repeat();

    // Callbacks (conservés)
    Quest& onStart(std::function<void(Quest&)> callback) { m_onStart = callback; return *this; }
    Quest& onComplete(std::function<void(Quest&)> callback) { m_onComplete = callback; return *this; }
    Quest& onFail(std::function<void(Quest&)> callback) { m_onFail = callback; return *this; }
    Quest& onAbandon(std::function<void(Quest&)> callback) { m_onAbandon = callback; return *this; }
    Quest& onObjectiveUpdate(std::function<void(Quest&, const QuestObjective&)> callback) { m_onObjectiveUpdate = callback; return *this; }
    Quest& onProgress(std::function<void(Quest&)> callback) { m_onProgress = callback; return *this; }

    // Données personnalisées (conservées)
    template<typename T>
    void setData(const std::string& key, const T& value) { m_customData[key] = value; }

    template<typename T>
    T getData(const std::string& key, const T& defaultValue = T{}) const {
        auto it = m_customData.find(key);
        if (it != m_customData.end()) {
            try { return std::any_cast<T>(it->second); }
            catch (...) {}
        }
        return defaultValue;
    }

    bool hasData(const std::string& key) const { return m_customData.find(key) != m_customData.end(); }

    void autoUpdate(float dt);

    // Sérialisation (conservée)
    nlohmann::json toJson() const;
    bool loadFromJson(const nlohmann::json& j);
    bool saveToJsonFile(const std::string& filePath) const;
    bool loadFromJsonFile(const std::string& filePath);

    void toIni(CSimpleIniA& ini, const std::string& section = "") const;
    bool loadFromIni(CSimpleIniA& ini, const std::string& section = "");
    bool saveToIniFile(const std::string& filePath) const;
    bool loadFromIniFile(const std::string& filePath);

    static Quest fromJson(const nlohmann::json& j);
    static Quest fromIni(CSimpleIniA& ini, const std::string& section);
};

// =========================================================
// QUEST MANAGER (avec NOUVELLES méthodes d'API directe)
// =========================================================

class QuestManager {
private:
    struct PlayerStats {
        int level = 1;
        int gold = 0;
        int score = 0;
        float distance = 0.f;
        std::unordered_map<std::string, int> reputation;
        std::unordered_map<std::string, int> killCount;
        std::unordered_map<std::string, int> itemCount;
        std::unordered_map<std::string, int> interactCount;
        std::unordered_map<std::string, bool> skills;
        std::unordered_map<std::string, int> customStats;
        std::string faction;
        std::string playerClass;
        std::string race;
        bool inParty = false;
        sf::Vector2f position;
    };

    std::unordered_map<std::string, std::unique_ptr<Quest>> m_quests;
    std::vector<Quest*> m_activeQuests;
    std::vector<Quest*> m_completedQuests;
    std::vector<Quest*> m_availableQuests;
    std::vector<Quest*> m_failedQuests;

    std::unordered_map<std::string, std::vector<Quest*>> m_questsByGiver;
    std::unordered_map<QuestType, std::vector<Quest*>> m_questsByType;

    PlayerStats m_playerStats;

    win::AudioManager* m_audio = nullptr;

    std::function<void(Quest&)> m_onQuestStarted;
    std::function<void(Quest&)> m_onQuestCompleted;
    std::function<void(Quest&)> m_onQuestFailed;
    std::function<void(Quest&)> m_onQuestAbandoned;
    std::function<void(Quest&, const QuestObjective&)> m_onObjectiveUpdated;
    std::function<void(Quest&)> m_onQuestProgress;

    float m_autoScanTimer = 0.f;
    float m_autoScanInterval = 1.f;

    std::mt19937 m_rng;

    void scanAvailableQuests();
    void resetQuestsOfType(QuestType type);
    void updateQuestStates();
    void sortActiveQuests();
    void syncQuestState(Quest* quest);
    void rebuildStateLists();
    float m_distanceRemainder = 0.f;
    float m_timeOfDay = 12.f;
    int m_gameDay = 1;
    bool m_hasGameTime = false;
    std::function<bool(const QuestReward&, int)> m_rewardHandler;
    std::function<bool(ConditionType, const std::string&, int&)> m_valueProvider;
    void playSound(const std::string& soundId, float volume = 0.6f);

public:
    QuestManager();
    ~QuestManager();

    void setAudioManager(win::AudioManager& audio) { m_audio = &audio; }
    // handler(recompense, quantite) -> true si TU as donne la recompense (XP, or, objet...).
    // Reputation, competence et quete suivante sont gerees ici dans tous les cas.
    void setRewardHandler(std::function<bool(const QuestReward&, int)> handler) { m_rewardHandler = std::move(handler); }
    // Optionnel : donne la vraie valeur du jeu (ex. HasItem -> quantite dans ton Inventory). false = stats internes.
    void setValueProvider(std::function<bool(ConditionType, const std::string&, int&)> provider) { m_valueProvider = std::move(provider); }
    void setTimeOfDay(float hour) { m_timeOfDay = hour; }
    // Heure du jeu (ex. GameClock day()/hour()). Au changement de jour : reset des quotidiennes,
    // et des hebdomadaires tous les 7 jours. Le premier appel ne fait qu'initialiser.
    void setGameTime(int day, float hour);
    bool hasGameTime() const { return m_hasGameTime; }
    int getGameDay() const { return m_gameDay; }
    double getGameHours() const { return (m_gameDay - 1) * 24.0 + m_timeOfDay; }
    bool evaluateCondition(const QuestCondition& condition) const;
    void grantReward(const QuestReward& reward);
    void notifyItemUsed(const std::string& itemId, int amount = 1);
    void notifyItemDelivered(const std::string& itemId, int amount = 1);

    // =========================================================
    // MÉTHODES EXISTANTES (conservées)
    // =========================================================
    void registerQuest(std::unique_ptr<Quest> quest);
    void registerQuest(const Quest& quest);
    void unregisterQuest(const std::string& id);
    Quest* getQuest(const std::string& id);
    const Quest* getQuestConst(const std::string& id) const;
    bool hasQuest(const std::string& id) const;
    void clearQuests();

    const std::vector<Quest*>& getActiveQuests() const { return m_activeQuests; }
    const std::vector<Quest*>& getCompletedQuests() const { return m_completedQuests; }
    const std::vector<Quest*>& getAvailableQuests() const { return m_availableQuests; }
    const std::vector<Quest*>& getFailedQuests() const { return m_failedQuests; }
    std::vector<Quest*> getQuestsByGiver(const std::string& npcId);
    std::vector<Quest*> getQuestsByType(QuestType type);
    std::vector<Quest*> getQuestsByState(QuestState state);

    bool startQuest(const std::string& id);
    bool completeQuest(const std::string& id);
    bool failQuest(const std::string& id);
    bool abandonQuest(const std::string& id);
    void updateObjective(const std::string& questId, const std::string& objectiveId, int amount = 1);
    void updateObjectiveByTarget(const std::string& target, int amount = 1);
    void updateObjectiveByType(ObjectiveType type, const std::string& target, int amount = 1);
    void updateAnyObjective(int amount = 1);

    std::vector<Quest*> getQuestsFromNPC(const std::string& npcId);
    void talkToNPC(const std::string& npcId);
    bool canTurnInQuest(const std::string& questId, const std::string& npcId);
    void turnInQuest(const std::string& questId, const std::string& npcId);

    void setPlayerLevel(int level);
    void addPlayerGold(int amount);
    void addPlayerScore(int amount);
    void addPlayerDistance(float meters);
    void addReputation(const std::string& faction, int amount);
    void addKillCount(const std::string& enemyType, int amount = 1);
    void addItemCount(const std::string& itemId, int amount = 1);
    void addInteractCount(const std::string& objectId, int amount = 1);
    void removeItemCount(const std::string& itemId, int amount = 1);
    void learnSkill(const std::string& skillId);
    void addCustomStat(const std::string& statName, int amount = 1);
    void setPlayerFaction(const std::string& faction);
    void setPlayerClass(const std::string& playerClass);
    void setPlayerRace(const std::string& race);
    void setPlayerPosition(const sf::Vector2f& pos);
    void setInParty(bool inParty);

    int getReputation(const std::string& faction) const;
    int getPlayerLevel() const { return m_playerStats.level; }
    int getPlayerGold() const { return m_playerStats.gold; }
    int getKillCount(const std::string& enemyType) const;
    int getItemCount(const std::string& itemId) const;
    int getInteractCount(const std::string& objectId) const;
    int getCustomStat(const std::string& statName) const;
    bool hasSkill(const std::string& skillId) const;

    Quest* generateKillQuest(const std::string& enemyType, int count, const sf::Vector2f& area = {0,0});
    Quest* generateCollectQuest(const std::string& itemId, int count);
    Quest* generateDeliveryQuest(const std::string& fromNPC, const std::string& toNPC);
    Quest* generateEscortQuest(const std::string& npcId, const sf::Vector2f& destination);
    Quest* generateCustomQuest(const std::string& id, const std::string& name, std::function<void(Quest&)> builder);

    void resetDailyQuests();
    void resetWeeklyQuests();
    bool canStartDaily(const std::string& questId) const;
    bool canStartWeekly(const std::string& questId) const;

    bool saveToFile(const std::string& filePath);
    bool loadFromFile(const std::string& filePath);
    bool savePlayerProgress(const std::string& filePath);
    bool loadPlayerProgress(const std::string& filePath);
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);

    bool saveToIniFile(const std::string& filePath);
    bool loadFromIniFile(const std::string& filePath);
    bool savePlayerProgressToIni(const std::string& filePath);
    bool loadPlayerProgressFromIni(const std::string& filePath);
    void toIni(CSimpleIniA& ini) const;
    void fromIni(CSimpleIniA& ini);

    std::string exportToJsonString() const;
    bool importFromJsonString(const std::string& jsonString);
    std::string exportToIniString() const;
    bool importFromIniString(const std::string& iniString);
    bool exportToFile(const std::string& filePath);
    bool importFromFile(const std::string& filePath);

    void update(float dt);
    void autoUpdate(float dt);

    void setOnQuestStarted(std::function<void(Quest&)> cb) { m_onQuestStarted = cb; }
    void setOnQuestCompleted(std::function<void(Quest&)> cb) { m_onQuestCompleted = cb; }
    void setOnQuestFailed(std::function<void(Quest&)> cb) { m_onQuestFailed = cb; }
    void setOnQuestAbandoned(std::function<void(Quest&)> cb) { m_onQuestAbandoned = cb; }
    void setOnObjectiveUpdated(std::function<void(Quest&, const QuestObjective&)> cb) { m_onObjectiveUpdated = cb; }
    void setOnQuestProgress(std::function<void(Quest&)> cb) { m_onQuestProgress = cb; }

    size_t getActiveCount() const { return m_activeQuests.size(); }
    size_t getCompletedCount() const { return m_completedQuests.size(); }
    size_t getAvailableCount() const { return m_availableQuests.size(); }
    size_t getTotalCount() const { return m_quests.size(); }
    void printQuestLog() const;
    void resetAll();

    // =========================================================
    // NOUVELLES MÉTHODES D'API DIRECTE (AJOUTÉES)
    // =========================================================

    // Création/Suppression
    void createQuest(const std::string& id, const std::string& name);
    void deleteQuest(const std::string& id);

    // Configuration de base
    void setQuestDescription(const std::string& questId, const std::string& description);
    void setQuestType(const std::string& questId, QuestType type);
    void setQuestPriority(const std::string& questId, int priority);
    void setQuestTimeLimit(const std::string& questId, float seconds);
    void setQuestMaxRepeat(const std::string& questId, int maxRepeat);
    void setQuestAutoDetection(const std::string& questId, bool enabled);

    // NPCS
    void setQuestGiver(const std::string& questId, const std::string& npcId);
    void setQuestTargetNPC(const std::string& questId, const std::string& npcId);
    void setQuestCompletionNPC(const std::string& questId, const std::string& npcId);

    // Objectifs (versions simplifiées)
    void addObjective(const std::string& questId, ObjectiveType type, const std::string& target, int required);
    void addObjective(const std::string& questId, const QuestObjective& objective);
    void addOptionalObjective(const std::string& questId, ObjectiveType type, const std::string& target, int required);
    void addReachObjective(const std::string& questId, const sf::Vector2f& position, float radius = 50.f);
    void addTalkObjective(const std::string& questId, const std::string& npcId);
    void addCollectObjective(const std::string& questId, const std::string& itemId, int count);
    void addKillObjective(const std::string& questId, const std::string& enemyType, int count);
    void addDeliverObjective(const std::string& questId, const std::string& itemId, const std::string& toNPC, int count);
    void addTimerObjective(const std::string& questId, float seconds);
    void addUseItemObjective(const std::string& questId, const std::string& itemId, int count);
    void addInteractObjective(const std::string& questId, const std::string& objectId, int count);
    void addDistanceObjective(const std::string& questId, float meters);

    // Récompenses (versions simplifiées)
    void addReward(const std::string& questId, RewardType type, const std::string& target, int amount);
    void addRewardXP(const std::string& questId, int amount);
    void addRewardGold(const std::string& questId, int amount);
    void addRewardItem(const std::string& questId, const std::string& itemId, int count = 1);
    void addRewardSkill(const std::string& questId, const std::string& skillId);
    void addRewardQuest(const std::string& questId, const std::string& nextQuestId);
    void addRewardReputation(const std::string& questId, const std::string& faction, int amount);
    void addRewardRandomItem(const std::string& questId, const std::string& itemId, int minCount, int maxCount);
    void addRewardChoice(const std::string& questId, const std::vector<QuestReward>& choices);

    // Conditions (prérequis)
    void addPrerequisite(const std::string& questId, ConditionType type, const std::string& target, int value);
    void addPrerequisiteLevel(const std::string& questId, int level);
    void addPrerequisiteQuest(const std::string& questId, const std::string& requiredQuestId);
    void addPrerequisiteItem(const std::string& questId, const std::string& itemId, int count = 1);
    void addPrerequisiteSkill(const std::string& questId, const std::string& skillId);
    void addPrerequisiteReputation(const std::string& questId, const std::string& faction, int amount);
    void addPrerequisiteGold(const std::string& questId, int amount);
    void addPrerequisiteClass(const std::string& questId, const std::string& className);
    void addPrerequisiteRace(const std::string& questId, const std::string& race);
    void addPrerequisiteFaction(const std::string& questId, const std::string& faction);
    void addPrerequisiteStat(const std::string& questId, const std::string& statName, int value);
    void addPrerequisiteKillCount(const std::string& questId, const std::string& enemyType, int count);

    // Conditions d'échec
    void addFailureCondition(const std::string& questId, ConditionType type, const std::string& target, int value);

    // Sons
    void setQuestStartSound(const std::string& questId, const std::string& soundId);
    void setQuestCompleteSound(const std::string& questId, const std::string& soundId);
    void setQuestFailSound(const std::string& questId, const std::string& soundId);
    void setQuestUpdateSound(const std::string& questId, const std::string& soundId);

    // Callbacks
    void onQuestStart(const std::string& questId, std::function<void(Quest&)> callback);
    void onQuestComplete(const std::string& questId, std::function<void(Quest&)> callback);
    void onQuestFail(const std::string& questId, std::function<void(Quest&)> callback);
    void onQuestAbandon(const std::string& questId, std::function<void(Quest&)> callback);
    void onQuestProgress(const std::string& questId, std::function<void(Quest&)> callback);
    void onObjectiveUpdate(const std::string& questId, std::function<void(Quest&, const QuestObjective&)> callback);

    // Actions directes
    void startQuestNow(const std::string& questId);
    void completeQuestNow(const std::string& questId);
    void failQuestNow(const std::string& questId);
    void abandonQuestNow(const std::string& questId);

    // Vérifications
    bool isQuestActive(const std::string& questId) const;
    bool isQuestCompleted(const std::string& questId) const;
    bool isQuestAvailable(const std::string& questId) const;
    bool isQuestFailed(const std::string& questId) const;
    bool isQuestLocked(const std::string& questId) const;
};

// =========================================================
// QUEST VIEWER (conservé)
// =========================================================

class QuestViewer {
private:
    QuestManager* m_manager = nullptr;
    sf::Font m_font;
    sf::RectangleShape m_panel;
    sf::RectangleShape m_selectedPanel;
    sf::Text m_titleText;
    sf::Text m_descriptionText;
    sf::Text m_objectiveText;
    sf::Text m_rewardText;
    sf::Text m_progressText;
    sf::Text m_statusText;

    std::vector<Quest*> m_displayedQuests;
    int m_selectedIndex = -1;
    bool m_visible = false;
    bool m_showCompleted = false;
    sf::Vector2f m_position = {100.f, 100.f};
    sf::Vector2f m_size = {400.f, 600.f};

    std::string m_searchFilter;
    QuestType m_typeFilter = QuestType::Side;
    bool m_filterByType = false;

    void updateLayout();
    void updateSelected();
    void updateTexts();
    std::string getObjectiveText(const QuestObjective& obj) const;
    std::string getStateString(QuestState state) const;

public:
    QuestViewer();
    ~QuestViewer() = default;

    void setManager(QuestManager& manager);
    void setFont(const sf::Font& font);
    void setPosition(const sf::Vector2f& pos);
    void setSize(const sf::Vector2f& size);

    void show();
    void hide();
    void toggle();
    bool isVisible() const { return m_visible; }

    void setShowCompleted(bool show);
    void setSearchFilter(const std::string& filter);
    void setTypeFilter(QuestType type);
    void clearTypeFilter();

    void refreshList();
    void selectNext();
    void selectPrevious();
    void selectQuest(int index);
    Quest* getSelectedQuest() const;

    void handleEvent(const sf::Event& event, const sf::Vector2f& mousePos);
    void update(float dt);
    void render(sf::RenderWindow& window);
};

} // namespace Quest
} // namespace win