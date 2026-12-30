// win/Effects/ParticleSystem.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include <vector>
#include <functional>
#include <random>
#include <memory>
#include <fstream>
#include <cstdint>
#include <sstream>
#include <nlohmann/json.hpp>
#include <SimpleIni.h>

// Physique
#include <win/Physics/CollisionSystem.hpp>
#include <win/Physics/WorldPhysics.hpp>

namespace win {
namespace Effects {

// ------------------------------------------------------------
// Énumérations
// ------------------------------------------------------------
enum class ParticleEngine { BuiltIn };
enum class ParticleShape { Circle, Rectangle, Line, Triangle, Star, Sprite, Heart };
enum class EmitterShape { Point, Circle, Rectangle, Line, Ring, Cone, Burst };

enum class ParticleQuality {
    Low,    // 0.35x particules, sans glow ni traînées
    Medium, // 0.65x particules, glow + traînées actifs
    High,   // 1.00x particules, glow + traînées actifs
    Ultra   // 1.50x particules, glow + traînées actifs
};

enum class PresetType {
    Fire, Smoke, Explosion, Spark, Magic, Blood,
    Bubble, Stars, Rain, Snow, Confetti, Hearts,
    Portal, Electric
};

// ------------------------------------------------------------
// Champ de force / Attracteur
// ------------------------------------------------------------
struct ParticleAttractor {
    std::string id;
    sf::Vector2f position = {0.f, 0.f};
    float strength = 250.f; // > 0 attire, < 0 repousse
    float radius = 320.f;
    bool vortex = false;    // true = force tangentielle (tourbillon)
};

// ------------------------------------------------------------
// Configuration physique
// ------------------------------------------------------------
struct ParticlePhysicsConfig {
    bool enabled = false;
    bool useWorldPhysics = false;
    bool useCollisionSystem = false;
    bool isTrigger = false;
    float density = 1.0f;
    float friction = 0.3f;
    float restitution = 0.0f;
    float bounceDamping = 0.5f;
    win::Physics::BodyType bodyType = win::Physics::BodyType::Dynamic;
    std::string collisionTag = "particle";
};

// ------------------------------------------------------------
// Configuration particule
// ------------------------------------------------------------
struct ParticleConfig {
    // Couleurs
    sf::Color startColor = sf::Color::White;
    sf::Color endColor   = sf::Color::White;
    sf::Color minColor   = sf::Color::White;
    sf::Color maxColor   = sf::Color::White;
    bool colorRandom = false;

    // Taille
    float startSize = 5.f, endSize = 0.f;
    float minSize = 2.f, maxSize = 8.f;
    bool sizeRandom = false;

    // Mouvement
    float minSpeed = 50.f, maxSpeed = 150.f;
    sf::Vector2f direction = {0.f, -1.f};
    float spread = 45.f;
    float gravity = 100.f;
    float drag = 0.98f;
    float turbulence = 0.f;
    bool radialDirection = false;

    // Durée de vie
    float minLifetime = 1.f, maxLifetime = 2.f;

    // Émission
    float emissionRate = 30.f;
    int maxParticles = 200;
    int burstCount = 0;
    float burstDelay = 0.f;

    // Rotation
    bool rotate = false;
    float minRotationSpeed = -90.f, maxRotationSpeed = 90.f;

    // Visuel
    ParticleShape shape = ParticleShape::Circle;
    bool fadeOut = true;
    bool glow = false;
    float glowIntensity = 0.5f;
    bool alignToDirection = false;

    // Texture
    bool useTexture = false;
    sf::Texture* texture = nullptr;
    std::vector<sf::Texture*> animationFrames;
    float animationSpeed = 15.f;

    // Traînée
    bool trail = false;
    float trailLength = 0.5f;

    // Forme de l'émetteur
    EmitterShape emitterShape = EmitterShape::Point;
    float emitterRadius = 50.f;
    sf::Vector2f emitterSize = {100.f, 100.f};
    float emitterRingThickness = 10.f;
    float emitterConeAngle = 90.f;

    // Physique
    ParticlePhysicsConfig physics;
};

// ------------------------------------------------------------
// Particule BuiltIn
// ------------------------------------------------------------
struct BuiltInParticle {
    sf::Vector2f position, velocity;
    sf::Color color;
    sf::Color initialColor;
    sf::Color targetColor;

    float size = 5.f;
    float initialSize = 5.f;
    float endSize = 0.f;

    float lifetime = 1.f, maxLifetime = 1.f;
    float rotation = 0.f, rotationSpeed = 0.f;
    bool active = true, justEmitted = false;

    bool animated = false;
    int currentFrame = 0;
    float frameTimer = 0.f;
    sf::Texture* texture = nullptr;

    std::vector<sf::Vector2f> trailPositions;
    std::vector<sf::Color> trailColors;

    bool hasPhysicsBody = false;
    std::string physicsBodyTag;
    bool hasCollider = false;
    std::string collisionTag;
    sf::FloatRect collisionBounds;
};

// ------------------------------------------------------------
// Émetteur
// ------------------------------------------------------------
struct Emitter {
    std::string name;
    sf::Vector2f position;
    ParticleConfig config;
    std::vector<BuiltInParticle> particles;
    bool active = true;
    bool paused = false;
    bool loop = true;
    bool finished = false;
    float emitTimer = 0.f, burstTimer = 0.f;
    bool burstDone = false;

    std::function<void(BuiltInParticle&, float)> onParticleUpdate;
    std::function<void(BuiltInParticle&)> onParticleDeath;
    std::function<void()> onEmitterFinish;

    win::Physics::CollisionSystem* collisionSystem = nullptr;
    win::Physics::WorldPhysics* worldPhysics = nullptr;
};

// ------------------------------------------------------------
// Classe ParticleSystem
// ------------------------------------------------------------
class ParticleSystem {
private:
    std::vector<Emitter> m_emitters;
    std::vector<ParticleAttractor> m_attractors;
    sf::Vector2f m_globalWind = {0.f, 0.f};

    std::mt19937 m_rng;
    std::uniform_real_distribution<float> m_dist;

    sf::Shader m_glowShader;
    bool m_shadersReady = false;

    // Options de qualité et performances
    ParticleQuality m_quality = ParticleQuality::High;
    float m_resolutionScale = 1.0f;
    float m_timeScale = 1.0f;
    bool m_glowEnabled = true;
    bool m_trailsEnabled = true;
    int m_globalMaxParticles = 0; // 0 = illimité

    // Batching VertexArrays réutilisés chaque frame
    sf::VertexArray m_batchTriangles{sf::PrimitiveType::Triangles};
    sf::VertexArray m_batchGlowTriangles{sf::PrimitiveType::Triangles};
    sf::VertexArray m_batchLines{sf::PrimitiveType::Lines};

    win::Physics::CollisionSystem* m_collisionSystem = nullptr;
    win::Physics::WorldPhysics* m_worldPhysics = nullptr;
    uint64_t m_nextParticleId = 1;

    // Utilitaires
    float randomFloat(float min, float max);
    sf::Color randomColor(const sf::Color& min, const sf::Color& max);
    sf::Vector2f randomDirection(const Emitter& emitter);
    sf::Vector2f randomPosition(const Emitter& emitter);

    void spawnParticle(Emitter& emitter);
    void updateParticle(BuiltInParticle& p, float dt, const ParticleConfig& cfg, Emitter& emitter);
    void updateParticlePhysics(BuiltInParticle& p, float dt, const ParticlePhysicsConfig& config, Emitter& emitter);
    void appendParticleToBatch(const BuiltInParticle& p, const ParticleConfig& cfg);
    void renderSpriteParticle(sf::RenderWindow& window, const BuiltInParticle& p, const ParticleConfig& cfg);

    void registerParticleCollider(BuiltInParticle& p, const Emitter& emitter);
    void unregisterParticleCollider(BuiltInParticle& p);

    void initShaders();
    int getEffectiveMaxParticles(const ParticleConfig& cfg) const;

    // Sérialisation JSON
    nlohmann::json configToJson(const ParticleConfig& cfg);
    ParticleConfig jsonToConfig(const nlohmann::json& j);
    nlohmann::json colorToJson(const sf::Color& c);
    sf::Color jsonToColor(const nlohmann::json& j);

    // Prédés
    void presetFire(const std::string& name, const sf::Vector2f& pos);
    void presetSmoke(const std::string& name, const sf::Vector2f& pos);
    void presetExplosion(const std::string& name, const sf::Vector2f& pos);
    void presetSpark(const std::string& name, const sf::Vector2f& pos);
    void presetMagic(const std::string& name, const sf::Vector2f& pos);
    void presetBlood(const std::string& name, const sf::Vector2f& pos);
    void presetBubble(const std::string& name, const sf::Vector2f& pos);
    void presetStars(const std::string& name, const sf::Vector2f& pos);
    void presetRain(const std::string& name, const sf::Vector2f& pos);
    void presetSnow(const std::string& name, const sf::Vector2f& pos);
    void presetConfetti(const std::string& name, const sf::Vector2f& pos);
    void presetHearts(const std::string& name, const sf::Vector2f& pos);
    void presetPortal(const std::string& name, const sf::Vector2f& pos);
    void presetElectric(const std::string& name, const sf::Vector2f& pos);

public:
    ParticleSystem();
    ~ParticleSystem();

    // =========================================================
    // OPTIONS DE QUALITÉ & PERFORMANCE
    // =========================================================
    void setQuality(ParticleQuality quality);
    ParticleQuality getQuality() const { return m_quality; }
    void setResolutionScale(float scale);
    float getResolutionScale() const { return m_resolutionScale; }
    void setTimeScale(float scale);
    float getTimeScale() const { return m_timeScale; }
    void setGlowEnabled(bool enabled) { m_glowEnabled = enabled; }
    bool isGlowEnabled() const { return m_glowEnabled; }
    void setTrailsEnabled(bool enabled) { m_trailsEnabled = enabled; }
    bool isTrailsEnabled() const { return m_trailsEnabled; }
    void setGlobalMaxParticles(int max) { m_globalMaxParticles = std::max(0, max); }
    int getGlobalMaxParticles() const { return m_globalMaxParticles; }

    // =========================================================
    // CHAMPS DE FORCE (VENT & ATTRACTEURS)
    // =========================================================
    void setGlobalWind(const sf::Vector2f& wind) { m_globalWind = wind; }
    sf::Vector2f getGlobalWind() const { return m_globalWind; }
    void addAttractor(const std::string& id, const sf::Vector2f& pos,
                      float strength = 250.f, float radius = 320.f, bool vortex = false);
    void removeAttractor(const std::string& id);
    void clearAttractors();

    // =========================================================
    // GESTION DES ÉMETTEURS
    // =========================================================
    void addEmitter(const std::string& name, const sf::Vector2f& position = {0.f, 0.f});
    void removeEmitter(const std::string& name);
    Emitter& getEmitter(const std::string& name);
    bool hasEmitter(const std::string& name) const;
    void clear();
    void clearAllEffects();

    // =========================================================
    // CONFIGURATION
    // =========================================================
    void setPosition(const std::string& name, float x, float y);
    void setPosition(const std::string& name, const sf::Vector2f& pos);
    void setActive(const std::string& name, bool active);
    void setPaused(const std::string& name, bool paused);
    void setLoop(const std::string& name, bool loop);
    void setConfig(const std::string& name, const ParticleConfig& config);
    ParticleConfig& getConfig(const std::string& name);

    void setSize(const std::string& name, float startSize, float endSize);
    void setSizeRandom(const std::string& name, float minSize, float maxSize);
    void setColor(const std::string& name, const sf::Color& start, const sf::Color& end);
    void setColorRandom(const std::string& name, const sf::Color& min, const sf::Color& max);
    void setGravity(const std::string& name, float gravity);
    void setDrag(const std::string& name, float drag);
    void setTurbulence(const std::string& name, float turbulence);
    void setSpeed(const std::string& name, float minSpeed, float maxSpeed);
    void setLifetime(const std::string& name, float minLifetime, float maxLifetime);
    void setDirection(const std::string& name, float angleDegrees, float spread);
    void setDirection(const std::string& name, const sf::Vector2f& direction, float spread);
    void setEmissionRate(const std::string& name, float rate);
    void setMaxParticles(const std::string& name, int max);
    void setShape(const std::string& name, ParticleShape shape);
    void setGlow(const std::string& name, bool enable, float intensity = 0.5f);
    void setTrail(const std::string& name, bool enable, float length = 0.5f);

    void setPhysicsEnabled(const std::string& name, bool enabled);
    void setPhysicsCollisionTag(const std::string& name, const std::string& tag);
    void setCollisionSystem(win::Physics::CollisionSystem* system) { m_collisionSystem = system; }
    void setWorldPhysics(win::Physics::WorldPhysics* physics) { m_worldPhysics = physics; }

    void setTexture(const std::string& name, sf::Texture& texture);
    void setAnimationFrames(const std::string& name, const std::vector<sf::Texture*>& frames, float fps);

    void setEmitterPoint(const std::string& name);
    void setEmitterCircle(const std::string& name, float radius);
    void setEmitterRectangle(const std::string& name, float width, float height);
    void setEmitterLine(const std::string& name, float length);
    void setEmitterRing(const std::string& name, float radius, float thickness);
    void setEmitterCone(const std::string& name, float radius, float angle);

    void addPreset(const std::string& name, PresetType presetType, const sf::Vector2f& position);

    // =========================================================
    // ACTIONS
    // =========================================================
    void burst(const std::string& name, int count);
    void stop(const std::string& name);
    void stopAll();
    void clearParticles(const std::string& name);

    // =========================================================
    // CALLBACKS
    // =========================================================
    void setOnParticleUpdate(const std::string& name, std::function<void(BuiltInParticle&, float)> callback);
    void setOnParticleDeath(const std::string& name, std::function<void(BuiltInParticle&)> callback);
    void setOnEmitterFinish(const std::string& name, std::function<void()> callback);

    // =========================================================
    // IMPORT / EXPORT JSON
    // =========================================================
    bool saveConfigJSON(const std::string& emitterName, const std::string& filePath);
    bool loadConfigJSON(const std::string& emitterName, const std::string& filePath);
    std::string exportConfigToJSON(const std::string& emitterName);
    bool importConfigFromJSON(const std::string& emitterName, const std::string& jsonString);

    // =========================================================
    // IMPORT / EXPORT INI (SimpleIni)
    // =========================================================
    bool saveConfigINI(const std::string& emitterName, const std::string& filePath);
    bool loadConfigINI(const std::string& emitterName, const std::string& filePath);
    void loadFromINI(const std::string& emitterName, const std::string& filePath);
    void saveToINI(const std::string& emitterName, const std::string& filePath);

    // =========================================================
    // UTILITAIRES
    // =========================================================
    bool saveAllConfigsJSON(const std::string& directoryPath);
    bool loadAllConfigsJSON(const std::string& directoryPath);
    std::vector<std::string> getEmitterNames() const;

    // =========================================================
    // UPDATE / RENDER
    // =========================================================
    void update(float dt);
    void render(sf::RenderWindow& window);

    // =========================================================
    // STATS
    // =========================================================
    size_t getEmitterCount() const;
    size_t getParticleCount() const;
    size_t getParticleCount(const std::string& name) const;
    void printStats() const;
};

} // namespace Effects
} // namespace win