#pragma once
// ============================================================================
// GameFlow : systemes de "deroulement de partie" independants du genre.
//   Shop            : boutique (achat/vente, stock, reapprovisionnement, reputation)
//   CraftQueue      : file de craft chronometree (utilise CraftSystem + Recipe::craftTime)
//   WaveSpawner     : vagues d'ennemis (tower defense, survie, arene, shoot'em up)
//   TurnManager     : combat au tour par tour (initiative, points d'action, equipes)
//   GameClock       : horloge jour/nuit + calendrier (relie a LightSystem::setDayNightTime)
//   TriggerSystem   : zones de declenchement (entree/sortie/presence)
//   CheckpointManager : points de sauvegarde / reapparition
// Reutilise : Inventory, Item, CraftSystem, Recipe (InventorySystem.hpp).
// ============================================================================
#include <SFML/System/Vector2.hpp>
#include <SFML/Graphics/Rect.hpp>
#include <nlohmann/json.hpp>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <deque>
#include <random>
#include <cstdint>

#include "win/Gameplay/InventorySystem.hpp"
#include "win/Utils/VariableStore.hpp"

namespace win { class EventBus; }

namespace win::Flow {

using Inventory = win::Inventory::Inventory;
using Item = win::Inventory::Item;
using CraftSystem = win::Inventory::CraftSystem;
using Recipe = win::Inventory::Recipe;

// ============================================================================
// Shop
// ============================================================================
enum class ShopResult { Ok, UnknownItem, OutOfStock, NotEnoughGold, InventoryFull,
                        ReputationTooLow, InvalidQuantity, NotSellable, NotEnoughItems };

struct ShopEntry {
    std::string itemId;
    int price = -1;               // -1 : utilise Item::value de l'objet
    int stock = -1;               // -1 : illimite
    int maxStock = -1;            // plafond du reapprovisionnement (-1 : stock de depart)
    float restockEvery = 0.f;     // secondes (0 : pas de reapprovisionnement)
    int restockAmount = 1;
    int requiredReputation = 0;
    std::string currency = "gold"; // monnaie d'achat et de revente (Inventory::getCurrency)

    nlohmann::json toJson() const;
    static ShopEntry fromJson(const nlohmann::json& j);
};

class Shop {
private:
    std::string m_name;
    std::vector<ShopEntry> m_entries;
    std::vector<float> m_timers;
    std::vector<int> m_startStock;
    float m_buyMultiplier = 1.f;
    float m_sellMultiplier = 0.5f;
    bool m_buysFromPlayer = true;

    int indexOf(const std::string& itemId) const;

public:
    explicit Shop(std::string name = "shop") : m_name(std::move(name)) {}

    void addEntry(const ShopEntry& e);
    void addEntry(const std::string& itemId, int price = -1, int stock = -1);
    void removeEntry(const std::string& itemId);
    const std::vector<ShopEntry>& entries() const { return m_entries; }
    const std::string& name() const { return m_name; }

    void setBuyMultiplier(float m) { m_buyMultiplier = m; }     // prix d'achat du joueur
    void setSellMultiplier(float m) { m_sellMultiplier = m; }   // part de la valeur reversee a la vente
    void setBuysFromPlayer(bool b) { m_buysFromPlayer = b; }

    int buyPrice(const std::string& itemId) const;              // prix unitaire (-1 si inconnu)
    int sellPrice(const Item& item) const;                      // prix unitaire de revente
    int stockOf(const std::string& itemId) const;               // -1 illimite, 0 si inconnu

    // reputation : valeur de reputation du joueur aupres de cette boutique
    ShopResult buy(Inventory& inv, const std::string& itemId, int quantity, int reputation = 0);
    ShopResult sell(Inventory& inv, const std::string& itemId, int quantity);

    void update(float dt);                                      // reapprovisionnement

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// ============================================================================
// CraftQueue : les ingredients sont retires a la mise en file, le resultat est
// donne a la fin (reste "en attente" tant que l'inventaire est plein).
// ============================================================================
class CraftQueue {
public:
    struct Job {
        int id = 0;
        std::string recipeId;
        float duration = 0.f;
        float elapsed = 0.f;
        bool waitingForSpace = false;
    };

private:
    CraftSystem* m_craft;
    Inventory* m_inventory;
    int m_slots = 1;
    int m_maxQueued = 10;
    int m_nextId = 1;
    std::deque<Job> m_jobs;                 // les m_slots premiers sont actifs

    std::function<void(const Job&)> m_onFinished;
    std::function<void(const Job&)> m_onCancelled;

    void process(float dt);

public:
    CraftQueue(CraftSystem& craft, Inventory& inventory) : m_craft(&craft), m_inventory(&inventory) {}

    void setSlots(int n) { m_slots = n < 1 ? 1 : n; }
    void setMaxQueued(int n) { m_maxQueued = n < 1 ? 1 : n; }
    void setOnFinished(std::function<void(const Job&)> cb) { m_onFinished = std::move(cb); }
    void setOnCancelled(std::function<void(const Job&)> cb) { m_onCancelled = std::move(cb); }

    // Retourne l'id du travail, ou 0 si impossible (ingredients, niveau, file pleine).
    int enqueue(const std::string& recipeId, int playerLevel = 1000000);
    bool cancel(int jobId);                 // rembourse les ingredients
    void update(float dt);

    const std::deque<Job>& jobs() const { return m_jobs; }
    float progress(int jobId) const;        // 0..1, -1 si inconnu

    // Les ingredients sont deja retires de l'inventaire : sauvegarder la file avec lui.
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);  // remplace la file, sans rien retirer ni rendre
};

// ============================================================================
// WaveSpawner
// ============================================================================
struct SpawnGroup {
    std::string enemyId;
    int count = 1;
    float interval = 0.5f;        // delai entre deux apparitions
    float delay = 0.f;            // delai avant le premier du groupe (depuis le debut de la vague)
};

struct WaveDef {
    std::string name;
    std::vector<SpawnGroup> groups;
    float delayBefore = 3.f;      // pause avant la vague
    bool waitForClear = true;     // la vague finit quand tous les ennemis sont morts
};

class WaveSpawner {
public:
    enum class PointMode { RoundRobin, Random };
    using SpawnFn = std::function<void(const std::string& enemyId, sf::Vector2f pos, int waveIndex)>;

private:
    struct Pending { float time; std::string enemyId; };
    enum class State { Idle, Delay, Spawning, Clearing, Finished };

    std::vector<WaveDef> m_waves;
    std::vector<sf::Vector2f> m_points;
    PointMode m_mode = PointMode::RoundRobin;
    SpawnFn m_spawn;
    std::function<void(int, const std::string&)> m_onWaveStart;
    std::function<void(int)> m_onWaveCleared;
    std::function<void()> m_onAllDone;

    State m_state = State::Idle;
    int m_wave = -1;
    float m_timer = 0.f;
    float m_waveTime = 0.f;
    std::vector<Pending> m_pending;
    size_t m_nextPending = 0;
    int m_alive = 0;
    int m_pointIdx = 0;
    bool m_endless = false;
    float m_endlessGrowth = 0.25f;     // +25 % d'ennemis par tour de boucle
    float m_difficulty = 1.f;
    std::mt19937 m_rng{1234u};

    void beginWave();
    void buildPending(const WaveDef& w, int loop);
    void finishWave();

public:
    void setSpawnFunction(SpawnFn fn) { m_spawn = std::move(fn); }
    void addSpawnPoint(sf::Vector2f p) { m_points.push_back(p); }
    void clearSpawnPoints() { m_points.clear(); }
    void setPointMode(PointMode m) { m_mode = m; }
    void addWave(const WaveDef& w) { m_waves.push_back(w); }
    void clearWaves() { stop(); m_waves.clear(); }   // arrete la vague en cours
    void setEndless(bool e, float growth = 0.25f) { m_endless = e; m_endlessGrowth = growth; }
    void setDifficulty(float d) { m_difficulty = d < 0.1f ? 0.1f : d; }
    void setSeed(unsigned s) { m_rng.seed(s); }
    void setOnWaveStart(std::function<void(int, const std::string&)> cb) { m_onWaveStart = std::move(cb); }
    void setOnWaveCleared(std::function<void(int)> cb) { m_onWaveCleared = std::move(cb); }
    void setOnAllWavesDone(std::function<void()> cb) { m_onAllDone = std::move(cb); }

    void start();
    void stop();
    void update(float dt);
    void notifyEnemyDied(int count = 1);    // a appeler a chaque mort d'ennemi de la vague

    int currentWave() const { return m_wave; }      // index de depart 0 (-1 si pas demarre)
    int aliveCount() const { return m_alive; }
    bool isRunning() const { return m_state != State::Idle && m_state != State::Finished; }
    bool isFinished() const { return m_state == State::Finished; }

    void loadFromJson(const nlohmann::json& j);     // {"waves":[{name,delayBefore,waitForClear,groups:[{enemy,count,interval,delay}]}]}
};

// ============================================================================
// TurnManager
// ============================================================================
class TurnManager {
public:
    struct Actor {
        std::string id;
        int team = 0;
        float initiative = 0.f;
        bool alive = true;
        int maxAP = 2;
    };

private:
    std::vector<Actor> m_actors;       // ordre de jeu une fois le combat lance
    size_t m_current = 0;
    int m_round = 0;
    int m_ap = 0;
    bool m_active = false;

    std::function<void(const Actor&, int)> m_onTurnStart;   // acteur, round
    std::function<void(const Actor&)> m_onTurnEnd;
    std::function<void(int)> m_onRoundStart;
    std::function<void(int)> m_onCombatEnd;                  // equipe gagnante (-1 : personne)

    int findIndex(const std::string& id) const;
    int aliveTeams(int* lastTeam) const;
    void beginTurn();
    void checkEnd();

public:
    void addActor(const Actor& a);                           // possible en plein combat
    void removeActor(const std::string& id);
    void setAlive(const std::string& id, bool alive);
    void setOnTurnStart(std::function<void(const Actor&, int)> cb) { m_onTurnStart = std::move(cb); }
    void setOnTurnEnd(std::function<void(const Actor&)> cb) { m_onTurnEnd = std::move(cb); }
    void setOnRoundStart(std::function<void(int)> cb) { m_onRoundStart = std::move(cb); }
    void setOnCombatEnd(std::function<void(int)> cb) { m_onCombatEnd = std::move(cb); }

    void start();                                            // trie par initiative decroissante
    void endTurn();
    void end();
    bool spendAP(int n);
    int actionPoints() const { return m_ap; }
    bool isActive() const { return m_active; }
    int round() const { return m_round; }
    const Actor* current() const;
    bool isCurrent(const std::string& id) const;
    std::vector<std::string> order() const;                  // ordre des vivants a partir de l'acteur courant
};

// ============================================================================
// GameClock
// ============================================================================
enum class DayPhase { Night, Dawn, Day, Dusk };

class GameClock {
private:
    double m_hour = 8.0;               // 0..24
    int m_day = 1;                     // commence a 1
    float m_timeScale = 60.f;          // secondes de jeu par seconde reelle (60 : 1 min de jeu / s)
    bool m_paused = false;
    int m_daysPerMonth = 30;
    int m_monthsPerYear = 12;
    int m_monthsPerSeason = 3;
    float m_dawn = 5.f, m_dayStart = 7.f, m_dusk = 18.f, m_night = 20.f;
    DayPhase m_phase = DayPhase::Day;

    struct Daily { float hour; std::function<void()> fn; int lastDay = -1; };
    std::vector<Daily> m_daily;
    std::function<void(int)> m_onHour;
    std::function<void(int)> m_onDay;
    std::function<void(DayPhase)> m_onPhase;

    DayPhase computePhase() const;

public:
    void setTime(float hour, int day = -1);
    void setTimeScale(float s) { m_timeScale = s; }
    void setPaused(bool p) { m_paused = p; }
    void setCalendar(int daysPerMonth, int monthsPerYear, int monthsPerSeason = 3);
    void setPhaseHours(float dawn, float day, float dusk, float night);
    void setOnHourChanged(std::function<void(int)> cb) { m_onHour = std::move(cb); }
    void setOnDayChanged(std::function<void(int)> cb) { m_onDay = std::move(cb); }
    void setOnPhaseChanged(std::function<void(DayPhase)> cb) { m_onPhase = std::move(cb); }
    void addDailyEvent(float hour, std::function<void()> fn);   // se declenche chaque jour a cette heure

    void update(float dt);

    float hour() const { return (float)m_hour; }
    double totalHours() const { return (m_day - 1) * 24.0 + m_hour; }   // heures de jeu depuis le jour 1 a 00:00
    int day() const { return m_day; }                 // jours depuis le debut (1, 2, ...)
    int dayOfMonth() const { return (m_day - 1) % m_daysPerMonth + 1; }
    int month() const { return ((m_day - 1) / m_daysPerMonth) % m_monthsPerYear + 1; }
    int year() const { return (m_day - 1) / (m_daysPerMonth * m_monthsPerYear) + 1; }
    int season() const { return ((month() - 1) / m_monthsPerSeason) % 4; }   // 0 printemps ... 3 hiver
    DayPhase phase() const { return m_phase; }
    bool isNight() const { return m_phase == DayPhase::Night; }
    float normalizedTime() const { return (float)(m_hour / 24.0); }          // 0 minuit, 0.5 midi : LightSystem::setDayNightTime
    float daylight() const;                                                  // 0 (nuit) .. 1 (plein jour), progressif
    std::string timeString() const;                                          // "08:30"

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// ============================================================================
// TriggerSystem
// ============================================================================
struct Occupant {
    std::string id;
    sf::Vector2f position;
};

struct TriggerZone {
    std::string id;
    sf::FloatRect rect;                 // zone rectangulaire (si radius <= 0)
    float radius = 0.f;                 // zone circulaire autour de center
    sf::Vector2f center;
    bool enabled = true;
    bool once = false;                  // se desactive apres la premiere entree
    float cooldown = 0.f;               // delai minimum entre deux "enter"
    std::string filterPrefix;           // si non vide : seuls les occupants dont l'id commence par ce prefixe
};

class TriggerSystem {
private:
    struct State {
        TriggerZone zone;
        std::unordered_set<std::string> inside;
        float cooldownLeft = 0.f;
    };
    std::vector<State> m_zones;
    std::function<void(const TriggerZone&, const std::string&)> m_onEnter, m_onExit, m_onStay;

    static bool contains(const TriggerZone& z, sf::Vector2f p);

public:
    void setOnEnter(std::function<void(const TriggerZone&, const std::string&)> cb) { m_onEnter = std::move(cb); }
    void setOnExit(std::function<void(const TriggerZone&, const std::string&)> cb) { m_onExit = std::move(cb); }
    void setOnStay(std::function<void(const TriggerZone&, const std::string&)> cb) { m_onStay = std::move(cb); }

    void addZone(const TriggerZone& z);
    void removeZone(const std::string& id);
    void setEnabled(const std::string& id, bool e);
    bool isInside(const std::string& zoneId, const std::string& occupantId) const;
    size_t zoneCount() const { return m_zones.size(); }

    void update(float dt, const std::vector<Occupant>& occupants);
};

// ============================================================================
// CheckpointManager
// ============================================================================
class CheckpointManager {
public:
    struct Checkpoint { std::string id; sf::Vector2f position; std::string level; };

private:
    std::unordered_map<std::string, Checkpoint> m_points;
    std::string m_active;
    std::function<void(const Checkpoint&)> m_onActivated;

public:
    void setOnActivated(std::function<void(const Checkpoint&)> cb) { m_onActivated = std::move(cb); }
    void add(const Checkpoint& c) { m_points[c.id] = c; }
    bool activate(const std::string& id);                    // false si inconnu
    const Checkpoint* active() const;
    // Position de reapparition : checkpoint actif, sinon "fallback"
    sf::Vector2f respawnPosition(sf::Vector2f fallback) const;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// ============================================================================
// WorldState : variables persistantes du monde (voir VariableStore).
// ============================================================================
using WorldState = win::VariableStore;   // distinct de win::AI::WorldState (planification GOAP)

// Heure dans [from, to[ sur 24 h ; from > to : passe minuit.
inline bool inHourWindow(float hour, float from, float to) {
    return from <= to ? (hour >= from && hour < to) : (hour >= from || hour < to);
}

// Comparaison declarative sur une variable numerique (bool = 0/1, absente = 0).
struct VarCondition {
    enum class Op { Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual };
    std::string key;
    Op op = Op::GreaterEqual;
    double value = 1.0;

    bool check(const win::VariableStore& vars) const;
};

// ============================================================================
// Schedule : planning par proprietaire (PNJ, boutique, lieu...).
// ============================================================================
struct ScheduleEntry {
    std::string id;                 // unique par proprietaire (meme id = remplacement)
    std::string owner;
    std::string activity;           // "travail", "dort", "service_midi"...
    std::string location;
    float startHour = 0.f;          // [startHour, endHour[ ; peut passer minuit (22 -> 6)
    float endHour = 24.f;
    std::vector<int> weekDays;      // 0..6 (jour 1 = 0) ; vide = tous les jours
    int priority = 0;               // en cas de chevauchement, la plus haute gagne

    bool covers(int day, float hour) const;   // pour 22->6, weekDays designe le jour de DEBUT
    nlohmann::json toJson() const;
    static ScheduleEntry fromJson(const nlohmann::json& j);
};

class Schedule {
private:
    std::vector<ScheduleEntry> m_entries;
    std::unordered_map<std::string, std::string> m_current;   // owner -> id de l'entree en cours
    std::function<void(const ScheduleEntry&)> m_onStart, m_onEnd;

    const ScheduleEntry* find(const std::string& owner, const std::string& id) const;

public:
    void add(const ScheduleEntry& e);
    void remove(const std::string& owner, const std::string& id);
    const ScheduleEntry* current(const std::string& owner, int day, float hour) const;   // nullptr si libre
    void setOnStart(std::function<void(const ScheduleEntry&)> cb) { m_onStart = std::move(cb); }
    void setOnEnd(std::function<void(const ScheduleEntry&)> cb) { m_onEnd = std::move(cb); }
    void update(const GameClock& clock);      // signale les changements d'activite

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);   // recharge sans redeclencher onStart
};

// ============================================================================
// EventDirector : evenements conditionnels et/ou aleatoires, rythmes par l'heure du jeu.
// ============================================================================
struct DirectedEvent {
    std::string id;
    float chance = 1.f;                   // probabilite a chaque evaluation
    float weight = 1.f;                   // poids dans un groupe
    std::string group;                    // non vide : un seul evenement du groupe par evaluation
    float cooldownHours = 0.f;
    int maxTimes = 0;                     // 0 : illimite
    int minDay = 1;
    float fromHour = 0.f, toHour = 24.f;  // peut passer minuit
    std::vector<VarCondition> conditions; // toutes doivent etre vraies
    std::function<bool()> condition;      // condition libre
    std::function<void()> action;
};

// Publie sur l'EventBus a chaque declenchement :
//   bus.subscribe<win::GenericEvent<win::Flow::FlowEventTriggered>>(...)
struct FlowEventTriggered { std::string id; };

class EventDirector {
private:
    struct Runtime { int times = 0; double lastFired = -1.0e18; };

    std::vector<DirectedEvent> m_events;
    std::unordered_map<std::string, Runtime> m_runtime;
    std::function<void(const std::string&)> m_onTriggered;
    win::EventBus* m_bus = nullptr;
    std::mt19937 m_rng{std::random_device{}()};
    double m_interval = 1.0;              // heures de jeu entre deux evaluations
    double m_lastSlot = -1.0e18;

    bool eligible(const DirectedEvent& e, double now, const win::VariableStore& vars) const;

public:
    void add(const DirectedEvent& e);
    void remove(const std::string& id);
    void setInterval(double gameHours) { m_interval = gameHours > 0.01 ? gameHours : 0.01; }
    void setSeed(unsigned seed) { m_rng.seed(seed); }
    void setEventBus(win::EventBus& bus) { m_bus = &bus; }
    void setOnTriggered(std::function<void(const std::string&)> cb) { m_onTriggered = std::move(cb); }

    // now = GameClock::totalHours(). Au plus une evaluation par intervalle (pas de rattrapage).
    void update(double now, const win::VariableStore& vars);
    bool trigger(const std::string& id, double now);   // force, sans verifier les conditions
    int timesTriggered(const std::string& id) const;

    nlohmann::json toJson() const;        // historique seulement ; les definitions restent dans le code
    void fromJson(const nlohmann::json& j);
};

// ============================================================================
// RelationshipGraph : valeurs orientees entre entites ("chef" -> "client" : "confiance").
// ============================================================================
class RelationshipGraph {
public:
    using ChangedFn = std::function<void(const std::string& from, const std::string& to,
                                         const std::string& kind, float oldValue, float newValue)>;

private:
    std::unordered_map<std::string,
        std::unordered_map<std::string, std::unordered_map<std::string, float>>> m_edges;
    float m_min = -100.f, m_max = 100.f;
    ChangedFn m_onChanged;

public:
    void setLimits(float minValue, float maxValue);
    void setOnChanged(ChangedFn cb) { m_onChanged = std::move(cb); }
    float get(const std::string& from, const std::string& to, const std::string& kind, float fallback = 0.f) const;
    void set(const std::string& from, const std::string& to, const std::string& kind, float value);
    float modify(const std::string& from, const std::string& to, const std::string& kind, float delta);
    void modifyMutual(const std::string& a, const std::string& b, const std::string& kind, float delta);
    // Entites envers lesquelles "from" a une valeur >= minValue, triees de la plus haute a la plus basse.
    std::vector<std::string> related(const std::string& from, const std::string& kind, float minValue) const;
    void removeEntity(const std::string& id);
    void clear() { m_edges.clear(); }

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

} // namespace win::Flow
