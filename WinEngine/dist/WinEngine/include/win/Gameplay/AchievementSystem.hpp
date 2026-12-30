// win/Gameplay/AchievementSystem.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <memory>
#include <chrono>
#include <random>
#include <fstream>
#include <nlohmann/json.hpp>
#include <SimpleIni.h>

// Forward declarations
namespace win {
    class AudioManager;
    class EventBus;
    namespace Quest { class QuestManager; }
    namespace Inventory { class Inventory; }
}

namespace win {
namespace Achievement {

// =========================================================
// ÉNUMÉRATIONS
// =========================================================
enum class AchievementType {
    Incremental, Threshold, Discovery, Completion,
    KillCount, DamageDealt, DamageTaken, Combo, PerfectBattle, CriticalHit, OneShot,
    Distance, Locations, Collectibles,
    Level, Quest, Crafting,
    Multiplayer, Trading,
    Seasonal, TimeBased, Random,
    Score,
    Custom
};

enum class AchievementRarity {
    Common, Uncommon, Rare, Epic, Legendary, Mythic
};

enum class AchievementState {
    Locked, Unlocked, Claimed, Hidden
};

enum class AchievementTrigger {
    OnUpdate, OnEvent, OnDemand, OnInterval
};

// =========================================================
// RÉCOMPENSES
// =========================================================
struct AchievementReward {
    enum class RewardType {
        None, Experience, Gold, Item, Title, StatBoost, Skill, Quest, Cosmetic, Currency, LootBox, Custom
    };
    RewardType type = RewardType::None;
    std::string target;
    int amount = 1;
    int minAmount = 1;
    int maxAmount = 1;
    bool random = false;
    float chance = 1.0f;
    bool isChoice = false;
    std::vector<AchievementReward> choices;
    std::function<void()> customReward;

    void give() const;
    nlohmann::json toJson() const;
    static AchievementReward fromJson(const nlohmann::json& j);
};

// =========================================================
// CONDITIONS
// =========================================================
struct AchievementCondition {
    AchievementType type = AchievementType::Incremental;
    std::string target;
    int required = 1;
    int current = 0;
    std::string comparison = ">=";
    bool inverted = false;

    enum class Logic { And, Or, Xor, Not };
    Logic logic = Logic::And;
    std::vector<AchievementCondition> subConditions;
    std::function<bool()> customCheck;

    bool check(bool rollRandom = false) const;   // Random : tire seulement si rollRandom
    float getProgress() const;
    nlohmann::json toJson() const;
    static AchievementCondition fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& prefix) const;
    static AchievementCondition fromIni(CSimpleIniA& ini, const std::string& prefix);
};

// =========================================================
// STATISTIQUES JOUEUR
// =========================================================
struct PlayerStatistics {
    int totalKills = 0;
    int totalDeaths = 0;
    int totalDamageDealt = 0;
    int totalDamageTaken = 0;
    int maxDamageHit = 0;
    int criticalHits = 0;
    int perfectBattles = 0;
    int combosMax = 0;
    int oneShotKills = 0;
    int score = 0;

    std::unordered_map<std::string, int> killsByEnemy;
    std::unordered_map<std::string, int> damageByEnemy;

    float totalDistance = 0.f;
    int locationsDiscovered = 0;
    int secretsFound = 0;
    int chestsOpened = 0;

    int currentLevel = 1;
    int totalXP = 0;
    int questsCompleted = 0;
    int questsFailed = 0;
    int itemsCrafted = 0;
    int itemsUsed = 0;

    int uniqueItemsCollected = 0;
    int totalItemsCollected = 0;
    int goldEarned = 0;
    int goldSpent = 0;

    int friendsAdded = 0;
    int tradesCompleted = 0;
    int multiplayerMatches = 0;

    float playTimeHours = 0.f;
    std::chrono::system_clock::time_point firstPlayed;
    std::chrono::system_clock::time_point lastPlayed;

    std::unordered_map<std::string, int> customStats;

    void reset();
    void save(nlohmann::json& j) const;
    void load(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    void fromIni(CSimpleIniA& ini, const std::string& section);
};

// =========================================================
// ACHIEVEMENT
// =========================================================
class AchievementManager;

class Achievement {
    friend class AchievementManager;
private:
    AchievementManager* m_manager = nullptr;
    std::vector<AchievementReward> m_pendingChoices;
    void grant(const AchievementReward& r, int amount);
    std::string m_id;
    std::string m_name;
    std::string m_description;
    std::string m_flavorText;
    AchievementType m_type = AchievementType::Incremental;
    AchievementRarity m_rarity = AchievementRarity::Common;
    AchievementState m_state = AchievementState::Locked;
    AchievementTrigger m_trigger = AchievementTrigger::OnEvent;

    std::vector<AchievementCondition> m_conditions;
    std::vector<AchievementReward> m_rewards;
    std::vector<AchievementReward> m_bonusRewards;

    std::string m_iconId;
    sf::Color m_iconColor = sf::Color::White;
    std::string m_soundUnlock;
    std::string m_soundClaim;

    float m_progress = 0.f;
    std::chrono::system_clock::time_point m_unlockTime;
    std::chrono::system_clock::time_point m_claimTime;

    float m_timeLimit = 0.f;
    std::chrono::system_clock::time_point m_availableAfter;
    std::chrono::system_clock::time_point m_expiresAt;
    bool m_seasonal = false;
    int m_seasonId = 0;

    std::function<void(Achievement&)> m_onProgress;
    std::function<void(Achievement&)> m_onUnlock;
    std::function<void(Achievement&)> m_onClaim;

    std::string m_progressSound;

public:
    Achievement() = default;
    Achievement(const std::string& id, const std::string& name);

    // Getters
    const std::string& getId() const { return m_id; }
    const std::string& getName() const { return m_name; }
    const std::string& getDescription() const { return m_description; }
    const std::string& getFlavorText() const { return m_flavorText; }
    AchievementType getType() const { return m_type; }
    AchievementRarity getRarity() const { return m_rarity; }
    AchievementState getState() const { return m_state; }
    float getProgress() const { return m_progress; }
    const std::string& getIconId() const { return m_iconId; }
    sf::Color getIconColor() const { return m_iconColor; }
    bool isUnlocked() const { return m_state == AchievementState::Unlocked || m_state == AchievementState::Claimed; }
    bool isClaimed() const { return m_state == AchievementState::Claimed; }
    bool isHidden() const { return m_state == AchievementState::Hidden; }
    bool isAvailable() const;
    const std::string& getSoundUnlock() const { return m_soundUnlock; }
    const std::string& getSoundClaim() const { return m_soundClaim; }

    // Setters avec chaînage
    Achievement& setId(const std::string& id) { m_id = id; return *this; }
    Achievement& setName(const std::string& name) { m_name = name; return *this; }
    Achievement& setDescription(const std::string& desc) { m_description = desc; return *this; }
    Achievement& setFlavorText(const std::string& text) { m_flavorText = text; return *this; }
    Achievement& setType(AchievementType type) { m_type = type; return *this; }
    Achievement& setRarity(AchievementRarity rarity) { m_rarity = rarity; return *this; }
    Achievement& setTrigger(AchievementTrigger trigger) { m_trigger = trigger; return *this; }
    Achievement& setIcon(const std::string& iconId, const sf::Color& color = sf::Color::White) { m_iconId = iconId; m_iconColor = color; return *this; }
    Achievement& setTimeLimit(float seconds) { m_timeLimit = seconds; return *this; }
    Achievement& setAvailableAfter(const std::chrono::system_clock::time_point& time) { m_availableAfter = time; return *this; }
    Achievement& setExpiresAt(const std::chrono::system_clock::time_point& time) { m_expiresAt = time; return *this; }
    Achievement& setSeasonal(int seasonId) { m_seasonal = true; m_seasonId = seasonId; return *this; }
    Achievement& setSoundUnlock(const std::string& soundId) { m_soundUnlock = soundId; return *this; }
    Achievement& setSoundClaim(const std::string& soundId) { m_soundClaim = soundId; return *this; }
    Achievement& setProgressSound(const std::string& soundId) { m_progressSound = soundId; return *this; }

    // Ajout de conditions et récompenses
    Achievement& addCondition(const AchievementCondition& condition);
    Achievement& addConditions(const std::vector<AchievementCondition>& conditions);
    Achievement& addReward(const AchievementReward& reward);
    Achievement& addBonusReward(const AchievementReward& reward);
    Achievement& addKillCondition(const std::string& enemyType, int count);
    Achievement& addLevelCondition(int level);
    Achievement& addQuestCondition(int count);
    Achievement& addCraftCondition(int count);
    Achievement& addDistanceCondition(float meters);
    Achievement& addCollectCondition(const std::string& itemId, int count);
    Achievement& addComboCondition(int combo);
    Achievement& addScoreCondition(int score);
    Achievement& addCustomCondition(std::function<bool()> check);
    Achievement& addXPReward(int amount);
    Achievement& addGoldReward(int amount);
    Achievement& addItemReward(const std::string& itemId, int count = 1);
    Achievement& addSkillReward(const std::string& skillId);
    Achievement& addTitleReward(const std::string& title);
    Achievement& addCustomReward(std::function<void()> callback);

    void giveRewards();
    void giveBonusRewards();
    void updateProgress(int amount = 1, const std::string& target = "");
    void updateProgressByType(AchievementType type, const std::string& target, int amount = 1);
    void setProgress(float progress);
    void checkCompletion(bool rollRandom = false);
    bool applyEvent(AchievementType type, const std::string& target, int amount, bool absolute = false);
    bool hasConditionOfType(AchievementType type) const;
    std::vector<AchievementCondition>& getConditions() { return m_conditions; }
    const std::vector<AchievementReward>& getPendingChoices() const { return m_pendingChoices; }
    void restoreState(const nlohmann::json& j);
    void restoreStateFromIni(CSimpleIniA& ini, const std::string& section);
    void unlock();
    void claim();
    void reset();
    void hide();
    void reveal();

    // Callbacks
    Achievement& onProgress(std::function<void(Achievement&)> callback) { m_onProgress = callback; return *this; }
    Achievement& onUnlock(std::function<void(Achievement&)> callback) { m_onUnlock = callback; return *this; }
    Achievement& onClaim(std::function<void(Achievement&)> callback) { m_onClaim = callback; return *this; }

    // Sérialisation
    nlohmann::json toJson() const;
    bool loadFromJson(const nlohmann::json& j);
    bool saveToFile(const std::string& filePath) const;
    bool loadFromFile(const std::string& filePath);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    bool loadFromIni(CSimpleIniA& ini, const std::string& section);
    static Achievement fromJson(const nlohmann::json& j);
    static Achievement fromIni(CSimpleIniA& ini, const std::string& section);
};

// =========================================================
// PRESETS D'ACHIEVEMENTS
// =========================================================
class AchievementPresets {
public:
    static Achievement createKillAchievement(const std::string& enemyType, int count);
    static Achievement createLevelAchievement(int level);
    static Achievement createQuestAchievement(int count);
    static Achievement createCraftAchievement(int count);
    static Achievement createExploreAchievement(float distance);
    static Achievement createCollectAchievement(const std::string& itemId, int count);
    static Achievement createPerfectBattleAchievement();
    static Achievement createComboAchievement(int combo);
    static Achievement createSpeedrunAchievement(float seconds, const std::string& level);
    static Achievement createSecretAchievement(const std::string& name, const std::string& description);
    static Achievement createSeasonalAchievement(const std::string& eventName, int seasonId);
    static Achievement createRngAchievement(float chance, const std::string& name);
    static Achievement createScoreAchievement(int score);
};

// =========================================================
// ACHIEVEMENT MANAGER
// =========================================================
class AchievementManager {
    friend class Achievement;
private:
    std::function<bool(const Achievement&, const AchievementReward&, int)> m_rewardHandler;
    std::vector<std::string> m_titles;
    unsigned m_generation = 0;   // change quand les succes ou leur etat changent
    float m_distFrac = 0.f;
    void dispatch(AchievementType type, const std::string& target, int amount, bool absolute = false);
    void grantReward(const Achievement& source, const AchievementReward& r, int amount);
    void syncFromStats(Achievement& a);
    std::unordered_map<std::string, std::unique_ptr<Achievement>> m_achievements;
    std::vector<Achievement*> m_unlockedAchievements;
    std::vector<Achievement*> m_recentUnlocks;
    std::vector<Achievement*> m_hiddenAchievements;
    PlayerStatistics m_stats;

    win::AudioManager* m_audio = nullptr;
    win::EventBus* m_eventBus = nullptr;
    win::Quest::QuestManager* m_questManager = nullptr;
    win::Inventory::Inventory* m_inventory = nullptr;

    struct Notification {
        Achievement* achievement;
        float displayTime = 0.f;
        float duration = 3.f;
    };
    std::vector<Notification> m_notifications;
    bool m_showNotifications = true;
    float m_notificationDuration = 3.f;

    std::function<void(Achievement&)> m_onAchievementUnlocked;
    std::function<void(Achievement&)> m_onAchievementClaimed;
    std::function<void(float, const std::string&)> m_onProgress;
    std::function<void(const PlayerStatistics&)> m_onStatsUpdated;

    float m_autoScanTimer = 0.f;
    float m_autoScanInterval = 1.f;
    bool m_autoCheckEnabled = true;

    std::string m_savePath;
    bool m_autoSave = true;
    float m_autoSaveTimer = 0.f;
    float m_autoSaveInterval = 60.f;

    std::mt19937 m_rng;

    void scanAchievements();
    void checkAchievementsByType(AchievementType type, const std::string& target, int amount);
    void updateProgress(const std::string& achievementId, int amount = 1, const std::string& target = "");
    void playSound(const std::string& soundId, float volume = 0.6f);
    void autoSaveCheck(float dt);
    void notifyAchievement(Achievement* achievement);

public:
    AchievementManager();
    ~AchievementManager();

    // handler(succès, récompense, quantité) -> true si TU l'as donnée. Sinon : or/objets -> Inventory,
    // compétence/quête -> QuestManager, titre -> getTitles(), XP -> stats.
    void setRewardHandler(std::function<bool(const Achievement&, const AchievementReward&, int)> h) { m_rewardHandler = std::move(h); }
    const std::vector<std::string>& getTitles() const { return m_titles; }
    unsigned generation() const { return m_generation; }
    bool chooseReward(const std::string& achievementId, int index);
    void rollRandomAchievements();      // tire les succès "Random" (fin de combat, coffre...)
    void syncAllFromStats();            // aligne les conditions sur les statistiques
    bool resetAchievement(const std::string& id);
    void setAudioManager(win::AudioManager& audio) { m_audio = &audio; }
    void setEventBus(win::EventBus& bus) { m_eventBus = &bus; }
    void setQuestManager(win::Quest::QuestManager& qm) { m_questManager = &qm; }
    void setInventory(win::Inventory::Inventory& inv) { m_inventory = &inv; }
    void setSavePath(const std::string& path) { m_savePath = path; }
    void setAutoSave(bool enabled, float interval = 60.f) { m_autoSave = enabled; m_autoSaveInterval = interval; }
    void setAutoCheck(bool enabled) { m_autoCheckEnabled = enabled; }
    void setShowNotifications(bool show) { m_showNotifications = show; }
    void setNotificationDuration(float duration) { m_notificationDuration = duration; }

    void registerAchievement(std::unique_ptr<Achievement> achievement);
    void registerAchievement(const Achievement& achievement);
    void unregisterAchievement(const std::string& id);
    Achievement* getAchievement(const std::string& id);
    const Achievement* getAchievementConst(const std::string& id) const;
    bool hasAchievement(const std::string& id) const;
    void clearAchievements();

    const std::vector<Achievement*>& getUnlockedAchievements() const { return m_unlockedAchievements; }
    std::vector<Achievement*> getAchievementsByRarity(AchievementRarity rarity) const;
    std::vector<Achievement*> getAchievementsByType(AchievementType type) const;
    std::vector<Achievement*> getAchievementsByState(AchievementState state) const;
    std::vector<Achievement*> getRecentUnlocks(int count = 5) const;

    // Mise à jour automatique
    void onKill(const std::string& enemyType, int amount = 1);
    void onDeath();
    void onDamageDealt(int amount, const std::string& targetType = "");
    void onDamageTaken(int amount, const std::string& sourceType = "");
    void onCriticalHit(int damage);
    void onPerfectBattle();
    void onCombo(int comboCount);
    void onOneShotKill(const std::string& enemyType);
    void onScore(int points);
    void onDistanceTraveled(float meters);
    void onLocationDiscovered(const std::string& locationId);
    void onSecretFound();
    void onChestOpened();
    void onLevelUp(int newLevel);
    void onXPGained(int amount);
    void onQuestCompleted(const std::string& questId);
    void onQuestFailed(const std::string& questId);
    void onItemCrafted(const std::string& recipeId);
    void onItemUsed(const std::string& itemId, int count = 1);
    void onItemCollected(const std::string& itemId, int count = 1);
    void onGoldEarned(int amount);
    void onGoldSpent(int amount);
    void onFriendAdded();
    void onTradeCompleted();
    void onMultiplayerMatch();
    void updatePlayTime(float dt);
    void onCustomEvent(const std::string& eventName, int amount = 1);
    void incrementCustomStat(const std::string& statName, int amount = 1);

    // Manuel
    bool unlockAchievement(const std::string& id);
    bool claimAchievement(const std::string& id);
    void checkAllAchievements();
    void updateProgressForAll(const std::string& target, int amount = 1);

    // Statistiques joueur
    PlayerStatistics& getStats() { return m_stats; }
    const PlayerStatistics& getStats() const { return m_stats; }
    void resetStats();
    int getStat(const std::string& statName) const;
    void setStat(const std::string& statName, int value);

    // Génération automatique
    Achievement* generateKillAchievement(const std::string& enemyType, int count);
    Achievement* generateDiscoveryAchievement(const std::string& locationId);
    Achievement* generateGrindAchievement(const std::string& action, int count);
    Achievement* generateRandomAchievement(AchievementRarity rarity);

    // Notifications
    void clearNotifications();
    void updateNotifications(float dt);
    bool hasNotifications() const { return !m_notifications.empty(); }
    const Notification& getNextNotification() const;

    // Sauvegarde
    bool save();
    bool load();
    bool saveToFile(const std::string& filePath);
    bool loadFromFile(const std::string& filePath);
    bool saveStats(const std::string& filePath);
    bool loadStats(const std::string& filePath);
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
    bool saveToIniFile(const std::string& filePath);
    bool loadFromIniFile(const std::string& filePath);
    void toIni(CSimpleIniA& ini) const;
    void fromIni(CSimpleIniA& ini);
    std::string exportToJsonString() const;
    bool importFromJsonString(const std::string& jsonString);

    void update(float dt);
    void updateAutoScan(float dt);

    void setOnAchievementUnlocked(std::function<void(Achievement&)> cb) { m_onAchievementUnlocked = cb; }
    void setOnAchievementClaimed(std::function<void(Achievement&)> cb) { m_onAchievementClaimed = cb; }
    void setOnProgress(std::function<void(float, const std::string&)> cb) { m_onProgress = cb; }
    void setOnStatsUpdated(std::function<void(const PlayerStatistics&)> cb) { m_onStatsUpdated = cb; }

    size_t getTotalCount() const { return m_achievements.size(); }
    size_t getUnlockedCount() const;
    size_t getClaimedCount() const;
    size_t getHiddenCount() const;
    float getCompletionPercentage() const;
    void printStats() const;
    void resetAll();
};

// =========================================================
// ACHIEVEMENT VIEWER
// =========================================================
class AchievementViewer {
    unsigned m_seenGeneration = 0;
    bool isStale() const;   // la liste affichee pointe peut-etre sur des succes supprimes

private:
    AchievementManager* m_manager = nullptr;
    sf::Font m_font;
    sf::RectangleShape m_panel;
    sf::RectangleShape m_selectedPanel;
    sf::Text m_titleText;
    sf::Text m_descriptionText;
    sf::Text m_progressText;
    sf::Text m_rarityText;
    sf::Text m_rewardText;
    sf::Text m_statusText;

    std::vector<Achievement*> m_displayedAchievements;
    int m_selectedIndex = -1;
    bool m_visible = false;
    bool m_showLocked = true;
    bool m_showClaimed = true;
    sf::Vector2f m_position = {100.f, 100.f};
    sf::Vector2f m_size = {400.f, 600.f};

    AchievementRarity m_rarityFilter = AchievementRarity::Common;
    bool m_filterByRarity = false;
    std::string m_searchFilter;

    void updateLayout();
    void updateSelected();
    void updateTexts();
    sf::Color getRarityColor(AchievementRarity rarity) const;
    std::string getRarityName(AchievementRarity rarity) const;
    std::string getStateString(AchievementState state) const;

public:
    AchievementViewer();
    ~AchievementViewer() = default;

    void setManager(AchievementManager& manager);
    void setFont(const sf::Font& font);
    void setPosition(const sf::Vector2f& pos);
    void setSize(const sf::Vector2f& size);

    void show();
    void hide();
    void toggle();
    bool isVisible() const { return m_visible; }

    void setShowLocked(bool show) { m_showLocked = show; refreshList(); }
    void setShowClaimed(bool show) { m_showClaimed = show; refreshList(); }
    void setRarityFilter(AchievementRarity rarity);
    void clearRarityFilter();
    void setSearchFilter(const std::string& filter);
    void clearSearch();

    void refreshList();
    void selectNext();
    void selectPrevious();
    void selectAchievement(int index);
    Achievement* getSelectedAchievement() const;

    void handleEvent(const sf::Event& event, const sf::Vector2f& mousePos);
    void update(float dt);
    void render(sf::RenderWindow& window);
};

// =========================================================
// ACHIEVEMENT NOTIFICATION WIDGET
// =========================================================
class AchievementNotificationWidget {
private:
    sf::Font m_font;
    sf::RectangleShape m_background;
    sf::Sprite m_iconSprite;
    sf::Text m_titleText;
    sf::Text m_descriptionText;
    sf::Text m_rarityText;

    Achievement* m_currentAchievement = nullptr;
    float m_timer = 0.f;
    float m_duration = 3.f;
    float m_animationTime = 0.f;
    bool m_visible = false;
    sf::Vector2f m_position = {20.f, 20.f};
    sf::Vector2f m_size = {350.f, 80.f};

    void updateLayout();
    sf::Color getRarityColor(AchievementRarity rarity) const;
    std::string getRarityName(AchievementRarity rarity) const;

public:
    AchievementNotificationWidget();

    void setFont(const sf::Font& font);
    void setPosition(const sf::Vector2f& pos);
    void setSize(const sf::Vector2f& size);
    void setDuration(float duration) { m_duration = duration; }

    void show(Achievement* achievement);
    void hide();
    void update(float dt);
    void render(sf::RenderWindow& window);

    bool isVisible() const { return m_visible; }
};

} // namespace Achievement
} // namespace win