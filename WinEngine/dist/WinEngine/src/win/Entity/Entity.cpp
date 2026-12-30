// win/Entity/Entity.cpp
#include <win/Entity/Entity.hpp>
#include <win/Utils/Logger.hpp>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <sstream>

namespace win {

namespace detail {
    inline sf::Texture& getDummyTexture(){
        static sf::Texture texture;
        if (texture.getSize().x == 0) {
            (void)texture.resize({1, 1});
        }
        return texture;
    }
}

namespace {

sf::Vector2f rotateAround(const sf::Vector2f& point, const sf::Vector2f& center,
                          float angleDegrees) {
    constexpr float degToRad = 3.14159265358979323846f / 180.f;
    const float angle = angleDegrees * degToRad;
    const float x = point.x - center.x;
    const float y = point.y - center.y;
    return {
        center.x + x * std::cos(angle) - y * std::sin(angle),
        center.y + x * std::sin(angle) + y * std::cos(angle)
    };
}

sf::Vector2f collisionSystemWorldOffset(const sf::Vector2f& offset,
                                        const sf::Vector2f& scale,
                                        bool flipX, bool flipY,
                                        float rotation) {
    const sf::Vector2f signedOffset{
        offset.x * scale.x * (flipX ? -1.f : 1.f),
        offset.y * scale.y * (flipY ? -1.f : 1.f)
    };
    return rotateAround(signedOffset, {0.f, 0.f}, rotation);
}

std::vector<Physics::ShapeConfig> makePhysicsShapes(
    const std::vector<AnimationFrameCollider>& colliders,
    const sf::Vector2f& pivot, const sf::Vector2f& scale) {
    std::vector<Physics::ShapeConfig> configs;
    configs.reserve(colliders.size());
    const float maxScale = std::max(std::abs(scale.x), std::abs(scale.y));
    const auto toBodyLocal = [&pivot, &scale](const sf::Vector2f& point,
                                               const sf::Vector2f& center,
                                               float rotation) {
        const sf::Vector2f rotated = rotateAround(point, center, rotation);
        return sf::Vector2f{
            (rotated.x - pivot.x) * scale.x,
            (rotated.y - pivot.y) * scale.y
        };
    };

    for (const auto& collider : colliders) {
        const auto& data = collider.shape;
        const sf::Vector2f center = data.offset + data.size / 2.f;
        Physics::ShapeConfig config;
        config.colliderName = collider.name;
        config.semantic = collider.semantic;
        config.isSensor = collider.semantic != "collision" &&
                          collider.semantic != "platform_collision" &&
                          collider.semantic != "pushbox";
        if (config.isSensor) {
            config.density = 0.f;
        }
        const float localRotation =
            scale.x * scale.y < 0.f ? -data.rotation : data.rotation;

        switch (data.type) {
        case Physics::CollisionShape::Box:
            config.type = Physics::Box2DShapeType::Box;
            config.size = {
                std::abs(data.size.x * scale.x),
                std::abs(data.size.y * scale.y)
            };
            config.offset = toBodyLocal(center, center, 0.f);
            config.angle = localRotation;
            break;
        case Physics::CollisionShape::Circle:
            config.type = Physics::Box2DShapeType::Circle;
            config.radius = data.radius * maxScale;
            config.offset = toBodyLocal(center, center, 0.f);
            break;
        case Physics::CollisionShape::Capsule:
            config.type = Physics::Box2DShapeType::Capsule;
            config.capsuleRadius = data.capsuleRadius * maxScale;
            config.capsuleHeight = data.capsuleHeight * maxScale;
            config.offset = toBodyLocal(center, center, 0.f);
            config.angle = localRotation;
            break;
        case Physics::CollisionShape::Polygon:
            config.type = Physics::Box2DShapeType::Polygon;
            config.offset = {};
            config.vertices.reserve(data.vertices.size());
            for (const auto& vertex : data.vertices) {
                config.vertices.push_back(toBodyLocal(
                    data.offset + vertex, center, data.rotation));
            }
            break;
        case Physics::CollisionShape::Line:
            config.type = Physics::Box2DShapeType::Edge;
            config.offset = {};
            config.start = toBodyLocal(data.offset + data.start, center, data.rotation);
            config.end = toBodyLocal(data.offset + data.end, center, data.rotation);
            break;
        case Physics::CollisionShape::Point:
            config.type = Physics::Box2DShapeType::Circle;
            config.offset = toBodyLocal(data.offset + data.point, center, data.rotation);
            config.radius = 0.5f * maxScale;
            config.isSensor = true;
            break;
        }
        configs.push_back(std::move(config));
    }
    return configs;
}

} // namespace

// =========================================================
// ID UNIQUE
// =========================================================
uint64_t Entity::s_nextId = 1;

Entity::Entity()
    : m_sprite(detail::getDummyTexture())
{
    // m_anim reste nullptr par defaut (unique_ptr) : il n'est alloue que
    // lors du premier vrai usage (addAnimationSpritesheet/addAnimationFrames/
    // playAnimation/setAnimationSpeed). Les entites qui n'animent jamais
    // rien (ex: Projectile) ne construisent donc plus d'AnimationSystem.
    m_uniqueId = s_nextId++;
    m_originalColor = sf::Color::White;
}

Entity::~Entity() {
    releaseWorldPhysicsBody();
    releaseCollisionSystemCollider();
    clearChildren();
    // Sinon le parent garde un pointeur vers cet objet detruit (use-after-free dans updateChildren/render).
    if (m_parent) {
        setParent(nullptr);
    }
    // unique_ptr se libère automatiquement
}

// =========================================================
// CONSTRUCTEUR DE DÉPLACEMENT ET ASSIGNATION PAR DÉPLACEMENT
// =========================================================

Entity::Entity(Entity&& other) noexcept
    : m_position(std::move(other.m_position))
    , m_previousPosition(std::move(other.m_previousPosition))
    , m_velocity(std::move(other.m_velocity))
    , m_acceleration(std::move(other.m_acceleration))
    , m_scale(std::move(other.m_scale))
    , m_rotation(other.m_rotation)
    , m_speed(other.m_speed)
    , m_maxSpeed(other.m_maxSpeed)
    , m_tag(std::move(other.m_tag))
    , m_name(std::move(other.m_name))
    , m_type(other.m_type)
    , m_active(other.m_active)
    , m_visible(other.m_visible)
    , m_zOrder(other.m_zOrder)
    , m_tags(std::move(other.m_tags))
    , m_uniqueId(other.m_uniqueId)
    , m_sprite(std::move(other.m_sprite))
    , m_rect(std::move(other.m_rect))
    , m_circle(std::move(other.m_circle))
    , m_anim(std::move(other.m_anim))
    , m_worldPhysics(other.m_worldPhysics)
    , m_worldPhysicsBodyTag(std::move(other.m_worldPhysicsBodyTag))
    , m_collisionSystem(other.m_collisionSystem)
    , m_collisionSystemColliderTag(std::move(other.m_collisionSystemColliderTag))
    , m_collisionSystemBodyType(other.m_collisionSystemBodyType)
    , m_worldColliderAnimation(std::move(other.m_worldColliderAnimation))
    , m_worldColliderFrame(other.m_worldColliderFrame)
    , m_worldColliderScale(other.m_worldColliderScale)
    , m_spriteSet(other.m_spriteSet)
    , m_flipX(other.m_flipX)
    , m_flipY(other.m_flipY)
    , m_components(std::move(other.m_components))
    , m_behaviors(std::move(other.m_behaviors))
    , m_invincible(other.m_invincible)
    , m_invincibleTimer(other.m_invincibleTimer)
    , m_lifeTimer(other.m_lifeTimer)
    , m_flashTimer(other.m_flashTimer)
    , m_originalColor(other.m_originalColor)
    , m_damageEffectType(other.m_damageEffectType)
    , m_damageFlashColor(other.m_damageFlashColor)
    , m_damageFlashDuration(other.m_damageFlashDuration)
    , m_damageSwapTexture(other.m_damageSwapTexture)
    , m_originalTexture(other.m_originalTexture)
    , m_spriteSwapTimer(other.m_spriteSwapTimer)
    , m_autoInvincibleOnDamage(other.m_autoInvincibleOnDamage)
    , m_damageInvincibleDuration(other.m_damageInvincibleDuration)
    , m_invincibleBlinks(other.m_invincibleBlinks)
    , m_gravity(other.m_gravity)
    , m_friction(other.m_friction)
    , m_isGrounded(other.m_isGrounded)
    , m_affectedByGravity(other.m_affectedByGravity)
    , m_affectedByFriction(other.m_affectedByFriction)
    , m_collisionType(other.m_collisionType)
    , m_collisionOffset(other.m_collisionOffset)
    , m_collisionSize(other.m_collisionSize)
    , m_collisionRadius(other.m_collisionRadius)
    , m_isTrigger(other.m_isTrigger)
    , m_onCollisionEnter(std::move(other.m_onCollisionEnter))
    , m_onCollisionExit(std::move(other.m_onCollisionExit))
    , m_parent(other.m_parent)
    , m_children(std::move(other.m_children))
    , m_shapeType(other.m_shapeType)
{
    other.m_parent = nullptr;
    other.m_children.clear();
    other.m_worldPhysics = nullptr;
    other.m_worldPhysicsBodyTag.clear();
    other.m_collisionSystem = nullptr;
    other.m_collisionSystemColliderTag.clear();
    other.m_worldColliderFrame = -1;
    // other.m_anim est maintenant nul (déplacé)
    // other.m_originalTexture, m_damageSwapTexture sont des pointeurs, ils pointent vers les mêmes textures (partagées)
}

Entity& Entity::operator=(Entity&& other) noexcept {
    if (this != &other) {
        releaseWorldPhysicsBody();
        releaseCollisionSystemCollider();
        m_position = std::move(other.m_position);
        m_previousPosition = std::move(other.m_previousPosition);
        m_velocity = std::move(other.m_velocity);
        m_acceleration = std::move(other.m_acceleration);
        m_scale = std::move(other.m_scale);
        m_rotation = other.m_rotation;
        m_speed = other.m_speed;
        m_maxSpeed = other.m_maxSpeed;
        m_tag = std::move(other.m_tag);
        m_name = std::move(other.m_name);
        m_type = other.m_type;
        m_active = other.m_active;
        m_visible = other.m_visible;
        m_zOrder = other.m_zOrder;
        m_tags = std::move(other.m_tags);
        m_uniqueId = other.m_uniqueId;
        m_sprite = std::move(other.m_sprite);
        m_rect = std::move(other.m_rect);
        m_circle = std::move(other.m_circle);
        m_anim = std::move(other.m_anim);
        m_worldPhysics = other.m_worldPhysics;
        m_worldPhysicsBodyTag = std::move(other.m_worldPhysicsBodyTag);
        m_collisionSystem = other.m_collisionSystem;
        m_collisionSystemColliderTag = std::move(other.m_collisionSystemColliderTag);
        m_collisionSystemBodyType = other.m_collisionSystemBodyType;
        m_worldColliderAnimation = std::move(other.m_worldColliderAnimation);
        m_worldColliderFrame = other.m_worldColliderFrame;
        m_worldColliderScale = other.m_worldColliderScale;
        m_spriteSet = other.m_spriteSet;
        m_flipX = other.m_flipX;
        m_flipY = other.m_flipY;
        m_components = std::move(other.m_components);
        m_behaviors = std::move(other.m_behaviors);
        m_invincible = other.m_invincible;
        m_invincibleTimer = other.m_invincibleTimer;
        m_lifeTimer = other.m_lifeTimer;
        m_flashTimer = other.m_flashTimer;
        m_originalColor = other.m_originalColor;
        m_damageEffectType = other.m_damageEffectType;
        m_damageFlashColor = other.m_damageFlashColor;
        m_damageFlashDuration = other.m_damageFlashDuration;
        m_damageSwapTexture = other.m_damageSwapTexture;
        m_originalTexture = other.m_originalTexture;
        m_spriteSwapTimer = other.m_spriteSwapTimer;
        m_autoInvincibleOnDamage = other.m_autoInvincibleOnDamage;
        m_damageInvincibleDuration = other.m_damageInvincibleDuration;
        m_invincibleBlinks = other.m_invincibleBlinks;
        m_gravity = other.m_gravity;
        m_friction = other.m_friction;
        m_isGrounded = other.m_isGrounded;
        m_affectedByGravity = other.m_affectedByGravity;
        m_affectedByFriction = other.m_affectedByFriction;
        m_collisionType = other.m_collisionType;
        m_collisionOffset = other.m_collisionOffset;
        m_collisionSize = other.m_collisionSize;
        m_collisionRadius = other.m_collisionRadius;
        m_isTrigger = other.m_isTrigger;
        m_onCollisionEnter = std::move(other.m_onCollisionEnter);
        m_onCollisionExit = std::move(other.m_onCollisionExit);
        m_parent = other.m_parent;
        m_children = std::move(other.m_children);
        m_shapeType = other.m_shapeType;

        other.m_parent = nullptr;
        other.m_children.clear();
        other.m_worldPhysics = nullptr;
        other.m_worldPhysicsBodyTag.clear();
        other.m_collisionSystem = nullptr;
        other.m_collisionSystemColliderTag.clear();
        other.m_worldColliderFrame = -1;
        // other.m_anim est maintenant nul
    }
    return *this;
}

// =========================================================
// MULTI-TAGS
// =========================================================
void Entity::addTag(const std::string& tag) {
    if (std::find(m_tags.begin(), m_tags.end(), tag) == m_tags.end()) {
        m_tags.push_back(tag);
    }
}

void Entity::removeTag(const std::string& tag) {
    auto it = std::remove(m_tags.begin(), m_tags.end(), tag);
    if (it != m_tags.end()) {
        m_tags.erase(it, m_tags.end());
    }
}

bool Entity::hasTag(const std::string& tag) const {
    return std::find(m_tags.begin(), m_tags.end(), tag) != m_tags.end();
}

void Entity::clearTags() {
    m_tags.clear();
}

// =========================================================
// COMPOSANTS STANDARDS (AJOUT SIMPLIFIÉ)
// =========================================================
HealthComponent& Entity::addHealthComponent(float maxHealth) {
    auto& comp = addComponent<HealthComponent>();
    comp.maxHealth = maxHealth;
    comp.health = maxHealth;
    return comp;
}

ManaComponent& Entity::addManaComponent(float maxMana) {
    auto& comp = addComponent<ManaComponent>();
    comp.maxMana = maxMana;
    comp.mana = maxMana;
    return comp;
}

ExperienceComponent& Entity::addExperienceComponent() {
    return addComponent<ExperienceComponent>();
}

CombatComponent& Entity::addCombatComponent() {
    return addComponent<CombatComponent>();
}

MovementComponent& Entity::addMovementComponent() {
    return addComponent<MovementComponent>();
}

SpriteComponent& Entity::addSpriteComponent() {
    return addComponent<SpriteComponent>();
}

PhysicsComponent& Entity::addPhysicsComponent() {
    return addComponent<PhysicsComponent>();
}

CollisionComponent& Entity::addCollisionComponent() {
    return addComponent<CollisionComponent>();
}

TimerComponent& Entity::addTimerComponent() {
    return addComponent<TimerComponent>();
}

CustomDataComponent& Entity::addCustomDataComponent() {
    return addComponent<CustomDataComponent>();
}

// =========================================================
// RACCOURCIS COMPOSANTS
// =========================================================
HealthComponent* Entity::getHealth() {
    return getComponent<HealthComponent>();
}

ManaComponent* Entity::getMana() {
    return getComponent<ManaComponent>();
}

ExperienceComponent* Entity::getExperience() {
    return getComponent<ExperienceComponent>();
}

CombatComponent* Entity::getCombat() {
    return getComponent<CombatComponent>();
}

MovementComponent* Entity::getMovement() {
    return getComponent<MovementComponent>();
}

SpriteComponent* Entity::getSpriteComp() {
    return getComponent<SpriteComponent>();
}

PhysicsComponent* Entity::getPhysics() {
    return getComponent<PhysicsComponent>();
}

const PhysicsComponent* Entity::getPhysics() const {
    return getComponent<PhysicsComponent>();
}

CollisionComponent* Entity::getCollisionComp() {
    return getComponent<CollisionComponent>();
}

TimerComponent* Entity::getTimer() {
    return getComponent<TimerComponent>();
}

CustomDataComponent* Entity::getCustomData() {
    return getComponent<CustomDataComponent>();
}

// =========================================================
// MÉTHODES SANTÉ
// =========================================================
void Entity::setHealth(float health) {
    auto* comp = getHealth();
    if (comp) {
        comp->health = std::max(0.f, std::min(health, comp->maxHealth));
    }
}

float Entity::getHealth() const {
    auto* comp = getComponent<HealthComponent>();
    return comp ? comp->health : 0.f;
}

void Entity::setMaxHealth(float maxHealth) {
    auto* comp = getHealth();
    if (comp) {
        comp->maxHealth = maxHealth;
        if (comp->health > maxHealth) comp->health = maxHealth;
    }
}

float Entity::getMaxHealth() const {
    auto* comp = getComponent<HealthComponent>();
    return comp ? comp->maxHealth : 0.f;
}

float Entity::getHealthPercent() const {
    auto* comp = getComponent<HealthComponent>();
    return comp ? comp->health / comp->maxHealth : 0.f;
}

// =========================================================
// DAMAGE (configurable)
// =========================================================
void Entity::damage(float amount, Entity* source) {
    if (m_invincible) return;

    auto* health = getHealth();
    auto* combat = getCombat();
    if (!health) return;

    float finalDamage = amount;
    if (combat) {
        finalDamage = std::max(1.f, amount - combat->defense);
    }

    health->health -= finalDamage;

    if (health->health <= 0.f) {
        health->health = 0.f;
        for (auto& behavior : m_behaviors) behavior->onDeath(*this);
    }

    for (auto& behavior : m_behaviors) behavior->onDamage(*this, finalDamage, source);

    // Effet visuel configurable
    switch (m_damageEffectType) {
        case DamageEffectType::FlashColor:
            flash(m_damageFlashColor, m_damageFlashDuration);
            break;
        case DamageEffectType::SwapSprite:
            if (m_damageSwapTexture && m_spriteSet) {
                m_originalTexture = &m_sprite.getTexture(); // sauvegarde
                m_sprite.setTexture(*m_damageSwapTexture);
                m_spriteSwapTimer = m_damageFlashDuration;
            }
            break;
        case DamageEffectType::None:
        default:
            break;
    }

    if (m_autoInvincibleOnDamage) {
        setInvincible(true, m_damageInvincibleDuration);
    }
}

void Entity::heal(float amount) {
    auto* health = getHealth();
    if (health) {
        health->health = std::min(health->maxHealth, health->health + amount);
        for (auto& behavior : m_behaviors) {
            behavior->onHeal(*this, amount);
        }
    }
}

bool Entity::isDead() const {
    // Avant : "!comp ||" -> toute entite SANS composant de sante etait consideree morte, donc
    // supprimee des la fin du premier update() (autoRemoveDead est actif par defaut) :
    // projectiles, objets et decors disparaissaient. Sans sante, une entite ne peut pas mourir.
    auto* comp = getComponent<HealthComponent>();
    return comp && comp->health <= 0.f;
}

void Entity::setInvincible(bool invincible, float duration) {
    m_invincible = invincible;
    if (duration > 0.f) {
        m_invincibleTimer = duration;
    }
}

bool Entity::isInvincible() const {
    return m_invincible;
}

// =========================================================
// MÉTHODES MANA
// =========================================================
void Entity::setMana(float mana) {
    auto* comp = getMana();
    if (comp) {
        comp->mana = std::max(0.f, std::min(mana, comp->maxMana));
    }
}

float Entity::getMana() const {
    auto* comp = getComponent<ManaComponent>();
    return comp ? comp->mana : 0.f;
}

void Entity::setMaxMana(float maxMana) {
    auto* comp = getMana();
    if (comp) {
        comp->maxMana = maxMana;
        if (comp->mana > maxMana) comp->mana = maxMana;
    }
}

float Entity::getMaxMana() const {
    auto* comp = getComponent<ManaComponent>();
    return comp ? comp->maxMana : 0.f;
}

float Entity::getManaPercent() const {
    auto* comp = getComponent<ManaComponent>();
    return comp ? comp->mana / comp->maxMana : 0.f;
}

void Entity::useMana(float amount) {
    auto* comp = getMana();
    if (comp) {
        comp->mana = std::max(0.f, comp->mana - amount);
    }
}

void Entity::restoreMana(float amount) {
    auto* comp = getMana();
    if (comp) {
        comp->mana = std::min(comp->maxMana, comp->mana + amount);
    }
}

// =========================================================
// MÉTHODES EXPÉRIENCE
// =========================================================
void Entity::setLevel(int level) {
    auto* comp = getExperience();
    if (comp) {
        comp->level = level;
    }
}

int Entity::getLevel() const {
    auto* comp = getComponent<ExperienceComponent>();
    return comp ? comp->level : 1;
}

void Entity::addExp(int exp) {
    auto* comp = getExperience();
    if (comp) {
        comp->exp += exp;
        for (auto& behavior : m_behaviors) {
            behavior->onExpGain(*this, exp);
        }
        while (comp->exp >= comp->expNeeded) {
            comp->exp -= comp->expNeeded;
            comp->level++;
            comp->expNeeded = 100 + (comp->level - 1) * 50;
            for (auto& behavior : m_behaviors) {
                behavior->onLevelUp(*this, comp->level);
            }
        }
    }
}

int Entity::getExp() const {
    auto* comp = getComponent<ExperienceComponent>();
    return comp ? comp->exp : 0;
}

int Entity::getExpNeeded() const {
    auto* comp = getComponent<ExperienceComponent>();
    return comp ? comp->expNeeded : 100;
}

// =========================================================
// MÉTHODES COMBAT
// =========================================================
void Entity::setDamage(float damage) {
    auto* comp = getCombat();
    if (comp) comp->damage = damage;
}

float Entity::getDamage() const {
    auto* comp = getComponent<CombatComponent>();
    return comp ? comp->damage : 10.f;
}

void Entity::setDefense(float defense) {
    auto* comp = getCombat();
    if (comp) comp->defense = defense;
}

float Entity::getDefense() const {
    auto* comp = getComponent<CombatComponent>();
    return comp ? comp->defense : 0.f;
}

void Entity::setCriticalChance(float chance) {
    auto* comp = getCombat();
    if (comp) comp->criticalChance = chance;
}

float Entity::getCriticalChance() const {
    auto* comp = getComponent<CombatComponent>();
    return comp ? comp->criticalChance : 0.05f;
}

// =========================================================
// MÉTHODES MOUVEMENT
// =========================================================
void Entity::setSpeed(float speed) {
    m_speed = speed;
    auto* comp = getMovement();
    if (comp) comp->speed = speed;
}

float Entity::getSpeed() const {
    auto* comp = getComponent<MovementComponent>();
    return comp ? comp->speed : m_speed;
}

void Entity::setMaxSpeed(float maxSpeed) {
    m_maxSpeed = maxSpeed;
    auto* comp = getMovement();
    if (comp) comp->maxSpeed = maxSpeed;
}

float Entity::getMaxSpeed() const {
    auto* comp = getComponent<MovementComponent>();
    return comp ? comp->maxSpeed : m_maxSpeed;
}

// =========================================================
// COMPORTEMENTS
// =========================================================
void Entity::addBehavior(std::unique_ptr<Behavior> behavior) {
    if (behavior) {
        behavior->onEnter(*this);
        m_behaviors.push_back(std::move(behavior));
    }
}

void Entity::removeBehavior(size_t index) {
    if (index < m_behaviors.size()) {
        m_behaviors[index]->onExit(*this);
        m_behaviors.erase(m_behaviors.begin() + index);
    }
}

void Entity::clearBehaviors() {
    for (auto& behavior : m_behaviors) {
        behavior->onExit(*this);
    }
    m_behaviors.clear();
}

// =========================================================
// CYCLE DE VIE
// =========================================================
void Entity::onEnter() {
    for (auto& behavior : m_behaviors) {
        behavior->onEnter(*this);
    }
}

void Entity::onExit() {
    for (auto& behavior : m_behaviors) {
        behavior->onExit(*this);
    }
}

void Entity::update(float dt) {
    if (!m_active) return;

    if (isWorldPhysicsBound()) {
        updateWorldPhysics(dt);
    } else if (isCollisionSystemBound()) {
        updateCollisionSystem(dt);
    } else {
        updatePhysics(dt);
    }
    updateInvincibility(dt);
    updateLifeTimer(dt);
    updateFlash(dt);
    updateSpriteSwap(dt);   // <-- nouveau
    updateChildren(dt);

    if (m_spriteSet && m_anim) {
        m_anim->update(dt, m_sprite);
    }
    if (isWorldPhysicsBound()) {
        syncAnimationColliders();
    }

    auto* timerComp = getTimer();
    if (timerComp && timerComp->lifeTimer > 0.f) {
        timerComp->lifeTimer -= dt;
        if (timerComp->lifeTimer <= 0.f) {
            setActive(false);
        }
    }

    for (auto& behavior : m_behaviors) {
        behavior->update(*this, dt);
    }
}

void Entity::updateWorldPhysics(float dt) {
    m_previousPosition = m_position;
    if (!m_worldPhysics || !m_worldPhysics->exists(m_worldPhysicsBodyTag)) return;

    sf::Vector2f velocity = m_worldPhysics->getLinearVelocity(m_worldPhysicsBodyTag);
    velocity += m_acceleration * dt;
    const float speed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
    const float maxSpeed = getMaxSpeed();
    if (speed > maxSpeed && speed > 0.f) {
        velocity = velocity / speed * maxSpeed;
    }
    m_worldPhysics->setLinearVelocity(m_worldPhysicsBodyTag, velocity);
    m_velocity = velocity;
}

void Entity::updateCollisionSystem(float dt) {
    m_previousPosition = m_position;
    Physics::Collider* collider =
        m_collisionSystem ? m_collisionSystem->getCollider(m_collisionSystemColliderTag) : nullptr;
    if (!collider) {
        updatePhysics(dt);
        return;
    }

    const auto* physics = getPhysics();
    if (physics && physics->affectedByGravity) {
        m_velocity.y += physics->gravity * dt;
    } else if (m_affectedByGravity) {
        m_velocity.y += m_gravity * dt;
    }
    m_velocity += m_acceleration * dt;

    const float speed = std::sqrt(m_velocity.x * m_velocity.x + m_velocity.y * m_velocity.y);
    const float maxSpeed = getMaxSpeed();
    if (speed > maxSpeed && speed > 0.f) {
        m_velocity = m_velocity / speed * maxSpeed;
    }

    collider->velocity = m_velocity;
    collider->acceleration = {0.f, 0.f};
}

void Entity::updatePhysics(float dt) {
    m_previousPosition = m_position;

    auto* physics = getPhysics();

    if (physics && physics->affectedByGravity) {
        m_velocity.y += physics->gravity * dt;
    } else if (m_affectedByGravity) {
        m_velocity.y += m_gravity * dt;
    }

    m_velocity += m_acceleration * dt;

    // La friction est un coefficient "par frame a 60 FPS" : on l'adapte a dt pour que le resultat
    // ne depende plus du framerate (a 60 FPS le comportement est identique a avant).
    const auto frictionFactor = [dt](float f) { return f > 0.f ? std::pow(f, dt * 60.f) : f; };

    if (physics && physics->affectedByFriction && physics->isGrounded) {
        m_velocity.x *= frictionFactor(physics->friction);
        if (std::abs(m_velocity.x) < 0.01f) m_velocity.x = 0.f;
    } else if (m_affectedByFriction && m_isGrounded) {
        m_velocity.x *= frictionFactor(m_friction);
        if (std::abs(m_velocity.x) < 0.01f) m_velocity.x = 0.f;
    }

    float speed = std::sqrt(m_velocity.x * m_velocity.x + m_velocity.y * m_velocity.y);
    float maxSpd = getMaxSpeed();
    if (speed > maxSpd && speed > 0.f) {
        m_velocity.x = m_velocity.x / speed * maxSpd;
        m_velocity.y = m_velocity.y / speed * maxSpd;
    }

    m_position += m_velocity * dt;

    // Les enfants suivent le parent : position = parent + decalage local.
    // (Avant : position = parent + SA PROPRE position precedente, donc l'enfant derivait
    //  de la position du parent a chaque frame, meme parent immobile.)
    for (Entity* child : m_children) {
        if (child) {
            child->setPosition(m_position + child->m_localOffset);
        }
    }
}

void Entity::releaseWorldPhysicsBody() noexcept {
    if (m_worldPhysics && !m_worldPhysicsBodyTag.empty() &&
        m_worldPhysics->exists(m_worldPhysicsBodyTag)) {
        m_worldPhysics->destroyBody(m_worldPhysicsBodyTag);
    }
    m_worldPhysics = nullptr;
    m_worldPhysicsBodyTag.clear();
    m_worldColliderAnimation.clear();
    m_worldColliderFrame = -1;
}

void Entity::releaseCollisionSystemCollider() noexcept {
    if (m_collisionSystem && !m_collisionSystemColliderTag.empty()) {
        m_collisionSystem->removeCollider(m_collisionSystemColliderTag);
    }
    m_collisionSystem = nullptr;
    m_collisionSystemColliderTag.clear();
}

// =========================================================
// INVINCIBILITÉ (avec clignotement optionnel)
// =========================================================
void Entity::updateInvincibility(float dt) {
    if (m_invincibleTimer > 0.f) {
        m_invincibleTimer -= dt;
        if (m_invincibleTimer <= 0.f) {
            m_invincible = false;
            setColor(m_originalColor);
            setAlpha(255); // s'assure de revenir pleinement opaque
        } else if (m_invincibleBlinks) {
            float alpha = (std::sin(m_invincibleTimer * 20.f) > 0) ? 128 : 255;
            setAlpha(static_cast<uint8_t>(alpha));
        }
        // si m_invincibleBlinks est false : invincible, mais visuellement rien ne change
    }
}

// =========================================================
// FLASH (corrigé pour superposition)
// =========================================================
void Entity::updateFlash(float dt) {
    if (m_flashTimer > 0.f) {
        m_flashTimer -= dt;
        if (m_flashTimer <= 0.f) {
            setColor(m_originalColor);
        }
    }
}

void Entity::flash(const sf::Color& color, float duration) {
    // On ne sauvegarde la couleur originale que si aucun flash n'est actif.
    // Cela permet d'enchaîner plusieurs flashs sans perdre la couleur de base.
    if (m_flashTimer <= 0.f) {
        m_originalColor = getColor();
    }
    setColor(color);
    m_flashTimer = duration;
}

void Entity::stopFlash() {
    m_flashTimer = 0.f;
    setColor(m_originalColor);
}

// =========================================================
// SPRITE SWAP (pour DamageEffectType::SwapSprite)
// =========================================================
void Entity::updateSpriteSwap(float dt) {
    if (m_spriteSwapTimer > 0.f) {
        m_spriteSwapTimer -= dt;
        if (m_spriteSwapTimer <= 0.f && m_originalTexture) {
            m_sprite.setTexture(*m_originalTexture);
            m_originalTexture = nullptr;
        }
    }
}

void Entity::updateLifeTimer(float dt) {
    if (m_lifeTimer > 0.f) {
        m_lifeTimer -= dt;
        if (m_lifeTimer <= 0.f) {
            m_active = false;
        }
    }
}

void Entity::updateChildren(float dt) {
    for (Entity* child : m_children) {
        if (child && child->isActive()) {
            child->update(dt);
        }
    }
}

void Entity::render(sf::RenderWindow& window) {
    if (!m_active || !m_visible) return;

    switch(m_shapeType){
        case ShapeType::Sprite:
            if(m_spriteSet){
                m_sprite.setPosition(m_position);
                float scaleX = m_flipX ? -m_scale.x : m_scale.x;
                float scaleY = m_flipY ? -m_scale.y : m_scale.y;
                m_sprite.setScale({scaleX, scaleY});
                m_sprite.setRotation(sf::degrees(m_rotation));
                window.draw(m_sprite);
            }
            break;
        case ShapeType::Rectangle:
            m_rect.setPosition(m_position);
            m_rect.setScale(m_scale);
            m_rect.setRotation(sf::degrees(m_rotation));
            window.draw(m_rect);
            break;
        case ShapeType::Circle:
            m_circle.setPosition(m_position);
            m_circle.setScale(m_scale);
            m_circle.setRotation(sf::degrees(m_rotation));
            window.draw(m_circle);
            break;
        default:
            break;
    }

    for (Entity* child : m_children) {
        if (child && child->isVisible()) {
            child->render(window);
        }
    }

    for (auto& behavior : m_behaviors) {
        behavior->onRender(*this, window);
    }
}

void Entity::onCollision(Entity& other) {
    for (auto& behavior : m_behaviors) {
        behavior->onCollision(*this, other);
    }
}

void Entity::notifyCollisionEnter(Entity& other) {
    if (m_onCollisionEnter) m_onCollisionEnter(other);
}

void Entity::notifyCollisionExit(Entity& other) {
    if (m_onCollisionExit) m_onCollisionExit(other);
}

// =========================================================
// RENDU
// =========================================================
void Entity::setSprite(const sf::Texture& texture, bool resetRect){
    m_sprite.setTexture(texture, resetRect);
    m_spriteSet = true;
    m_shapeType = ShapeType::Sprite;
    m_originalColor = sf::Color::White;

    if (resetRect) {
        setOriginCenter();
    }
    syncAnimationColliders(true);
}

void Entity::setSpriteRect(const sf::IntRect& rect){
    if (m_spriteSet) {
        m_sprite.setTextureRect(rect);
    }
}

void Entity::createRect(float width, float height, const sf::Color& color){
    m_rect.setSize({width, height});
    m_rect.setFillColor(color);
    m_shapeType = ShapeType::Rectangle;
    m_originalColor = color;
}

void Entity::createCircle(float radius, const sf::Color& color){
    m_circle.setRadius(radius);
    m_circle.setFillColor(color);
    m_shapeType = ShapeType::Circle;
    m_originalColor = color;
}

void Entity::setTexture(const sf::Texture* texture, bool resetRect){
    if (texture) {
        setSprite(*texture, resetRect);
    }
}

// =========================================================
// ANIMATIONS
// =========================================================
void Entity::addAnimationSpritesheet(const std::string& name, int frameWidth, int frameHeight,
                                      int frameCount, float fps, int row, bool repeat){
    if (!m_anim) m_anim = std::make_unique<AnimationSystem>();
    m_anim->addSpritesheet(name, frameWidth, frameHeight, frameCount, fps, row, repeat);
}

void Entity::addAnimationFrames(const std::string& name, std::vector<sf::Texture*> frames,
                                 float fps, bool repeat){
    if (!m_anim) m_anim = std::make_unique<AnimationSystem>();
    m_anim->addFrames(name, frames, fps, repeat);
}

void Entity::addAnimation(const Animation& animation) {
    if (!m_anim) m_anim = std::make_unique<AnimationSystem>();
    m_anim->addAnimation(animation);
    m_spriteSet = true;
    m_shapeType = ShapeType::Sprite;
    syncAnimationColliders(true);
}

void Entity::playAnimation(const std::string& name){
    if (!m_anim) m_anim = std::make_unique<AnimationSystem>();
    m_anim->play(name);
    syncAnimationColliders(true);
}

void Entity::playAnimation(const std::string& name, bool loop){
    if (!m_anim) m_anim = std::make_unique<AnimationSystem>();
    if (loop) m_anim->playLoop(name);
    else m_anim->playOnce(name);
    syncAnimationColliders(true);
}

void Entity::stopAnimation(){
    if (m_anim) {
        m_anim->stop();
    }
}

const std::string& Entity::getCurrentAnimation() const {
    if (m_anim) {
        return m_anim->getCurrent();
    }
    static std::string empty;
    return empty;
}

void Entity::setAnimationSpeed(const std::string& name, float speed){
    if (!m_anim) m_anim = std::make_unique<AnimationSystem>();
    m_anim->setSpeed(name, speed);
}

bool Entity::bindWorldPhysics(Physics::WorldPhysics& world,
                              const Physics::BodyConfig& requestedConfig) {
    unbindCollisionSystem();
    releaseWorldPhysicsBody();

    Physics::BodyConfig config = requestedConfig;
    config.position = m_position;
    config.angle = m_rotation;
    config.isEnabled = m_active;

    const std::string baseTag = "__win_entity_" + std::to_string(m_uniqueId);
    m_worldPhysicsBodyTag = baseTag;
    for (unsigned suffix = 1; world.exists(m_worldPhysicsBodyTag); ++suffix) {
        m_worldPhysicsBodyTag = baseTag + "_" + std::to_string(suffix);
    }

    m_worldPhysics = &world;
    const b2BodyId bodyId = world.createBody(m_worldPhysicsBodyTag, config);
    if (!world.exists(m_worldPhysicsBodyTag) || !b2Body_IsValid(bodyId)) {
        m_worldPhysics = nullptr;
        m_worldPhysicsBodyTag.clear();
        return false;
    }
    world.setLinearVelocity(m_worldPhysicsBodyTag, m_velocity);
    m_worldColliderAnimation.clear();
    m_worldColliderFrame = -1;
    syncAnimationColliders(true);
    return true;
}

void Entity::unbindWorldPhysics() {
    syncWorldPhysics();
    releaseWorldPhysicsBody();
}

void Entity::syncWorldPhysics() {
    if (!m_worldPhysics || !m_worldPhysics->exists(m_worldPhysicsBodyTag)) return;
    m_previousPosition = m_position;
    m_position = m_worldPhysics->getPosition(m_worldPhysicsBodyTag);
    m_velocity = m_worldPhysics->getLinearVelocity(m_worldPhysicsBodyTag);
    m_rotation = m_worldPhysics->getRotation(m_worldPhysicsBodyTag);
    for (Entity* child : m_children) {
        if (child) {
            child->setPosition(m_position + child->m_localOffset);
        }
    }
}

bool Entity::bindCollisionSystem(Physics::CollisionSystem& system, Physics::BodyType type) {
    if (m_collisionSystem != &system) {
        unbindCollisionSystem();
    }
    if (m_worldPhysics) unbindWorldPhysics();

    m_collisionSystem = &system;
    m_collisionSystemBodyType = type;
    if (m_collisionSystemColliderTag.empty()) {
        m_collisionSystemColliderTag = "__win_entity_" + std::to_string(m_uniqueId);
        for (unsigned suffix = 1; system.hasCollider(m_collisionSystemColliderTag); ++suffix) {
            m_collisionSystemColliderTag =
                "__win_entity_" + std::to_string(m_uniqueId) + "_" + std::to_string(suffix);
        }
    }
    return refreshCollisionSystemCollider();
}

void Entity::unbindCollisionSystem() {
    syncCollisionSystem();
    releaseCollisionSystemCollider();
}

bool Entity::refreshCollisionSystemCollider() {
    if (!m_collisionSystem || m_collisionSystemColliderTag.empty()) return false;
    m_collisionSystem->removeCollider(m_collisionSystemColliderTag);
    if (m_collisionType == CollisionType::None) return true;

    const sf::Vector2f center = m_position +
        collisionSystemWorldOffset(m_collisionOffset, m_scale, m_flipX, m_flipY, m_rotation);
    const sf::Vector2f scale{
        std::abs(m_scale.x),
        std::abs(m_scale.y)
    };
    Physics::Collider* collider = nullptr;
    if (m_collisionType == CollisionType::Box &&
        m_collisionSize.x > 0.f && m_collisionSize.y > 0.f) {
        collider = m_collisionSystem->addBox(
            m_collisionSystemColliderTag,
            {m_collisionSize.x * scale.x, m_collisionSize.y * scale.y},
            center, m_collisionSystemBodyType);
    } else if (m_collisionType == CollisionType::Circle && m_collisionRadius > 0.f) {
        collider = m_collisionSystem->addCircle(
            m_collisionSystemColliderTag,
            m_collisionRadius * std::max(scale.x, scale.y),
            center, m_collisionSystemBodyType);
    } else {
        return false;
    }

    if (!collider) return false;
    m_collisionSystem->updateCollider(
        m_collisionSystemColliderTag, center, m_rotation);
    collider->isTrigger = m_isTrigger;
    collider->enabled = m_active;
    collider->velocity = m_velocity;
    collider->userData = this;
    return true;
}

void Entity::syncCollisionSystem() {
    if (!m_collisionSystem || m_collisionSystemColliderTag.empty()) return;
    Physics::Collider* collider = m_collisionSystem->getCollider(m_collisionSystemColliderTag);
    if (!collider) return;
    m_previousPosition = m_position;
    m_position = collider->shape.offset -
        collisionSystemWorldOffset(m_collisionOffset, m_scale, m_flipX, m_flipY, m_rotation);
    m_velocity = collider->velocity;
    m_rotation = collider->shape.rotation;
    for (Entity* child : m_children) {
        if (child) child->setPosition(m_position + child->m_localOffset);
    }
}

void Entity::syncAnimationColliders(bool force) {
    if (!m_worldPhysics || !m_worldPhysics->exists(m_worldPhysicsBodyTag)) return;

    const std::string animationName = m_anim ? m_anim->getCurrent() : std::string{};
    const int frameIndex = m_anim ? m_anim->getCurrentFrame() : -1;
    const sf::Vector2f scale{
        m_scale.x * (m_flipX ? -1.f : 1.f),
        m_scale.y * (m_flipY ? -1.f : 1.f)
    };
    if (!force && animationName == m_worldColliderAnimation &&
        frameIndex == m_worldColliderFrame &&
        scale.x == m_worldColliderScale.x && scale.y == m_worldColliderScale.y) {
        return;
    }

    std::vector<Physics::ShapeConfig> configs;
    if (m_anim && !animationName.empty() && m_anim->hasAnimation(animationName)) {
        const Animation& animation = m_anim->getAnimation(animationName);
        sf::Vector2f frameSize{
            static_cast<float>(animation.frameWidth),
            static_cast<float>(animation.frameHeight)
        };
        sf::Vector2f pivot = frameSize / 2.f;
        if (frameIndex >= 0 &&
            static_cast<std::size_t>(frameIndex) < animation.cutFrames.size()) {
            const auto& cutFrame = animation.cutFrames[static_cast<std::size_t>(frameIndex)];
            frameSize = {
                static_cast<float>(cutFrame.rect.size.x),
                static_cast<float>(cutFrame.rect.size.y)
            };
            pivot = {
                cutFrame.pivot.x * frameSize.x,
                cutFrame.pivot.y * frameSize.y
            };
        } else if (frameIndex >= 0 &&
                   static_cast<std::size_t>(frameIndex) < animation.frameRects.size()) {
            const auto& rect = animation.frameRects[static_cast<std::size_t>(frameIndex)];
            frameSize = {static_cast<float>(rect.size.x), static_cast<float>(rect.size.y)};
            pivot = frameSize / 2.f;
        }
        if (frameSize.x > 0.f && frameSize.y > 0.f) {
            m_sprite.setOrigin(pivot);
        }

        if (frameIndex >= 0 &&
            static_cast<std::size_t>(frameIndex) < animation.frameColliders.size() &&
            std::abs(scale.x) > 0.f && std::abs(scale.y) > 0.f) {
            configs = makePhysicsShapes(
                animation.frameColliders[static_cast<std::size_t>(frameIndex)], pivot, scale);
        }
    }

    if (configs.empty()) {
        const sf::Vector2f scale{
            m_scale.x * (m_flipX ? -1.f : 1.f),
            m_scale.y * (m_flipY ? -1.f : 1.f)
        };
        Physics::ShapeConfig config;
        config.isSensor = m_isTrigger;
        if (m_collisionType == CollisionType::Box &&
            m_collisionSize.x > 0.f && m_collisionSize.y > 0.f) {
            config.type = Physics::Box2DShapeType::Box;
            config.size = {
                m_collisionSize.x * std::abs(scale.x),
                m_collisionSize.y * std::abs(scale.y)
            };
            config.offset = {
                m_collisionOffset.x * scale.x,
                m_collisionOffset.y * scale.y
            };
            configs.push_back(config);
        } else if (m_collisionType == CollisionType::Circle && m_collisionRadius > 0.f) {
            config.type = Physics::Box2DShapeType::Circle;
            config.radius = m_collisionRadius * std::max(std::abs(scale.x), std::abs(scale.y));
            config.offset = {
                m_collisionOffset.x * scale.x,
                m_collisionOffset.y * scale.y
            };
            configs.push_back(config);
        }
    }

    if (!m_worldPhysics->replaceShapes(m_worldPhysicsBodyTag, configs)) {
        WIN_LOG_ERROR("Entity WorldPhysics collider synchronization failed for " + m_name);
    }
    m_worldColliderAnimation = animationName;
    m_worldColliderFrame = frameIndex;
    m_worldColliderScale = scale;
}

// =========================================================
// POSITION ET MOUVEMENT
// =========================================================
void Entity::setPosition(float x, float y){
    setPosition({x, y});
}

void Entity::setPosition(const sf::Vector2f& pos){
    m_position = pos;
    if (m_worldPhysics && m_worldPhysics->exists(m_worldPhysicsBodyTag)) {
        m_worldPhysics->setPosition(m_worldPhysicsBodyTag, pos);
    }
    if (m_collisionSystem && !m_collisionSystemColliderTag.empty() &&
        m_collisionSystem->hasCollider(m_collisionSystemColliderTag)) {
        m_collisionSystem->updateCollider(
            m_collisionSystemColliderTag,
            pos + collisionSystemWorldOffset(
                      m_collisionOffset, m_scale, m_flipX, m_flipY, m_rotation),
            m_rotation);
    }
}

void Entity::move(float x, float y){
    move({x, y});
}

void Entity::move(const sf::Vector2f& offset){
    const sf::Vector2f current =
        m_worldPhysics && m_worldPhysics->exists(m_worldPhysicsBodyTag)
            ? m_worldPhysics->getPosition(m_worldPhysicsBodyTag)
            : m_position;
    setPosition(current + offset);
}

sf::Vector2f Entity::getPosition() const {
    return m_position;
}

sf::Vector2f Entity::getPreviousPosition() const {
    return m_previousPosition;
}

void Entity::setVelocity(float x, float y){
    setVelocity({x, y});
}

void Entity::setVelocity(const sf::Vector2f& vel){
    m_velocity = vel;
    if (m_worldPhysics && m_worldPhysics->exists(m_worldPhysicsBodyTag)) {
        m_worldPhysics->setLinearVelocity(m_worldPhysicsBodyTag, vel);
    }
    if (m_collisionSystem && !m_collisionSystemColliderTag.empty()) {
        m_collisionSystem->setVelocity(m_collisionSystemColliderTag, vel);
    }
}

void Entity::addVelocity(float x, float y){
    addVelocity({x, y});
}

void Entity::addVelocity(const sf::Vector2f& vel){
    const sf::Vector2f current =
        m_worldPhysics && m_worldPhysics->exists(m_worldPhysicsBodyTag)
            ? m_worldPhysics->getLinearVelocity(m_worldPhysicsBodyTag)
            : m_velocity;
    setVelocity(current + vel);
}

sf::Vector2f Entity::getVelocity() const {
    return m_velocity;
}

void Entity::setAcceleration(float x, float y){
    m_acceleration = {x, y};
}

void Entity::setAcceleration(const sf::Vector2f& acc){
    m_acceleration = acc;
}

sf::Vector2f Entity::getAcceleration() const {
    return m_acceleration;
}

void Entity::setScale(float x, float y){
    setScale({x, y});
}

void Entity::setScale(const sf::Vector2f& scale){
    m_scale = scale;
    syncAnimationColliders(true);
    refreshCollisionSystemCollider();
}

sf::Vector2f Entity::getScale() const {
    return m_scale;
}

void Entity::setRotation(float angle){
    m_rotation = angle;
    if (m_worldPhysics && m_worldPhysics->exists(m_worldPhysicsBodyTag)) {
        m_worldPhysics->setRotation(m_worldPhysicsBodyTag, angle);
    }
    if (m_collisionSystem && !m_collisionSystemColliderTag.empty()) {
        m_collisionSystem->updateCollider(
            m_collisionSystemColliderTag,
            m_position + collisionSystemWorldOffset(
                             m_collisionOffset, m_scale, m_flipX, m_flipY, angle),
            angle);
    }
}

float Entity::getRotation() const {
    return m_rotation;
}

void Entity::rotate(float angle){
    const float current =
        m_worldPhysics && m_worldPhysics->exists(m_worldPhysicsBodyTag)
            ? m_worldPhysics->getRotation(m_worldPhysicsBodyTag)
            : m_rotation;
    setRotation(current + angle);
}

void Entity::setFlipX(bool flip){
    m_flipX = flip;
    syncAnimationColliders(true);
    refreshCollisionSystemCollider();
}

void Entity::setFlipY(bool flip){
    m_flipY = flip;
    syncAnimationColliders(true);
    refreshCollisionSystemCollider();
}

bool Entity::getFlipX() const { return m_flipX; }
bool Entity::getFlipY() const { return m_flipY; }

// =========================================================
// ÉTAT
// =========================================================
void Entity::setTag(const std::string& tag){ m_tag = tag; }
const std::string& Entity::getTag() const { return m_tag; }
void Entity::setName(const std::string& name){ m_name = name; }
const std::string& Entity::getName() const { return m_name; }
void Entity::setType(EntityType type){ m_type = type; }
EntityType Entity::getType() const { return m_type; }
void Entity::setActive(bool active){
    m_active = active;
    if (m_worldPhysics && m_worldPhysics->exists(m_worldPhysicsBodyTag)) {
        m_worldPhysics->setEnabled(m_worldPhysicsBodyTag, active);
    }
    if (m_collisionSystem && !m_collisionSystemColliderTag.empty()) {
        if (Physics::Collider* collider =
                m_collisionSystem->getCollider(m_collisionSystemColliderTag)) {
            collider->enabled = active;
        }
    }
}
bool Entity::isActive() const { return m_active; }
void Entity::setVisible(bool visible){ m_visible = visible; }
bool Entity::isVisible() const { return m_visible; }
void Entity::setZOrder(int z){ m_zOrder = z; }
int Entity::getZOrder() const { return m_zOrder; }

// =========================================================
// PHYSIQUE (RACCOURCIS)
// =========================================================
void Entity::setGravity(float gravity){ m_gravity = gravity; }
float Entity::getGravity() const {
    const auto* physics = getPhysics();
    if (physics) return physics->gravity;
    return m_gravity;
}

void Entity::setFriction(float friction){ m_friction = friction; }
float Entity::getFriction() const {
    const auto* physics = getPhysics();
    if (physics) return physics->friction;
    return m_friction;
}

void Entity::setGrounded(bool grounded){ m_isGrounded = grounded; }
bool Entity::isGrounded() const { return m_isGrounded; }

void Entity::setAffectedByGravity(bool affected){ m_affectedByGravity = affected; }
bool Entity::isAffectedByGravity() const {
    const auto* physics = getPhysics();
    if (physics) return physics->affectedByGravity;
    return m_affectedByGravity;
}

void Entity::setAffectedByFriction(bool affected){ m_affectedByFriction = affected; }
bool Entity::isAffectedByFriction() const {
    const auto* physics = getPhysics();
    if (physics) return physics->affectedByFriction;
    return m_affectedByFriction;
}

void Entity::applyForce(const sf::Vector2f& force){
    if (m_worldPhysics && m_worldPhysics->exists(m_worldPhysicsBodyTag)) {
        m_worldPhysics->applyForce(m_worldPhysicsBodyTag, force);
    } else {
        m_acceleration += force;
    }
}

void Entity::applyImpulse(const sf::Vector2f& impulse){
    if (m_worldPhysics && m_worldPhysics->exists(m_worldPhysicsBodyTag)) {
        m_worldPhysics->applyImpulse(m_worldPhysicsBodyTag, impulse);
    } else {
        setVelocity(m_velocity + impulse);
    }
}

// =========================================================
// COLLISION (RACCOURCIS)
// =========================================================
void Entity::setCollisionBox(const sf::Vector2f& size, const sf::Vector2f& offset){
    m_collisionType = CollisionType::Box;
    m_collisionSize = size;
    m_collisionOffset = offset;
    refreshCollisionSystemCollider();
    syncAnimationColliders(true);
}

void Entity::setCollisionCircle(float radius, const sf::Vector2f& offset){
    m_collisionType = CollisionType::Circle;
    m_collisionRadius = radius;
    m_collisionOffset = offset;
    refreshCollisionSystemCollider();
    syncAnimationColliders(true);
}

void Entity::setCollisionType(CollisionType type){
    m_collisionType = type;
    refreshCollisionSystemCollider();
    syncAnimationColliders(true);
}

CollisionType Entity::getCollisionType() const {
    return m_collisionType;
}

sf::FloatRect Entity::getCollisionBounds() const {
    return sf::FloatRect(
        sf::Vector2f(m_position.x + m_collisionOffset.x, m_position.y + m_collisionOffset.y),
        m_collisionSize
    );
}

float Entity::getCollisionRadius() const {
    return m_collisionRadius;
}

sf::Vector2f Entity::getCollisionCenter() const {
    return m_position + m_collisionOffset;
}

bool Entity::checkCollision(const Entity& other) const {
    if (!m_active || !other.m_active) return false;

    if (m_collisionType == CollisionType::Box && other.m_collisionType == CollisionType::Box) {
        return getCollisionBounds().findIntersection(other.getCollisionBounds()).has_value();
    }

    if (m_collisionType == CollisionType::Circle && other.m_collisionType == CollisionType::Circle) {
        float dx = getCollisionCenter().x - other.getCollisionCenter().x;
        float dy = getCollisionCenter().y - other.getCollisionCenter().y;
        float dist = std::sqrt(dx*dx + dy*dy);
        return dist < (m_collisionRadius + other.m_collisionRadius);
    }

    return false;
}

void Entity::setTrigger(bool isTrigger){
    m_isTrigger = isTrigger;
    refreshCollisionSystemCollider();
    syncAnimationColliders(true);
}

bool Entity::isTrigger() const {
    return m_isTrigger;
}

void Entity::setOnCollisionEnter(std::function<void(Entity&)> callback){
    m_onCollisionEnter = callback;
}

void Entity::setOnCollisionExit(std::function<void(Entity&)> callback){
    m_onCollisionExit = callback;
}

// =========================================================
// TIMERS (RACCOURCIS)
// =========================================================
void Entity::setLifeTimer(float seconds){
    m_lifeTimer = seconds;
}

// =========================================================
// PARENT ET ENFANTS
// =========================================================
void Entity::setParent(Entity* parent){
    if (parent == this || m_parent == parent) return;
    // Refuse les cycles (un parent ne peut pas etre un descendant de lui-meme).
    for (Entity* p = parent; p; p = p->m_parent) {
        if (p == this) return;
    }

    // Avant : setParent() et addChild() s'appelaient mutuellement sans fin
    // (depassement de pile des qu'on appelait setParent(parent) directement).
    // m_parent est mis a jour en premier pour couper toute recursion.
    Entity* oldParent = m_parent;
    m_parent = parent;

    if (oldParent) {
        auto& v = oldParent->m_children;
        v.erase(std::remove(v.begin(), v.end(), this), v.end());
    }
    if (parent) {
        if (std::find(parent->m_children.begin(), parent->m_children.end(), this) == parent->m_children.end()) {
            parent->m_children.push_back(this);
        }
        m_localOffset = m_position;   // la position actuelle devient le decalage local
    }
}

Entity* Entity::getParent() const {
    return m_parent;
}

void Entity::addChild(Entity* child){
    if (child) {
        child->setParent(this);
    }
}

void Entity::removeChild(Entity* child){
    if (!child) return;
    if (child->m_parent == this) {
        child->setParent(nullptr);
    } else {
        m_children.erase(std::remove(m_children.begin(), m_children.end(), child), m_children.end());
    }
}

void Entity::clearChildren(){
    std::vector<Entity*> children;
    children.swap(m_children);
    for (Entity* child : children) {
        if (child && child->m_parent == this) {
            child->m_parent = nullptr;
        }
    }
}

const std::vector<Entity*>& Entity::getChildren() const {
    return m_children;
}

sf::Vector2f Entity::getWorldPosition() const {
    // m_position d'un enfant est deja une position monde : elle est recalculee a chaque frame
    // a partir du parent (voir updatePhysics). Ajouter la position du parent la comptait deux fois.
    return m_position;
}

// =========================================================
// UTILITAIRES
// =========================================================
sf::Sprite& Entity::getSprite(){ return m_sprite; }
sf::RectangleShape& Entity::getRect(){ return m_rect; }
sf::CircleShape& Entity::getCircle(){ return m_circle; }

void Entity::setOriginCenter(){
    if (m_spriteSet) {
        auto size = m_sprite.getTexture().getSize();
        m_sprite.setOrigin({static_cast<float>(size.x) / 2.f, static_cast<float>(size.y) / 2.f});
    } else if (m_shapeType == ShapeType::Rectangle) {
        auto size = m_rect.getSize();
        m_rect.setOrigin({size.x / 2.f, size.y / 2.f});
    } else if (m_shapeType == ShapeType::Circle) {
        float radius = m_circle.getRadius();
        m_circle.setOrigin({radius, radius});
    }
    syncAnimationColliders(true);
}

void Entity::setOrigin(float x, float y){
    if (m_spriteSet) {
        m_sprite.setOrigin({x, y});
    } else if (m_shapeType == ShapeType::Rectangle) {
        m_rect.setOrigin({x, y});
    } else if (m_shapeType == ShapeType::Circle) {
        m_circle.setOrigin({x, y});
    }
    syncAnimationColliders(true);
}

void Entity::setColor(const sf::Color& color){
    if (m_spriteSet) {
        m_sprite.setColor(color);
    } else if (m_shapeType == ShapeType::Rectangle) {
        m_rect.setFillColor(color);
    } else if (m_shapeType == ShapeType::Circle) {
        m_circle.setFillColor(color);
    }
}

sf::Color Entity::getColor() const {
    if (m_spriteSet) {
        return m_sprite.getColor();
    } else if (m_shapeType == ShapeType::Rectangle) {
        return m_rect.getFillColor();
    } else if (m_shapeType == ShapeType::Circle) {
        return m_circle.getFillColor();
    }
    return sf::Color::White;
}

void Entity::setAlpha(uint8_t alpha){
    sf::Color c = getColor();
    c.a = alpha;
    setColor(c);
}

void Entity::setOutline(float thickness, const sf::Color& color){
    if (m_shapeType == ShapeType::Rectangle) {
        m_rect.setOutlineThickness(thickness);
        m_rect.setOutlineColor(color);
    } else if (m_shapeType == ShapeType::Circle) {
        m_circle.setOutlineThickness(thickness);
        m_circle.setOutlineColor(color);
    }
}

float Entity::distanceTo(const Entity& other) const {
    float dx = m_position.x - other.m_position.x;
    float dy = m_position.y - other.m_position.y;
    return std::sqrt(dx*dx + dy*dy);
}

float Entity::distanceTo(const sf::Vector2f& point) const {
    float dx = m_position.x - point.x;
    float dy = m_position.y - point.y;
    return std::sqrt(dx*dx + dy*dy);
}

sf::Vector2f Entity::directionTo(const Entity& other) const {
    sf::Vector2f dir = other.m_position - m_position;
    float len = std::sqrt(dir.x*dir.x + dir.y*dir.y);
    if (len > 0.f) {
        dir /= len;
    }
    return dir;
}

sf::Vector2f Entity::directionTo(const sf::Vector2f& point) const {
    sf::Vector2f dir = point - m_position;
    float len = std::sqrt(dir.x*dir.x + dir.y*dir.y);
    if (len > 0.f) {
        dir /= len;
    }
    return dir;
}

// =========================================================
// SNAPSHOT
// =========================================================
Entity::Snapshot Entity::createSnapshot() const {
    Snapshot snap;
    snap.position = m_position;
    snap.velocity = m_velocity;
    snap.active = m_active;
    return snap;
}

void Entity::restoreSnapshot(const Snapshot& snapshot){
    m_position = snapshot.position;
    m_velocity = snapshot.velocity;
    m_active = snapshot.active;
}

// =========================================================
// SÉRIALISATION JSON
// =========================================================
nlohmann::json Entity::toJson() const {
    nlohmann::json j;

    j["uniqueId"] = m_uniqueId;
    j["tag"] = m_tag;
    j["name"] = m_name;
    j["type"] = static_cast<int>(m_type);
    j["active"] = m_active;
    j["visible"] = m_visible;
    j["zOrder"] = m_zOrder;
    j["tags"] = m_tags;

    j["position"] = {{"x", m_position.x}, {"y", m_position.y}};
    j["velocity"] = {{"x", m_velocity.x}, {"y", m_velocity.y}};
    j["scale"] = {{"x", m_scale.x}, {"y", m_scale.y}};
    j["rotation"] = m_rotation;

    for (const auto& pair : m_components) {
        j["components"][pair.first.name()] = pair.second->toJson();
    }

    return j;
}

bool Entity::fromJson(const nlohmann::json& j) {
    try {
        m_uniqueId = j.value("uniqueId", 0);
        m_tag = j.value("tag", "");
        m_name = j.value("name", "");
        m_type = static_cast<EntityType>(j.value("type", 0));
        m_active = j.value("active", true);
        m_visible = j.value("visible", true);
        m_zOrder = j.value("zOrder", 0);

        if (j.contains("tags")) {
            m_tags = j["tags"].get<std::vector<std::string>>();
        }

        if (j.contains("position")) {
            m_position.x = j["position"].value("x", 0.f);
            m_position.y = j["position"].value("y", 0.f);
        }
        if (j.contains("velocity")) {
            m_velocity.x = j["velocity"].value("x", 0.f);
            m_velocity.y = j["velocity"].value("y", 0.f);
        }
        if (j.contains("scale")) {
            m_scale.x = j["scale"].value("x", 1.f);
            m_scale.y = j["scale"].value("y", 1.f);
        }
        m_rotation = j.value("rotation", 0.f);

        return true;
    } catch (...) {
        return false;
    }
}

// =========================================================
// SÉRIALISATION INI
// =========================================================
void Entity::toIni(CSimpleIniA& ini, const std::string& section) const {
    ini.SetValue(section.c_str(), "uniqueId", std::to_string(m_uniqueId).c_str());
    ini.SetValue(section.c_str(), "tag", m_tag.c_str());
    ini.SetValue(section.c_str(), "name", m_name.c_str());
    ini.SetLongValue(section.c_str(), "type", static_cast<int>(m_type));
    ini.SetBoolValue(section.c_str(), "active", m_active);
    ini.SetBoolValue(section.c_str(), "visible", m_visible);
    ini.SetLongValue(section.c_str(), "zOrder", m_zOrder);

    std::string tagsStr;
    for (size_t i = 0; i < m_tags.size(); i++) {
        if (i > 0) tagsStr += ",";
        tagsStr += m_tags[i];
    }
    ini.SetValue(section.c_str(), "tags", tagsStr.c_str());

    ini.SetDoubleValue(section.c_str(), "posX", m_position.x);
    ini.SetDoubleValue(section.c_str(), "posY", m_position.y);
    ini.SetDoubleValue(section.c_str(), "velX", m_velocity.x);
    ini.SetDoubleValue(section.c_str(), "velY", m_velocity.y);
    ini.SetDoubleValue(section.c_str(), "scaleX", m_scale.x);
    ini.SetDoubleValue(section.c_str(), "scaleY", m_scale.y);
    ini.SetDoubleValue(section.c_str(), "rotation", m_rotation);
}

bool Entity::fromIni(CSimpleIniA& ini, const std::string& section) {
    try {
        m_uniqueId = std::stoull(ini.GetValue(section.c_str(), "uniqueId", "0"));
        m_tag = ini.GetValue(section.c_str(), "tag", "");
        m_name = ini.GetValue(section.c_str(), "name", "");
        m_type = static_cast<EntityType>(ini.GetLongValue(section.c_str(), "type", 0));
        m_active = ini.GetBoolValue(section.c_str(), "active", true);
        m_visible = ini.GetBoolValue(section.c_str(), "visible", true);
        m_zOrder = static_cast<int>(ini.GetLongValue(section.c_str(), "zOrder", 0));

        std::string tagsStr = ini.GetValue(section.c_str(), "tags", "");
        m_tags.clear();
        std::stringstream ss(tagsStr);
        std::string tag;
        while (std::getline(ss, tag, ',')) {
            if (!tag.empty()) m_tags.push_back(tag);
        }

        m_position.x = static_cast<float>(ini.GetDoubleValue(section.c_str(), "posX", 0.0));
        m_position.y = static_cast<float>(ini.GetDoubleValue(section.c_str(), "posY", 0.0));
        m_velocity.x = static_cast<float>(ini.GetDoubleValue(section.c_str(), "velX", 0.0));
        m_velocity.y = static_cast<float>(ini.GetDoubleValue(section.c_str(), "velY", 0.0));
        m_scale.x = static_cast<float>(ini.GetDoubleValue(section.c_str(), "scaleX", 1.0));
        m_scale.y = static_cast<float>(ini.GetDoubleValue(section.c_str(), "scaleY", 1.0));
        m_rotation = static_cast<float>(ini.GetDoubleValue(section.c_str(), "rotation", 0.0));

        return true;
    } catch (...) {
        return false;
    }
}

} // namespace win
