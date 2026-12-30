// win/Entity/Entity.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <win/Animation/AnimationSystem.hpp>
#include <win/Physics/CollisionSystem.hpp>
#include <win/Physics/PhysicsBackend.hpp>
#include <win/Physics/WorldPhysics.hpp>
#include <nlohmann/json.hpp>
#include <SimpleIni.h>
#include <string>
#include <memory>
#include <functional>
#include <typeindex>
#include <any>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cstdint>
#include <limits>

namespace win {

// Forward declarations
class Entity;
class EntityManager;

// =========================================================
// TYPES DE COLLISIONS
// =========================================================
enum class CollisionType {
    None,
    Box,
    Circle,
    Pixel
};

// =========================================================
// TYPES D'ENTITÉS
// =========================================================
enum class EntityType {
    Player,
    Enemy,
    NPC,
    Projectile,
    Item,
    Obstacle,
    Effect,
    Custom
};

// =========================================================
// TYPE D'EFFET DE DÉGÂTS
// =========================================================
enum class DamageEffectType {
    None,        // aucun effet auto – le jeu gère lui-même
    FlashColor,  // flash de couleur (rouge par défaut)
    SwapSprite   // remplace temporairement la texture par une autre
};

// =========================================================
// COMPOSANT GÉNÉRIQUE DE BASE
// =========================================================
struct Component {
    virtual ~Component() = default;
    virtual nlohmann::json toJson() const { return nlohmann::json(); }
    virtual bool fromJson(const nlohmann::json& j) { return true; }
    virtual void toIni(CSimpleIniA& ini, const std::string& section) const {}
    virtual bool fromIni(CSimpleIniA& ini, const std::string& section) { return true; }
};

// =========================================================
// COMPOSANT SANTÉ (Health)
// =========================================================
struct HealthComponent : Component {
    float health = 100.f;
    float maxHealth = 100.f;
    bool invincible = false;
    float invincibleTimer = 0.f;

    nlohmann::json toJson() const override {
        nlohmann::json j;
        j["health"] = health;
        j["maxHealth"] = maxHealth;
        return j;
    }

    bool fromJson(const nlohmann::json& j) override {
        health = j.value("health", 100.f);
        maxHealth = j.value("maxHealth", 100.f);
        return true;
    }

    void toIni(CSimpleIniA& ini, const std::string& section) const override {
        ini.SetDoubleValue(section.c_str(), "health", health);
        ini.SetDoubleValue(section.c_str(), "maxHealth", maxHealth);
    }

    bool fromIni(CSimpleIniA& ini, const std::string& section) override {
        health = (float)ini.GetDoubleValue(section.c_str(), "health", 100.0);
        maxHealth = (float)ini.GetDoubleValue(section.c_str(), "maxHealth", 100.0);
        return true;
    }
};

// =========================================================
// COMPOSANT MANA
// =========================================================
struct ManaComponent : Component {
    float mana = 100.f;
    float maxMana = 100.f;
    float regenRate = 0.f;

    nlohmann::json toJson() const override {
        nlohmann::json j;
        j["mana"] = mana;
        j["maxMana"] = maxMana;
        j["regenRate"] = regenRate;
        return j;
    }

    bool fromJson(const nlohmann::json& j) override {
        mana = j.value("mana", 100.f);
        maxMana = j.value("maxMana", 100.f);
        regenRate = j.value("regenRate", 0.f);
        return true;
    }

    void toIni(CSimpleIniA& ini, const std::string& section) const override {
        ini.SetDoubleValue(section.c_str(), "mana", mana);
        ini.SetDoubleValue(section.c_str(), "maxMana", maxMana);
        ini.SetDoubleValue(section.c_str(), "regenRate", regenRate);
    }

    bool fromIni(CSimpleIniA& ini, const std::string& section) override {
        mana = (float)ini.GetDoubleValue(section.c_str(), "mana", 100.0);
        maxMana = (float)ini.GetDoubleValue(section.c_str(), "maxMana", 100.0);
        regenRate = (float)ini.GetDoubleValue(section.c_str(), "regenRate", 0.0);
        return true;
    }
};

// =========================================================
// COMPOSANT EXPÉRIENCE
// =========================================================
struct ExperienceComponent : Component {
    int level = 1;
    int exp = 0;
    int expNeeded = 100;

    nlohmann::json toJson() const override {
        nlohmann::json j;
        j["level"] = level;
        j["exp"] = exp;
        j["expNeeded"] = expNeeded;
        return j;
    }

    bool fromJson(const nlohmann::json& j) override {
        level = j.value("level", 1);
        exp = j.value("exp", 0);
        expNeeded = j.value("expNeeded", 100);
        return true;
    }

    void toIni(CSimpleIniA& ini, const std::string& section) const override {
        ini.SetLongValue(section.c_str(), "level", level);
        ini.SetLongValue(section.c_str(), "exp", exp);
        ini.SetLongValue(section.c_str(), "expNeeded", expNeeded);
    }

    bool fromIni(CSimpleIniA& ini, const std::string& section) override {
        level = (int)ini.GetLongValue(section.c_str(), "level", 1);
        exp = (int)ini.GetLongValue(section.c_str(), "exp", 0);
        expNeeded = (int)ini.GetLongValue(section.c_str(), "expNeeded", 100);
        return true;
    }
};

// =========================================================
// COMPOSANT COMBAT
// =========================================================
struct CombatComponent : Component {
    float damage = 10.f;
    float defense = 0.f;
    float criticalChance = 0.05f;
    float criticalDamage = 1.5f;
    float attackSpeed = 1.f;

    nlohmann::json toJson() const override {
        nlohmann::json j;
        j["damage"] = damage;
        j["defense"] = defense;
        j["criticalChance"] = criticalChance;
        j["criticalDamage"] = criticalDamage;
        j["attackSpeed"] = attackSpeed;
        return j;
    }

    bool fromJson(const nlohmann::json& j) override {
        damage = j.value("damage", 10.f);
        defense = j.value("defense", 0.f);
        criticalChance = j.value("criticalChance", 0.05f);
        criticalDamage = j.value("criticalDamage", 1.5f);
        attackSpeed = j.value("attackSpeed", 1.f);
        return true;
    }

    void toIni(CSimpleIniA& ini, const std::string& section) const override {
        ini.SetDoubleValue(section.c_str(), "damage", damage);
        ini.SetDoubleValue(section.c_str(), "defense", defense);
        ini.SetDoubleValue(section.c_str(), "criticalChance", criticalChance);
        ini.SetDoubleValue(section.c_str(), "criticalDamage", criticalDamage);
        ini.SetDoubleValue(section.c_str(), "attackSpeed", attackSpeed);
    }

    bool fromIni(CSimpleIniA& ini, const std::string& section) override {
        damage = (float)ini.GetDoubleValue(section.c_str(), "damage", 10.0);
        defense = (float)ini.GetDoubleValue(section.c_str(), "defense", 0.0);
        criticalChance = (float)ini.GetDoubleValue(section.c_str(), "criticalChance", 0.05);
        criticalDamage = (float)ini.GetDoubleValue(section.c_str(), "criticalDamage", 1.5);
        attackSpeed = (float)ini.GetDoubleValue(section.c_str(), "attackSpeed", 1.0);
        return true;
    }
};

// =========================================================
// COMPOSANT MOUVEMENT
// =========================================================
struct MovementComponent : Component {
    float speed = 100.f;
    float maxSpeed = 200.f;
    float acceleration = 0.f;
    float deceleration = 0.f;

    nlohmann::json toJson() const override {
        nlohmann::json j;
        j["speed"] = speed;
        j["maxSpeed"] = maxSpeed;
        j["acceleration"] = acceleration;
        j["deceleration"] = deceleration;
        return j;
    }

    bool fromJson(const nlohmann::json& j) override {
        speed = j.value("speed", 100.f);
        maxSpeed = j.value("maxSpeed", 200.f);
        acceleration = j.value("acceleration", 0.f);
        deceleration = j.value("deceleration", 0.f);
        return true;
    }

    void toIni(CSimpleIniA& ini, const std::string& section) const override {
        ini.SetDoubleValue(section.c_str(), "speed", speed);
        ini.SetDoubleValue(section.c_str(), "maxSpeed", maxSpeed);
        ini.SetDoubleValue(section.c_str(), "acceleration", acceleration);
        ini.SetDoubleValue(section.c_str(), "deceleration", deceleration);
    }

    bool fromIni(CSimpleIniA& ini, const std::string& section) override {
        speed = (float)ini.GetDoubleValue(section.c_str(), "speed", 100.0);
        maxSpeed = (float)ini.GetDoubleValue(section.c_str(), "maxSpeed", 200.0);
        acceleration = (float)ini.GetDoubleValue(section.c_str(), "acceleration", 0.0);
        deceleration = (float)ini.GetDoubleValue(section.c_str(), "deceleration", 0.0);
        return true;
    }
};

// =========================================================
// COMPOSANT SPRITE
// =========================================================
struct SpriteComponent : Component {
    std::string textureId;
    sf::IntRect textureRect;
    sf::Color color = sf::Color::White;
    bool visible = true;
    int zOrder = 0;
    bool flipX = false;
    bool flipY = false;

    nlohmann::json toJson() const override {
        nlohmann::json j;
        j["textureId"] = textureId;
        j["visible"] = visible;
        j["zOrder"] = zOrder;
        return j;
    }

    bool fromJson(const nlohmann::json& j) override {
        textureId = j.value("textureId", "");
        visible = j.value("visible", true);
        zOrder = j.value("zOrder", 0);
        return true;
    }

    void toIni(CSimpleIniA& ini, const std::string& section) const override {
        ini.SetValue(section.c_str(), "textureId", textureId.c_str());
        ini.SetBoolValue(section.c_str(), "visible", visible);
        ini.SetLongValue(section.c_str(), "zOrder", zOrder);
    }

    bool fromIni(CSimpleIniA& ini, const std::string& section) override {
        textureId = ini.GetValue(section.c_str(), "textureId", "");
        visible = ini.GetBoolValue(section.c_str(), "visible", true);
        zOrder = (int)ini.GetLongValue(section.c_str(), "zOrder", 0);
        return true;
    }
};

// =========================================================
// COMPOSANT PHYSIQUE
// =========================================================
struct PhysicsComponent : Component {
    float gravity = 0.f;
    float friction = 0.98f;
    float bounciness = 0.f;
    float mass = 1.f;
    bool isGrounded = false;
    bool affectedByGravity = true;
    bool affectedByFriction = true;

    nlohmann::json toJson() const override {
        nlohmann::json j;
        j["gravity"] = gravity;
        j["friction"] = friction;
        j["bounciness"] = bounciness;
        j["mass"] = mass;
        j["affectedByGravity"] = affectedByGravity;
        j["affectedByFriction"] = affectedByFriction;
        return j;
    }

    bool fromJson(const nlohmann::json& j) override {
        gravity = j.value("gravity", 0.f);
        friction = j.value("friction", 0.98f);
        bounciness = j.value("bounciness", 0.f);
        mass = j.value("mass", 1.f);
        affectedByGravity = j.value("affectedByGravity", true);
        affectedByFriction = j.value("affectedByFriction", true);
        return true;
    }

    void toIni(CSimpleIniA& ini, const std::string& section) const override {
        ini.SetDoubleValue(section.c_str(), "gravity", gravity);
        ini.SetDoubleValue(section.c_str(), "friction", friction);
        ini.SetDoubleValue(section.c_str(), "bounciness", bounciness);
        ini.SetDoubleValue(section.c_str(), "mass", mass);
        ini.SetBoolValue(section.c_str(), "affectedByGravity", affectedByGravity);
        ini.SetBoolValue(section.c_str(), "affectedByFriction", affectedByFriction);
    }

    bool fromIni(CSimpleIniA& ini, const std::string& section) override {
        gravity = (float)ini.GetDoubleValue(section.c_str(), "gravity", 0.0);
        friction = (float)ini.GetDoubleValue(section.c_str(), "friction", 0.98);
        bounciness = (float)ini.GetDoubleValue(section.c_str(), "bounciness", 0.0);
        mass = (float)ini.GetDoubleValue(section.c_str(), "mass", 1.0);
        affectedByGravity = ini.GetBoolValue(section.c_str(), "affectedByGravity", true);
        affectedByFriction = ini.GetBoolValue(section.c_str(), "affectedByFriction", true);
        return true;
    }
};

// =========================================================
// COMPOSANT COLLISION
// =========================================================
struct CollisionComponent : Component {
    CollisionType type = CollisionType::Box;
    sf::Vector2f offset = {0.f, 0.f};
    sf::Vector2f size = {0.f, 0.f};
    float radius = 0.f;
    bool isTrigger = false;

    nlohmann::json toJson() const override {
        nlohmann::json j;
        j["type"] = static_cast<int>(type);
        j["offset"] = {{"x", offset.x}, {"y", offset.y}};
        j["size"] = {{"x", size.x}, {"y", size.y}};
        j["radius"] = radius;
        j["isTrigger"] = isTrigger;
        return j;
    }

    bool fromJson(const nlohmann::json& j) override {
        type = static_cast<CollisionType>(j.value("type", 0));
        if (j.contains("offset")) {
            offset.x = j["offset"].value("x", 0.f);
            offset.y = j["offset"].value("y", 0.f);
        }
        if (j.contains("size")) {
            size.x = j["size"].value("x", 0.f);
            size.y = j["size"].value("y", 0.f);
        }
        radius = j.value("radius", 0.f);
        isTrigger = j.value("isTrigger", false);
        return true;
    }

    void toIni(CSimpleIniA& ini, const std::string& section) const override {
        ini.SetLongValue(section.c_str(), "type", static_cast<int>(type));
        ini.SetDoubleValue(section.c_str(), "offsetX", offset.x);
        ini.SetDoubleValue(section.c_str(), "offsetY", offset.y);
        ini.SetDoubleValue(section.c_str(), "sizeX", size.x);
        ini.SetDoubleValue(section.c_str(), "sizeY", size.y);
        ini.SetDoubleValue(section.c_str(), "radius", radius);
        ini.SetBoolValue(section.c_str(), "isTrigger", isTrigger);
    }

    bool fromIni(CSimpleIniA& ini, const std::string& section) override {
        type = static_cast<CollisionType>(ini.GetLongValue(section.c_str(), "type", 0));
        offset.x = (float)ini.GetDoubleValue(section.c_str(), "offsetX", 0.0);
        offset.y = (float)ini.GetDoubleValue(section.c_str(), "offsetY", 0.0);
        size.x = (float)ini.GetDoubleValue(section.c_str(), "sizeX", 0.0);
        size.y = (float)ini.GetDoubleValue(section.c_str(), "sizeY", 0.0);
        radius = (float)ini.GetDoubleValue(section.c_str(), "radius", 0.0);
        isTrigger = ini.GetBoolValue(section.c_str(), "isTrigger", false);
        return true;
    }
};

// =========================================================
// COMPOSANT TIMER
// =========================================================
struct TimerComponent : Component {
    float lifeTimer = -1.f;
    float flashTimer = 0.f;
    sf::Color flashColor = sf::Color::White;

    nlohmann::json toJson() const override {
        nlohmann::json j;
        j["lifeTimer"] = lifeTimer;
        return j;
    }

    bool fromJson(const nlohmann::json& j) override {
        lifeTimer = j.value("lifeTimer", -1.f);
        return true;
    }

    void toIni(CSimpleIniA& ini, const std::string& section) const override {
        ini.SetDoubleValue(section.c_str(), "lifeTimer", lifeTimer);
    }

    bool fromIni(CSimpleIniA& ini, const std::string& section) override {
        lifeTimer = (float)ini.GetDoubleValue(section.c_str(), "lifeTimer", -1.0);
        return true;
    }
};

// =========================================================
// COMPOSANT DONNÉES PERSONNALISÉES
// =========================================================
struct CustomDataComponent : Component {
    std::unordered_map<std::string, std::any> data;

    template<typename T>
    void set(const std::string& key, const T& value) {
        data[key] = value;
    }

    template<typename T>
    T get(const std::string& key, const T& defaultValue = T{}) const {
        auto it = data.find(key);
        if (it != data.end()) {
            try {
                return std::any_cast<T>(it->second);
            } catch (...) {}
        }
        return defaultValue;
    }

    bool has(const std::string& key) const {
        return data.find(key) != data.end();
    }

    void remove(const std::string& key) {
        data.erase(key);
    }
};

// =========================================================
// COMPORTEMENT PERSONNALISÉ
// =========================================================
class Behavior {
public:
    virtual ~Behavior() = default;
    virtual void onEnter(Entity& entity) {}
    virtual void onExit(Entity& entity) {}
    virtual void update(Entity& entity, float dt) {}
    virtual void onCollision(Entity& entity, Entity& other) {}
    virtual void onRender(Entity& entity, sf::RenderWindow& window) {}
    virtual void onDamage(Entity& entity, float amount, Entity* source) {}
    virtual void onDeath(Entity& entity) {}
    virtual void onHeal(Entity& entity, float amount) {}
    virtual void onLevelUp(Entity& entity, int newLevel) {}
    virtual void onExpGain(Entity& entity, int amount) {}
};

// =========================================================
// ENTITÉ PRINCIPALE
// =========================================================
class Entity {
protected:
    // =========================================================
    // TRANSFORMATIONS DE BASE
    // =========================================================
    sf::Vector2f m_position = {0.f, 0.f};
    sf::Vector2f m_previousPosition = {0.f, 0.f};
    sf::Vector2f m_velocity = {0.f, 0.f};
    sf::Vector2f m_acceleration = {0.f, 0.f};
    sf::Vector2f m_scale = {1.f, 1.f};
    float m_rotation = 0.f;
    float m_speed = 100.f;
    float m_maxSpeed = std::numeric_limits<float>::max();

    // =========================================================
    // IDENTIFICATION
    // =========================================================
    std::string m_tag = "";
    std::string m_name = "";
    EntityType m_type = EntityType::Custom;
    bool m_active = true;
    bool m_visible = true;
    int m_zOrder = 0;

    // =========================================================
    // MULTI-TAGS
    // =========================================================
    std::vector<std::string> m_tags;

    // =========================================================
    // ID UNIQUE
    // =========================================================
    uint64_t m_uniqueId = 0;
    static uint64_t s_nextId;

    // =========================================================
    // RENDU
    // =========================================================
    sf::Sprite m_sprite;
    sf::RectangleShape m_rect;
    sf::CircleShape m_circle;
    std::unique_ptr<AnimationSystem> m_anim;
    Physics::WorldPhysics* m_worldPhysics = nullptr;
    std::string m_worldPhysicsBodyTag;
    Physics::CollisionSystem* m_collisionSystem = nullptr;
    std::string m_collisionSystemColliderTag;
    Physics::BodyType m_collisionSystemBodyType = Physics::BodyType::Dynamic;
    std::string m_worldColliderAnimation;
    int m_worldColliderFrame = -1;
    sf::Vector2f m_worldColliderScale{1.f, 1.f};
    bool m_spriteSet = false;
    bool m_flipX = false;
    bool m_flipY = false;

    // =========================================================
    // COMPOSANTS STOCKÉS
    // =========================================================
    std::unordered_map<std::type_index, std::unique_ptr<Component>> m_components;

    // =========================================================
    // COMPORTEMENTS
    // =========================================================
    std::vector<std::unique_ptr<Behavior>> m_behaviors;

    // =========================================================
    // ÉTATS INTERNES
    // =========================================================
    bool m_invincible = false;
    float m_invincibleTimer = 0.f;
    float m_lifeTimer = -1.f;
    float m_flashTimer = 0.f;
    sf::Color m_originalColor = sf::Color::White;

    // =========================================================
    // EFFET DE DÉGÂTS (configurable)
    // =========================================================
    DamageEffectType m_damageEffectType = DamageEffectType::FlashColor;
    sf::Color        m_damageFlashColor = sf::Color::Red;
    float            m_damageFlashDuration = 0.1f;
    const sf::Texture* m_damageSwapTexture = nullptr;   // texture de remplacement
    const sf::Texture* m_originalTexture = nullptr;     // texture sauvegardée
    float            m_spriteSwapTimer = 0.f;

    bool  m_autoInvincibleOnDamage = true;
    float m_damageInvincibleDuration = 0.5f;
    bool  m_invincibleBlinks = true;

    // Variables physiques (conservées pour compatibilité)
    float m_gravity = 0.f;
    float m_friction = 0.98f;
    bool m_isGrounded = false;
    bool m_affectedByGravity = true;
    bool m_affectedByFriction = true;

    // Variables de collision (conservées pour compatibilité)
    CollisionType m_collisionType = CollisionType::None;
    sf::Vector2f m_collisionOffset = {0.f, 0.f};
    sf::Vector2f m_collisionSize = {0.f, 0.f};
    float m_collisionRadius = 0.f;
    bool m_isTrigger = false;
    std::function<void(Entity&)> m_onCollisionEnter;
    std::function<void(Entity&)> m_onCollisionExit;

    // Parent/enfants
    Entity* m_parent = nullptr;
    std::vector<Entity*> m_children;
    sf::Vector2f m_localOffset{0.f, 0.f};  // decalage de cet enfant par rapport a son parent

    enum class ShapeType { None, Sprite, Rectangle, Circle };
    ShapeType m_shapeType = ShapeType::None;

    // =========================================================
    // MÉTHODES INTERNES
    // =========================================================
    void updatePhysics(float dt);
    void updateWorldPhysics(float dt);
    void updateCollisionSystem(float dt);
    void syncAnimationColliders(bool force = false);
    void releaseWorldPhysicsBody() noexcept;
    void releaseCollisionSystemCollider() noexcept;
    bool refreshCollisionSystemCollider();
    void updateInvincibility(float dt);
    void updateLifeTimer(float dt);
    void updateFlash(float dt);
    void updateSpriteSwap(float dt);
    void updateChildren(float dt);

public:
    Entity();
    virtual ~Entity();

    Entity(Entity&&) noexcept;
    Entity& operator=(Entity&&) noexcept;

    // =========================================================
    // ID UNIQUE
    // =========================================================
    uint64_t getUniqueId() const { return m_uniqueId; }
    void setUniqueId(uint64_t id) { m_uniqueId = id; }
    static void resetNextId() { s_nextId = 1; }

    // =========================================================
    // MULTI-TAGS
    // =========================================================
    void addTag(const std::string& tag);
    void removeTag(const std::string& tag);
    bool hasTag(const std::string& tag) const;
    const std::vector<std::string>& getAllTags() const { return m_tags; }
    void clearTags();

    // =========================================================
    // COMPOSANTS STANDARDS (AJOUT SIMPLIFIÉ)
    // =========================================================
    HealthComponent& addHealthComponent(float maxHealth = 100.f);
    ManaComponent& addManaComponent(float maxMana = 100.f);
    ExperienceComponent& addExperienceComponent();
    CombatComponent& addCombatComponent();
    MovementComponent& addMovementComponent();
    SpriteComponent& addSpriteComponent();
    PhysicsComponent& addPhysicsComponent();
    CollisionComponent& addCollisionComponent();
    TimerComponent& addTimerComponent();
    CustomDataComponent& addCustomDataComponent();

    // =========================================================
    // COMPOSANTS GÉNÉRIQUES
    // =========================================================
    template<typename T, typename... Args>
    T& addComponent(Args&&... args) {
        static_assert(std::is_base_of<Component, T>::value, "T must derive from Component");
        auto component = std::make_unique<T>(std::forward<Args>(args)...);
        T& ref = *component;
        m_components[typeid(T)] = std::move(component);
        return ref;
    }

    template<typename T>
    T* getComponent() {
        auto it = m_components.find(typeid(T));
        if (it != m_components.end()) {
            return static_cast<T*>(it->second.get());
        }
        return nullptr;
    }

    template<typename T>
    const T* getComponent() const {
        auto it = m_components.find(typeid(T));
        if (it != m_components.end()) {
            return static_cast<const T*>(it->second.get());
        }
        return nullptr;
    }

    template<typename T>
    bool hasComponent() const {
        return m_components.find(typeid(T)) != m_components.end();
    }

    template<typename T>
    void removeComponent() {
        m_components.erase(typeid(T));
    }

    // =========================================================
    // RACCOURCIS COMPOSANTS
    // =========================================================
    HealthComponent* getHealth();
    ManaComponent* getMana();
    ExperienceComponent* getExperience();
    CombatComponent* getCombat();
    MovementComponent* getMovement();
    SpriteComponent* getSpriteComp();
    PhysicsComponent* getPhysics();
    const PhysicsComponent* getPhysics() const;
    CollisionComponent* getCollisionComp();
    TimerComponent* getTimer();
    CustomDataComponent* getCustomData();

    // =========================================================
    // MÉTHODES SANTÉ (RACCOURCIS)
    // =========================================================
    void setHealth(float health);
    float getHealth() const;
    void setMaxHealth(float maxHealth);
    float getMaxHealth() const;
    float getHealthPercent() const;
    void damage(float amount, Entity* source = nullptr);
    void heal(float amount);
    bool isDead() const;
    void setInvincible(bool invincible, float duration = -1.f);
    bool isInvincible() const;

    // =========================================================
    // MÉTHODES MANA (RACCOURCIS)
    // =========================================================
    void setMana(float mana);
    float getMana() const;
    void setMaxMana(float maxMana);
    float getMaxMana() const;
    float getManaPercent() const;
    void useMana(float amount);
    void restoreMana(float amount);

    // =========================================================
    // MÉTHODES EXPÉRIENCE (RACCOURCIS)
    // =========================================================
    void setLevel(int level);
    int getLevel() const;
    void addExp(int exp);
    int getExp() const;
    int getExpNeeded() const;

    // =========================================================
    // MÉTHODES COMBAT (RACCOURCIS)
    // =========================================================
    void setDamage(float damage);
    float getDamage() const;
    void setDefense(float defense);
    float getDefense() const;
    void setCriticalChance(float chance);
    float getCriticalChance() const;

    // =========================================================
    // MÉTHODES MOUVEMENT (RACCOURCIS)
    // =========================================================
    void setSpeed(float speed);
    float getSpeed() const;
    void setMaxSpeed(float maxSpeed);
    float getMaxSpeed() const;

    // =========================================================
    // COMPORTEMENTS
    // =========================================================
    void addBehavior(std::unique_ptr<Behavior> behavior);
    void removeBehavior(size_t index);
    void clearBehaviors();
    const std::vector<std::unique_ptr<Behavior>>& getBehaviors() const { return m_behaviors; }

    // =========================================================
    // CYCLE DE VIE
    // =========================================================
    virtual void onEnter();
    virtual void onExit();
    virtual void update(float dt);
    virtual void render(sf::RenderWindow& window);
    virtual void onCollision(Entity& other);
    void notifyCollisionEnter(Entity& other);
    void notifyCollisionExit(Entity& other);

    // =========================================================
    // RENDU
    // =========================================================
    void setSprite(const sf::Texture& texture, bool resetRect = true);
    void setSpriteRect(const sf::IntRect& rect);
    void createRect(float width, float height, const sf::Color& color);
    void createCircle(float radius, const sf::Color& color);
    void setTexture(const sf::Texture* texture, bool resetRect = true);

    // =========================================================
    // ANIMATIONS
    // =========================================================
    void addAnimationSpritesheet(const std::string& name, int frameWidth, int frameHeight,
                                  int frameCount, float fps, int row = 0, bool repeat = true);
    void addAnimationFrames(const std::string& name, std::vector<sf::Texture*> frames,
                             float fps, bool repeat = true);
    void addAnimation(const Animation& animation);
    void playAnimation(const std::string& name);
    void playAnimation(const std::string& name, bool loop);
    void stopAnimation();
    const std::string& getCurrentAnimation() const;
    void setAnimationSpeed(const std::string& name, float speed);
    // The WorldPhysics instance must outlive this Entity.
    bool bindWorldPhysics(
        Physics::WorldPhysics& world,
        const Physics::BodyConfig& config =
            Physics::BodyConfig{Physics::Box2DBodyType::Dynamic});
    void unbindWorldPhysics();
    bool isWorldPhysicsBound() const { return m_worldPhysics != nullptr; }
    const std::string& getWorldPhysicsBodyTag() const { return m_worldPhysicsBodyTag; }
    // Call after the owning WorldPhysics::step().
    void syncWorldPhysics();
    bool bindCollisionSystem(
        Physics::CollisionSystem& system,
        Physics::BodyType type = Physics::BodyType::Dynamic);
    void unbindCollisionSystem();
    bool isCollisionSystemBound() const {
        return m_collisionSystem != nullptr && !m_collisionSystemColliderTag.empty();
    }
    bool isPhysicsBound() const {
        return isWorldPhysicsBound() || isCollisionSystemBound();
    }
    Physics::PhysicsBackend getPhysicsBackend() const {
        return isWorldPhysicsBound() ? Physics::PhysicsBackend::WorldPhysics :
               isCollisionSystemBound() ? Physics::PhysicsBackend::CollisionSystem :
                                          Physics::PhysicsBackend::Legacy;
    }
    const std::string& getCollisionSystemColliderTag() const {
        return m_collisionSystemColliderTag;
    }
    // Call after the owning CollisionSystem::update().
    void syncCollisionSystem();

    // =========================================================
    // POSITION ET MOUVEMENT
    // =========================================================
    void setPosition(float x, float y);
    void setPosition(const sf::Vector2f& pos);
    void move(float x, float y);
    void move(const sf::Vector2f& offset);
    sf::Vector2f getPosition() const;
    sf::Vector2f getPreviousPosition() const;

    void setVelocity(float x, float y);
    void setVelocity(const sf::Vector2f& vel);
    void addVelocity(float x, float y);
    void addVelocity(const sf::Vector2f& vel);
    sf::Vector2f getVelocity() const;

    void setAcceleration(float x, float y);
    void setAcceleration(const sf::Vector2f& acc);
    sf::Vector2f getAcceleration() const;

    void setScale(float x, float y);
    void setScale(const sf::Vector2f& scale);
    sf::Vector2f getScale() const;

    void setRotation(float angle);
    float getRotation() const;
    void rotate(float angle);

    void setFlipX(bool flip);
    void setFlipY(bool flip);
    bool getFlipX() const;
    bool getFlipY() const;

    // =========================================================
    // ÉTAT
    // =========================================================
    void setTag(const std::string& tag);
    const std::string& getTag() const;
    void setName(const std::string& name);
    const std::string& getName() const;
    void setType(EntityType type);
    EntityType getType() const;
    void setActive(bool active);
    bool isActive() const;
    void setVisible(bool visible);
    bool isVisible() const;
    void setZOrder(int z);
    int getZOrder() const;

    // =========================================================
    // PHYSIQUE (RACCOURCIS)
    // =========================================================
    void setGravity(float gravity);
    float getGravity() const;
    void setFriction(float friction);
    float getFriction() const;
    void setGrounded(bool grounded);
    bool isGrounded() const;
    void setAffectedByGravity(bool affected);
    bool isAffectedByGravity() const;
    void setAffectedByFriction(bool affected);
    bool isAffectedByFriction() const;
    void applyForce(const sf::Vector2f& force);
    void applyImpulse(const sf::Vector2f& impulse);

    // =========================================================
    // COLLISION (RACCOURCIS)
    // =========================================================
    void setCollisionBox(const sf::Vector2f& size, const sf::Vector2f& offset = {0.f, 0.f});
    void setCollisionCircle(float radius, const sf::Vector2f& offset = {0.f, 0.f});
    void setCollisionType(CollisionType type);
    CollisionType getCollisionType() const;
    sf::FloatRect getCollisionBounds() const;
    float getCollisionRadius() const;
    sf::Vector2f getCollisionCenter() const;
    bool checkCollision(const Entity& other) const;
    void setTrigger(bool isTrigger);
    bool isTrigger() const;
    void setOnCollisionEnter(std::function<void(Entity&)> callback);
    void setOnCollisionExit(std::function<void(Entity&)> callback);

    // =========================================================
    // TIMERS (RACCOURCIS)
    // =========================================================
    void setLifeTimer(float seconds);
    void flash(const sf::Color& color, float duration);
    void stopFlash();

    // =========================================================
    // CONFIGURATION DE L'EFFET DE DÉGÂTS
    // =========================================================
    void setDamageEffectType(DamageEffectType type) { m_damageEffectType = type; }
    void setDamageFlashColor(const sf::Color& color) { m_damageFlashColor = color; }
    void setDamageFlashDuration(float duration) { m_damageFlashDuration = duration; }
    void setDamageSwapTexture(const sf::Texture& tex) { m_damageSwapTexture = &tex; }

    void setAutoInvincibleOnDamage(bool enabled) { m_autoInvincibleOnDamage = enabled; }
    void setDamageInvincibleDuration(float duration) { m_damageInvincibleDuration = duration; }
    void setInvincibleBlink(bool blink) { m_invincibleBlinks = blink; }

    // =========================================================
    // PARENT ET ENFANTS
    // =========================================================
    void setParent(Entity* parent);
    Entity* getParent() const;
    void addChild(Entity* child);
    void removeChild(Entity* child);
    void clearChildren();
    // Decalage d'un enfant par rapport a son parent (initialise a la position actuelle lors du rattachement)
    void setLocalOffset(const sf::Vector2f& offset) { m_localOffset = offset; }
    sf::Vector2f getLocalOffset() const { return m_localOffset; }
    const std::vector<Entity*>& getChildren() const;
    sf::Vector2f getWorldPosition() const;

    // =========================================================
    // UTILITAIRES
    // =========================================================
    sf::Sprite& getSprite();
    sf::RectangleShape& getRect();
    sf::CircleShape& getCircle();
    void setOriginCenter();
    void setOrigin(float x, float y);
    void setColor(const sf::Color& color);
    sf::Color getColor() const;
    void setAlpha(uint8_t alpha);
    void setOutline(float thickness, const sf::Color& color);

    float distanceTo(const Entity& other) const;
    float distanceTo(const sf::Vector2f& point) const;
    sf::Vector2f directionTo(const Entity& other) const;
    sf::Vector2f directionTo(const sf::Vector2f& point) const;

    // =========================================================
    // SNAPSHOT
    // =========================================================
    struct Snapshot {
        sf::Vector2f position;
        sf::Vector2f velocity;
        bool active;
    };
    Snapshot createSnapshot() const;
    void restoreSnapshot(const Snapshot& snapshot);

    // =========================================================
    // SÉRIALISATION
    // =========================================================
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    bool fromIni(CSimpleIniA& ini, const std::string& section);
};

} // namespace win
