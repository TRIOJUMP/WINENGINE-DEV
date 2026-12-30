// win/Gameplay/RPGCore.hpp
// Noyau "RPG / action / roguelike" du moteur, en UN seul fichier :
//   - StatSheet        : statistiques + modificateurs + ressources (vie, mana...) + niveau/XP
//   - StatusEffects    : buffs, debuffs, poisons, etourdissements (relies a une StatSheet)
//   - ItemDatabase     : definitions d'objets (usage, effets) -> Inventory::Item complets
//   - AbilityLibrary / AbilityUser : sorts et capacites (cout, cooldown, incantation, charges, cibles)
//   - LootRoller       : tables de butin ponderees
//
// Ces classes REUTILISENT l'existant : Inventory::Item / Inventory / EquipmentSystem (InventorySystem.hpp),
// les composants d'Entity (Health/Mana/Experience/Combat) et, en option, SkillTree (via un simple callback).
// Rien n'est impose : chaque classe fonctionne seule.
#pragma once
#include <SFML/System/Vector2.hpp>
#include <nlohmann/json.hpp>
#include <cstdint>
#include <functional>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "win/Gameplay/InventorySystem.hpp"

namespace win {
class Entity;
}

namespace win {
namespace RPG {

// Noms de statistiques "standard" (libres : tu peux en inventer d'autres, ex. "luck", "fireResist")
namespace Stat {
inline constexpr const char* MaxHealth = "maxHealth";
inline constexpr const char* MaxMana = "maxMana";
inline constexpr const char* Damage = "damage";
inline constexpr const char* Defense = "defense";
inline constexpr const char* CritChance = "critChance";
inline constexpr const char* CritDamage = "critDamage";
inline constexpr const char* AttackSpeed = "attackSpeed";
inline constexpr const char* MoveSpeed = "moveSpeed";
inline constexpr const char* HealthRegen = "healthRegen";
inline constexpr const char* ManaRegen = "manaRegen";
inline constexpr const char* CooldownReduction = "cooldownReduction";
}  // namespace Stat

// =========================================================
// STAT SHEET
// =========================================================
enum class ModType {
    Flat,         // +valeur
    PercentAdd,   // +valeur*100 % (les bonus % s'additionnent entre eux)
    PercentMult,  // x(1+valeur) (multiplicateur independant)
    Override      // impose la valeur (la priorite la plus haute gagne)
};

struct Modifier {
    std::string id;
    std::string stat;
    ModType type = ModType::Flat;
    float value = 0.f;
    std::string source;      // "equip:Weapon", "status:poison", "talent:xyz"... (sert a retirer en bloc)
    float duration = -1.f;   // <= 0 : permanent
    float remaining = -1.f;
    int priority = 0;

    nlohmann::json toJson() const;
    static Modifier fromJson(const nlohmann::json& j);
};

struct LevelCurve {
    float baseXP = 100.f;     // XP pour passer du niveau 1 au niveau 2
    float exponent = 1.5f;    // XP(niveau) = baseXP * niveau^exponent
    int maxLevel = 100;
    long long xpForNext(int level) const;
};

// Regle d'evolution automatique d'une ressource (faim, stress, carburant...).
// La regle agit si TOUTES ses conditions sont vraies. Comme la courbe de niveau,
// c'est de la configuration : elle n'est pas sauvegardee, redefinis-la au demarrage.
struct ResourceRule {
    enum class When { Always, Below, Above };

    std::string id;                  // meme id = remplacement
    std::string resource;            // ressource modifiee
    float perSecond = 0.f;           // negatif = diminue
    When when = When::Always;        // condition optionnelle sur une autre ressource
    std::string watched;             // ressource observee
    float ratio = 0.f;               // seuil entre 0 et 1 (Below : <=, Above : >=)
    std::function<bool()> condition; // condition libre (ex. "le joueur court")
};

class StatSheet {
private:
    struct StatData {
        float base = 0.f;
        float minValue = -1.0e9f;
        float maxValue = 1.0e9f;
        mutable float cached = 0.f;
        mutable bool dirty = true;
    };
    struct Resource {
        std::string maxStat;
        std::string regenStat;
        float current = 0.f;
    };

    std::unordered_map<std::string, StatData> m_stats;
    std::vector<Modifier> m_mods;
    std::unordered_map<std::string, Resource> m_resources;
    std::vector<ResourceRule> m_rules;
    int m_level = 1;
    long long m_xp = 0;
    LevelCurve m_curve;
    std::unordered_map<std::string, float> m_growth;   // gain de base par niveau
    bool m_fillOnLevelUp = true;
    int m_nextModId = 1;

    std::function<void(const std::string&, float, float)> m_onResourceChanged;
    std::function<void(const std::string&)> m_onResourceDepleted;
    std::function<void(int)> m_onLevelUp;
    std::function<void(const std::string&, float, float)> m_onStatChanged;

    float compute(const StatData& s, const std::string& name) const;
    void markDirty(const std::string& stat);
    void clampResources();
    void setResourceInternal(const std::string& name, float value);

public:
    // --- statistiques ---
    void setBase(const std::string& stat, float value);
    float getBase(const std::string& stat) const;
    void addBase(const std::string& stat, float delta) { setBase(stat, getBase(stat) + delta); }
    float get(const std::string& stat) const;   // valeur finale (base + modificateurs, bornee)
    bool has(const std::string& stat) const { return m_stats.count(stat) > 0; }
    void setLimits(const std::string& stat, float minValue, float maxValue);

    // --- modificateurs ---
    std::string addModifier(Modifier mod);   // retourne l'id (genere si vide)
    std::string addModifier(const std::string& stat, ModType type, float value, const std::string& source = "",
                            float duration = -1.f, int priority = 0);
    bool removeModifier(const std::string& id);
    int removeModifiersFromSource(const std::string& source);   // retourne le nombre retire
    int removeModifiersWithPrefix(const std::string& sourcePrefix);
    const std::vector<Modifier>& modifiers() const { return m_mods; }

    // --- ressources (vie, mana, energie, rage...) ---
    // maxStat = stat qui donne le maximum ; regenStat = stat de regeneration par seconde (peut etre vide)
    void defineResource(const std::string& name, const std::string& maxStat, const std::string& regenStat = "",
                        bool startFull = true);
    bool hasResource(const std::string& name) const { return m_resources.count(name) > 0; }
    float getResource(const std::string& name) const;
    float getResourceMax(const std::string& name) const;
    float getResourceRatio(const std::string& name) const;   // 0..1
    void setResource(const std::string& name, float value);
    float modifyResource(const std::string& name, float delta);   // retourne la variation reellement appliquee
    bool spendResource(const std::string& name, float amount);    // false (sans rien retirer) si insuffisant
    void fillResource(const std::string& name);
    bool isDepleted(const std::string& name) const { return hasResource(name) && getResource(name) <= 0.f; }

    // --- regles automatiques (appliquees par update) ---
    void addResourceRule(ResourceRule rule);
    bool removeResourceRule(const std::string& id);
    void clearResourceRules() { m_rules.clear(); }

    // --- niveau / experience ---
    void setLevelCurve(const LevelCurve& curve) { m_curve = curve; }
    void setGrowth(const std::string& stat, float gainPerLevel) { m_growth[stat] = gainPerLevel; }
    void setFillOnLevelUp(bool fill) { m_fillOnLevelUp = fill; }
    int getLevel() const { return m_level; }
    long long getXP() const { return m_xp; }
    long long getXPToNext() const;
    int addXP(long long amount);   // retourne le nombre de niveaux gagnes
    void setLevel(int level);      // sans appliquer la croissance

    // --- temps ---
    void update(float dt);   // regeneration + expiration des modificateurs temporises

    // --- evenements ---
    void onResourceChanged(std::function<void(const std::string&, float, float)> cb) { m_onResourceChanged = std::move(cb); }
    void onResourceDepleted(std::function<void(const std::string&)> cb) { m_onResourceDepleted = std::move(cb); }
    void onLevelUp(std::function<void(int)> cb) { m_onLevelUp = std::move(cb); }
    void onStatChanged(std::function<void(const std::string&, float, float)> cb) { m_onStatChanged = std::move(cb); }

    // --- integration avec le moteur ---
    // Equipement : chaque attribut de l'objet devient un modificateur. "damage": 5 => +5 ; "damage%": 0.1 => +10 %.
    void applyEquipment(Inventory::EquipmentSystem& equipment);
    // Entity : copie vie/mana/combat/niveau de la feuille vers les composants (et inversement)
    void syncToEntity(Entity& entity) const;
    void syncFromEntity(const Entity& entity);

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// STATUS EFFECTS
// =========================================================
enum class StackMode {
    RefreshDuration,   // un seul exemplaire, la duree est remise a zero
    AddDuration,       // un seul exemplaire, la duree s'additionne
    Stack,             // cumul d'intensite jusqu'a maxStacks (la duree est rafraichie)
    Ignore             // deja present : rien ne change
};

struct StatModDef {
    std::string stat;
    ModType type = ModType::Flat;
    float valuePerStack = 0.f;
};

struct StatusEffectDef {
    std::string id;
    std::string name;
    std::string description;
    float duration = 5.f;   // <= 0 : permanent
    int maxStacks = 1;
    StackMode stackMode = StackMode::RefreshDuration;
    float tickInterval = 0.f;               // 0 : pas de tick
    float tickAmount = 0.f;                 // par stack et par tick ; negatif = degats, positif = soin
    std::string tickResource = "health";
    std::vector<StatModDef> modifiers;
    std::vector<std::string> tags;          // "poison", "fire", "magic"...
    std::vector<std::string> flags;         // "stun", "silence", "root", "invisible"... (a interpreter par le jeu)
    bool positive = false;                  // buff (true) ou debuff (false)
    bool dispellable = true;

    nlohmann::json toJson() const;
    static StatusEffectDef fromJson(const nlohmann::json& j);
};

class StatusEffectLibrary {
private:
    std::unordered_map<std::string, StatusEffectDef> m_defs;

public:
    void add(const StatusEffectDef& def) { m_defs[def.id] = def; }
    const StatusEffectDef* get(const std::string& id) const;
    size_t size() const { return m_defs.size(); }
    bool loadFromJson(const nlohmann::json& j);   // tableau, ou {"effects": [...]}
    bool loadFromFile(const std::string& path);
};

enum class ApplyResult { Applied, Refreshed, Stacked, Ignored, Resisted, Unknown };

class StatusEffects {
public:
    struct Instance {
        std::string defId;
        int stacks = 1;
        float remaining = -1.f;
        float tickTimer = 0.f;
        std::string sourceId;
    };

private:
    StatSheet* m_sheet = nullptr;
    const StatusEffectLibrary* m_lib = nullptr;
    std::vector<Instance> m_active;
    std::unordered_set<std::string> m_immunities;   // ids ou tags

    std::function<void(const StatusEffectDef&, const Instance&)> m_onApplied;
    std::function<void(const StatusEffectDef&)> m_onExpired;
    std::function<void(const StatusEffectDef&, float amount)> m_onTick;

    void rebuildModifiers(const Instance& inst, const StatusEffectDef& def);
    void removeAt(size_t index, bool expired);
    bool isImmune(const StatusEffectDef& def) const;

public:
    StatusEffects(StatSheet& sheet, const StatusEffectLibrary& library) : m_sheet(&sheet), m_lib(&library) {}

    ApplyResult apply(const std::string& effectId, const std::string& sourceId = "", float durationOverride = -1.f);
    bool remove(const std::string& effectId);              // retire completement un effet
    int dispelTag(const std::string& tag);                 // retire les effets dispellables portant ce tag
    int dispelNegative();                                  // retire tous les debuffs dispellables
    int dispelPositive();
    void clear();

    bool has(const std::string& effectId) const;
    int getStacks(const std::string& effectId) const;
    float getRemaining(const std::string& effectId) const;
    bool hasFlag(const std::string& flag) const;
    bool hasTag(const std::string& tag) const;
    bool isStunned() const { return hasFlag("stun"); }
    bool isSilenced() const { return hasFlag("silence") || hasFlag("stun"); }
    bool isRooted() const { return hasFlag("root") || hasFlag("stun"); }
    const std::vector<Instance>& active() const { return m_active; }

    void addImmunity(const std::string& idOrTag) { m_immunities.insert(idOrTag); }
    void removeImmunity(const std::string& idOrTag) { m_immunities.erase(idOrTag); }

    void update(float dt);

    // A sauvegarder EN PLUS de la StatSheet (qui n'enregistre pas les bonus/malus des statuts).
    // Charger la StatSheet d'abord, puis les statuts.
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);

    void onApplied(std::function<void(const StatusEffectDef&, const Instance&)> cb) { m_onApplied = std::move(cb); }
    void onExpired(std::function<void(const StatusEffectDef&)> cb) { m_onExpired = std::move(cb); }
    void onTick(std::function<void(const StatusEffectDef&, float)> cb) { m_onTick = std::move(cb); }
};

// =========================================================
// ITEM DATABASE
// =========================================================
enum class UseEffectType {
    RestoreResource,   // key = ressource ("health", "mana"), amount
    ApplyStatus,       // key = id d'effet
    AddXP,             // amount
    AddGold,           // amount
    Custom             // key = nom, gere par le callback de applyUse
};

struct UseEffect {
    UseEffectType type = UseEffectType::RestoreResource;
    std::string key;
    float amount = 0.f;

    nlohmann::json toJson() const;
    static UseEffect fromJson(const nlohmann::json& j);
};

struct ItemDef {
    Inventory::Item item;   // modele (quantity ignoree)
    std::vector<UseEffect> useEffects;
    std::string category;   // libre : "potion", "arme", "ressource"...
};

class ItemDatabase {
private:
    std::unordered_map<std::string, ItemDef> m_defs;
    std::function<void(const std::string&, const Inventory::Item&)> m_onCustomUse;

public:
    void add(ItemDef def);
    bool has(const std::string& id) const { return m_defs.count(id) > 0; }
    const ItemDef* get(const std::string& id) const;
    size_t size() const { return m_defs.size(); }

    // Cree un objet complet (rarete, type, attributs...) ; id inconnu => std::nullopt
    std::optional<Inventory::Item> create(const std::string& id, int quantity = 1) const;

    // Branche la base sur Inventory : Inventory::addItem("id", n) et CraftSystem::craft produiront alors de vrais objets
    void install();
    static void uninstall();

    // Ajoute n exemplaires par id (false si inconnu ou inventaire plein)
    bool give(Inventory::Inventory& inventory, const std::string& id, int quantity = 1) const;

    // Applique les effets d'usage d'un objet. sheet / effects / inventory (pour l'or) sont optionnels.
    bool applyUse(const std::string& itemId, StatSheet* sheet, StatusEffects* effects = nullptr,
                  Inventory::Inventory* inventory = nullptr) const;
    // Variante pratique : consomme l'objet a l'index, puis applique ses effets
    bool useFromInventory(Inventory::Inventory& inventory, int index, StatSheet* sheet,
                          StatusEffects* effects = nullptr) const;
    void onCustomUse(std::function<void(const std::string&, const Inventory::Item&)> cb) { m_onCustomUse = std::move(cb); }

    bool loadFromJson(const nlohmann::json& j);   // tableau, ou {"items": [...]}
    bool loadFromFile(const std::string& path);
    nlohmann::json toJson() const;
};

// =========================================================
// ABILITIES
// =========================================================
enum class TargetType { None, Self, Enemy, Ally, Ground };
enum class AbilityEffectType { Damage, Heal, RestoreResource, DrainResource, ApplyStatus, DispelTag, Custom };
enum class EffectTarget { Target, Self };
enum class UseResult {
    Ok,
    CastStarted,
    UnknownAbility,
    NotLearned,
    SkillLocked,
    OnCooldown,
    GlobalCooldown,
    NotEnoughResource,
    Casting,
    Stunned,
    Silenced,
    NoTarget,
    OutOfRange,
    Dead               // lanceur a 0 PV (sauf capacite usableWhenDead)
};

struct AbilityTarget {
    StatSheet* sheet = nullptr;
    StatusEffects* effects = nullptr;
    sf::Vector2f position{0.f, 0.f};
    void* userData = nullptr;   // pointeur libre (Entity*, etc.)
};

struct AbilityContext;

struct AbilityEffect {
    AbilityEffectType type = AbilityEffectType::Damage;
    EffectTarget target = EffectTarget::Target;
    float amount = 0.f;
    std::string scaleStat;         // ex. "damage", "magicPower"
    float scaleCoeff = 0.f;        // montant final = amount + scaleCoeff * stat(lanceur)
    std::string damageType = "physical";
    std::string key;               // ressource (RestoreResource/DrainResource), id d'effet (ApplyStatus), tag (DispelTag)
    float radius = 0.f;            // > 0 : zone autour de la cible/du point (utilise ctx.area)
    bool canCrit = true;
    std::function<void(AbilityContext&)> custom;   // type Custom (projectile, invocation, teleportation...)
};

struct AbilityDef {
    std::string id;
    std::string name;
    std::string description;
    std::string iconId;
    std::string resource = "mana";
    float cost = 0.f;
    float cooldown = 0.f;
    float castTime = 0.f;
    float range = 0.f;              // 0 : pas de limite
    TargetType targeting = TargetType::Enemy;
    int maxCharges = 1;
    bool usesGlobalCooldown = true;
    bool interruptible = true;
    bool moveWhileCasting = false;
    bool usableWhenDead = false;    // ex. auto-resurrection
    std::string skillId;            // optionnel : id de SkillTree qui doit etre appris
    std::vector<std::string> tags;
    std::vector<AbilityEffect> effects;
};

struct DamageInfo {
    float raw = 0.f;
    float finalAmount = 0.f;
    bool crit = false;
    std::string type;
};

struct AbilityEffectEvent {
    std::string abilityId;
    AbilityEffectType type = AbilityEffectType::Damage;
    AbilityTarget* target = nullptr;
    float amount = 0.f;   // degats / soins finaux
    bool crit = false;
    std::string damageType;
};

struct AbilityContext {
    class AbilityUser* user = nullptr;
    const AbilityDef* ability = nullptr;
    AbilityTarget target;
    std::vector<AbilityTarget> area;   // candidats pour les effets de zone (a fournir par le jeu)
    sf::Vector2f direction{0.f, 0.f};
};

class AbilityLibrary {
public:
    // formule de degats remplacable : (attaquant, defenseur, degats bruts, type, crit) -> degats finaux
    using DamageFormula = std::function<float(const StatSheet*, const StatSheet*, float raw, const std::string& type, bool crit)>;

private:
    std::unordered_map<std::string, AbilityDef> m_defs;
    DamageFormula m_formula;

public:
    void add(const AbilityDef& def) { m_defs[def.id] = def; }
    const AbilityDef* get(const std::string& id) const;
    size_t size() const { return m_defs.size(); }
    void setDamageFormula(DamageFormula f) { m_formula = std::move(f); }
    const DamageFormula& damageFormula() const { return m_formula; }
    static float defaultFormula(const StatSheet* attacker, const StatSheet* defender, float raw,
                                const std::string& type, bool crit);
    bool loadFromJson(const nlohmann::json& j);   // effets "custom" non chargeables : a ajouter en code
    bool loadFromFile(const std::string& path);
};

class AbilityUser {
private:
    struct State {
        float cooldownLeft = 0.f;   // temps avant la prochaine recharge d'une charge
        int charges = 1;
    };

    const AbilityLibrary* m_lib = nullptr;
    StatSheet* m_sheet = nullptr;
    StatusEffects* m_effects = nullptr;
    std::unordered_map<std::string, State> m_known;
    std::vector<std::string> m_order;
    sf::Vector2f m_position{0.f, 0.f};
    float m_gcdLeft = 0.f;
    float m_gcdDuration = 0.f;
    std::mt19937 m_rng{12345u};

    bool m_casting = false;
    std::string m_castId;
    float m_castLeft = 0.f;
    float m_castTotal = 0.f;
    AbilityContext m_castCtx;

    std::function<bool(const std::string&)> m_skillCheck;
    std::function<void(const std::string&)> m_onUsed;
    std::function<void(const std::string&, float)> m_onCastStart;
    std::function<void(const std::string&)> m_onCastInterrupted;
    std::function<void(const DamageInfo&, AbilityTarget&)> m_onDamage;
    std::function<void(const AbilityEffectEvent&)> m_onEffect;

    UseResult check(const AbilityDef& def, const AbilityContext& ctx, bool starting) const;
    void execute(const AbilityDef& def, AbilityContext& ctx);
    void applyEffect(const AbilityDef& def, const AbilityEffect& fx, AbilityContext& ctx, AbilityTarget& target);
    float cooldownFor(const AbilityDef& def) const;

public:
    AbilityUser(StatSheet& sheet, StatusEffects* effects, const AbilityLibrary& library)
        : m_lib(&library), m_sheet(&sheet), m_effects(effects) {}

    // --- capacites connues ---
    bool learn(const std::string& abilityId);
    void forget(const std::string& abilityId);
    bool knows(const std::string& abilityId) const { return m_known.count(abilityId) > 0; }
    const std::vector<std::string>& known() const { return m_order; }

    // --- utilisation ---
    UseResult canUse(const std::string& abilityId, const AbilityContext& ctx = {}) const;
    UseResult use(const std::string& abilityId, AbilityContext ctx = {});
    void update(float dt);
    void interrupt();         // coupe l'incantation (si interruptible)
    void notifyMoved();       // le jeu l'appelle quand le lanceur bouge : annule les sorts non mobiles

    // --- etat ---
    bool isCasting() const { return m_casting; }
    const std::string& castingAbility() const { return m_castId; }
    float castProgress() const { return (m_casting && m_castTotal > 0.f) ? 1.f - m_castLeft / m_castTotal : 0.f; }
    float cooldownRemaining(const std::string& abilityId) const;   // 0 si utilisable (charge disponible)
    int charges(const std::string& abilityId) const;
    float globalCooldownRemaining() const { return m_gcdLeft; }

    // --- reglages ---
    void setPosition(const sf::Vector2f& p) { m_position = p; }
    const sf::Vector2f& position() const { return m_position; }
    void setGlobalCooldown(float seconds) { m_gcdDuration = seconds; }
    void setSeed(unsigned seed) { m_rng.seed(seed); }
    std::mt19937& rng() { return m_rng; }
    StatSheet& sheet() { return *m_sheet; }
    StatusEffects* effects() { return m_effects; }
    // Lien optionnel avec SkillTree : p.ex. [&](const std::string& id){ return tree.getSkill(id) && tree.getSkill(id)->isUnlocked(); }
    void setSkillCheck(std::function<bool(const std::string&)> f) { m_skillCheck = std::move(f); }

    void onUsed(std::function<void(const std::string&)> cb) { m_onUsed = std::move(cb); }
    void onCastStart(std::function<void(const std::string&, float)> cb) { m_onCastStart = std::move(cb); }
    void onCastInterrupted(std::function<void(const std::string&)> cb) { m_onCastInterrupted = std::move(cb); }
    void onDamage(std::function<void(const DamageInfo&, AbilityTarget&)> cb) { m_onDamage = std::move(cb); }
    void onEffect(std::function<void(const AbilityEffectEvent&)> cb) { m_onEffect = std::move(cb); }
};

// =========================================================
// LOOT
// =========================================================
struct LootEntry {
    std::string itemId;      // vide = "rien"
    std::string tableRef;    // si non vide : tire dans une autre table
    float weight = 1.f;
    int minQty = 1;
    int maxQty = 1;
    int minLevel = 0;
    int maxLevel = 9999;
    float luckBias = 0.f;    // poids effectif = weight * (1 + luck * luckBias)  (objets rares : biais > 0)
};

struct LootTable {
    std::string id;
    int rollsMin = 1;
    int rollsMax = 1;
    std::vector<LootEntry> entries;      // tirage pondere
    std::vector<LootEntry> guaranteed;   // toujours donnes (weight = probabilite 0..1, 1 = certain)
    int goldMin = 0;
    int goldMax = 0;
};

struct LootResult {
    std::vector<std::pair<std::string, int>> items;
    int gold = 0;
};

class LootRoller {
private:
    std::unordered_map<std::string, LootTable> m_tables;
    std::mt19937 m_rng{98765u};

    void rollInto(const LootTable& table, int level, float luck, int depth, LootResult& out);

public:
    void add(const LootTable& table) { m_tables[table.id] = table; }
    bool has(const std::string& id) const { return m_tables.count(id) > 0; }
    void setSeed(unsigned seed) { m_rng.seed(seed); }
    LootResult roll(const std::string& tableId, int level = 1, float luck = 0.f);

    // Donne le butin : objets (via la base si fournie) + or. Retourne ce qui n'a pas tenu (inventaire plein).
    std::vector<std::pair<std::string, int>> give(const LootResult& result, Inventory::Inventory& inventory,
                                                  const ItemDatabase* db = nullptr);

    bool loadFromJson(const nlohmann::json& j);   // tableau, ou {"tables": [...]}
    bool loadFromFile(const std::string& path);
};

}  // namespace RPG
}  // namespace win
