// win/Effects/ParticleSystem.cpp
#include <win/Effects/ParticleSystem.hpp>
#include <win/Effects/Shaders.hpp>
#include <win/Utils/Logger.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <chrono>
#include <filesystem>

namespace win {
namespace Effects {

namespace {
constexpr float kPi = 3.14159265f;

inline sf::Vector2f rotateVec(const sf::Vector2f& v, float cosA, float sinA) {
    return {v.x * cosA - v.y * sinA, v.x * sinA + v.y * cosA};
}

inline void appendTriangle(sf::VertexArray& va,
                           const sf::Vector2f& a, const sf::Vector2f& b, const sf::Vector2f& c,
                           const sf::Color& col) {
    va.append(sf::Vertex{a, col});
    va.append(sf::Vertex{b, col});
    va.append(sf::Vertex{c, col});
}

inline void appendCircleBatch(sf::VertexArray& va, const sf::Vector2f& center,
                              float radius, const sf::Color& col, int segments) {
    if (radius <= 0.f || col.a == 0) return;
    const float step = (2.f * kPi) / static_cast<float>(segments);
    for (int i = 0; i < segments; ++i) {
        float a0 = step * static_cast<float>(i);
        float a1 = step * static_cast<float>(i + 1);
        sf::Vector2f p0 = {center.x + std::cos(a0) * radius, center.y + std::sin(a0) * radius};
        sf::Vector2f p1 = {center.x + std::cos(a1) * radius, center.y + std::sin(a1) * radius};
        appendTriangle(va, center, p0, p1, col);
    }
}

inline void appendGlowCircleBatch(sf::VertexArray& va, const sf::Vector2f& center,
                                  float radius, const sf::Color& col, int segments) {
    if (radius <= 0.f || col.a == 0) return;
    sf::Color centerCol = col;
    sf::Color edgeCol = col;
    edgeCol.a = 0;
    const float step = (2.f * kPi) / static_cast<float>(segments);
    for (int i = 0; i < segments; ++i) {
        float a0 = step * static_cast<float>(i);
        float a1 = step * static_cast<float>(i + 1);
        sf::Vector2f p0 = {center.x + std::cos(a0) * radius, center.y + std::sin(a0) * radius};
        sf::Vector2f p1 = {center.x + std::cos(a1) * radius, center.y + std::sin(a1) * radius};
        va.append(sf::Vertex{center, centerCol});
        va.append(sf::Vertex{p0, edgeCol});
        va.append(sf::Vertex{p1, edgeCol});
    }
}
} // namespace

// =========================================================
// CONSTRUCTEUR / DESTRUCTEUR
// =========================================================
ParticleSystem::ParticleSystem()
    : m_rng(static_cast<unsigned int>(std::chrono::steady_clock::now().time_since_epoch().count())),
      m_dist(0.0f, 1.0f) {
    initShaders();
    WIN_LOG_INFO("ParticleSystem created");
}

ParticleSystem::~ParticleSystem() {
    WIN_LOG_INFO("ParticleSystem destroyed");
    clear();
}

void ParticleSystem::initShaders() {
    if (!sf::Shader::isAvailable()) {
        m_shadersReady = false;
        return;
    }
    m_shadersReady = m_glowShader.loadFromMemory(Shaders::GLOW, sf::Shader::Type::Fragment);
}

// =========================================================
// OPTIONS DE QUALITÉ & PERFORMANCE
// =========================================================
void ParticleSystem::setQuality(ParticleQuality quality) {
    m_quality = quality;
    switch (quality) {
        case ParticleQuality::Low:
            m_resolutionScale = 0.35f;
            m_glowEnabled = false;
            m_trailsEnabled = false;
            break;
        case ParticleQuality::Medium:
            m_resolutionScale = 0.65f;
            m_glowEnabled = true;
            m_trailsEnabled = true;
            break;
        case ParticleQuality::High:
            m_resolutionScale = 1.00f;
            m_glowEnabled = true;
            m_trailsEnabled = true;
            break;
        case ParticleQuality::Ultra:
            m_resolutionScale = 1.50f;
            m_glowEnabled = true;
            m_trailsEnabled = true;
            break;
    }
}

void ParticleSystem::setResolutionScale(float scale) {
    if (!std::isfinite(scale)) return;
    m_resolutionScale = std::clamp(scale, 0.25f, 2.0f);
}

void ParticleSystem::setTimeScale(float scale) {
    if (!std::isfinite(scale)) return;
    m_timeScale = std::clamp(scale, 0.0f, 4.0f);
}

int ParticleSystem::getEffectiveMaxParticles(const ParticleConfig& cfg) const {
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(cfg.maxParticles) * m_resolutionScale)));
}

// =========================================================
// CHAMPS DE FORCE (VENT & ATTRACTEURS)
// =========================================================
void ParticleSystem::addAttractor(const std::string& id, const sf::Vector2f& pos,
                                  float strength, float radius, bool vortex) {
    for (auto& a : m_attractors) {
        if (a.id == id) {
            a.position = pos;
            a.strength = strength;
            a.radius = std::max(1.f, radius);
            a.vortex = vortex;
            return;
        }
    }
    ParticleAttractor att;
    att.id = id;
    att.position = pos;
    att.strength = strength;
    att.radius = std::max(1.f, radius);
    att.vortex = vortex;
    m_attractors.push_back(std::move(att));
}

void ParticleSystem::removeAttractor(const std::string& id) {
    m_attractors.erase(
        std::remove_if(m_attractors.begin(), m_attractors.end(),
            [&](const ParticleAttractor& a) { return a.id == id; }),
        m_attractors.end());
}

void ParticleSystem::clearAttractors() {
    m_attractors.clear();
}

// =========================================================
// UTILITAIRES
// =========================================================
float ParticleSystem::randomFloat(float min, float max) {
    if (max < min) std::swap(min, max);
    return min + m_dist(m_rng) * (max - min);
}

sf::Color ParticleSystem::randomColor(const sf::Color& min, const sf::Color& max) {
    float tR = m_dist(m_rng);
    float tG = m_dist(m_rng);
    float tB = m_dist(m_rng);
    float tA = m_dist(m_rng);
    auto lerpU8 = [](uint8_t a, uint8_t b, float t) -> uint8_t {
        float v = static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * t;
        return static_cast<uint8_t>(std::clamp(std::lround(v), 0L, 255L));
    };
    return sf::Color(
        lerpU8(min.r, max.r, tR),
        lerpU8(min.g, max.g, tG),
        lerpU8(min.b, max.b, tB),
        lerpU8(min.a, max.a, tA)
    );
}

sf::Vector2f ParticleSystem::randomDirection(const Emitter& emitter) {
    float angleRad;
    if (emitter.config.radialDirection) {
        sf::Vector2f dir = emitter.position - emitter.config.direction;
        angleRad = std::atan2(dir.y, dir.x);
    } else {
        float baseAngle = std::atan2(emitter.config.direction.y, emitter.config.direction.x);
        float spreadRad = emitter.config.spread * kPi / 180.f;
        angleRad = baseAngle + randomFloat(-spreadRad * 0.5f, spreadRad * 0.5f);
    }
    return {std::cos(angleRad), std::sin(angleRad)};
}

sf::Vector2f ParticleSystem::randomPosition(const Emitter& emitter) {
    const auto& cfg = emitter.config;
    sf::Vector2f pos = emitter.position;
    switch (cfg.emitterShape) {
        case EmitterShape::Point:
        case EmitterShape::Burst:
            break;
        case EmitterShape::Circle: {
            float angle = randomFloat(0.f, 2.f * kPi);
            float radius = std::sqrt(randomFloat(0.f, 1.f)) * cfg.emitterRadius;
            pos.x += std::cos(angle) * radius;
            pos.y += std::sin(angle) * radius;
            break;
        }
        case EmitterShape::Rectangle:
            pos.x += randomFloat(-cfg.emitterSize.x * 0.5f, cfg.emitterSize.x * 0.5f);
            pos.y += randomFloat(-cfg.emitterSize.y * 0.5f, cfg.emitterSize.y * 0.5f);
            break;
        case EmitterShape::Line:
            pos.x += randomFloat(-cfg.emitterSize.x * 0.5f, cfg.emitterSize.x * 0.5f);
            break;
        case EmitterShape::Ring: {
            float angle = randomFloat(0.f, 2.f * kPi);
            float radius = cfg.emitterRadius + randomFloat(-cfg.emitterRingThickness * 0.5f, cfg.emitterRingThickness * 0.5f);
            pos.x += std::cos(angle) * radius;
            pos.y += std::sin(angle) * radius;
            break;
        }
        case EmitterShape::Cone: {
            float baseAngle = std::atan2(cfg.direction.y, cfg.direction.x);
            float angleRad = baseAngle + randomFloat(-cfg.emitterConeAngle * 0.5f, cfg.emitterConeAngle * 0.5f) * kPi / 180.f;
            float radius = randomFloat(0.f, cfg.emitterRadius);
            pos.x += std::cos(angleRad) * radius;
            pos.y += std::sin(angleRad) * radius;
            break;
        }
        default: break;
    }
    return pos;
}

// =========================================================
// COLLIDERS
// =========================================================
void ParticleSystem::registerParticleCollider(BuiltInParticle& p, const Emitter& emitter) {
    if (!emitter.config.physics.enabled) return;
    if (!emitter.config.physics.useCollisionSystem) return;
    if (m_collisionSystem == nullptr) return;
    p.hasCollider = true;
    p.collisionTag = emitter.config.physics.collisionTag + "_" + std::to_string(m_nextParticleId++);
    sf::FloatRect bounds;
    if (emitter.config.shape == ParticleShape::Circle) {
        bounds = sf::FloatRect({p.position.x - p.size, p.position.y - p.size}, {p.size * 2.f, p.size * 2.f});
    } else {
        bounds = sf::FloatRect({p.position.x - p.size * 0.5f, p.position.y - p.size * 0.5f}, {p.size, p.size});
    }
    p.collisionBounds = bounds;
    const sf::Vector2f colliderSize = emitter.config.shape == ParticleShape::Circle
        ? sf::Vector2f{p.size * 2.f, p.size * 2.f}
        : sf::Vector2f{p.size, p.size};
    m_collisionSystem->addBox(p.collisionTag, colliderSize, {0, 0},
                              emitter.config.physics.isTrigger ? Physics::BodyType::Trigger : Physics::BodyType::Dynamic);
    if (m_collisionSystem->getCollider(p.collisionTag)) {
        m_collisionSystem->getCollider(p.collisionTag)->isTrigger = emitter.config.physics.isTrigger;
    }
}

void ParticleSystem::unregisterParticleCollider(BuiltInParticle& p) {
    if (!p.hasCollider) return;
    if (m_collisionSystem != nullptr) m_collisionSystem->removeCollider(p.collisionTag);
    p.hasCollider = false;
}

// =========================================================
// SPAWN PARTICULE
// =========================================================
void ParticleSystem::spawnParticle(Emitter& emitter) {
    if (static_cast<int>(emitter.particles.size()) >= getEffectiveMaxParticles(emitter.config)) return;
    if (m_globalMaxParticles > 0 && static_cast<int>(getParticleCount()) >= m_globalMaxParticles) return;

    const auto& cfg = emitter.config;
    BuiltInParticle p;
    p.position = randomPosition(emitter);

    sf::Vector2f dir = randomDirection(emitter);
    float speed = randomFloat(cfg.minSpeed, cfg.maxSpeed);
    p.velocity = dir * speed;

    if (cfg.sizeRandom) {
        p.initialSize = randomFloat(cfg.minSize, cfg.maxSize);
        float ratio = (cfg.startSize != 0.f) ? (cfg.endSize / cfg.startSize) : 0.f;
        p.endSize = p.initialSize * ratio;
    } else {
        p.initialSize = cfg.startSize;
        p.endSize = cfg.endSize;
    }
    p.size = p.initialSize;

    if (cfg.colorRandom) {
        p.initialColor = randomColor(cfg.minColor, cfg.maxColor);
        p.targetColor = p.initialColor;
        p.targetColor.a = 0;
    } else {
        p.initialColor = cfg.startColor;
        p.targetColor = cfg.endColor;
    }
    p.color = p.initialColor;

    p.lifetime = std::max(0.01f, randomFloat(cfg.minLifetime, cfg.maxLifetime));
    p.maxLifetime = p.lifetime;

    if (cfg.rotate) p.rotationSpeed = randomFloat(cfg.minRotationSpeed, cfg.maxRotationSpeed);
    if (cfg.useTexture && cfg.texture) p.texture = cfg.texture;
    if (!cfg.animationFrames.empty()) {
        p.texture = cfg.animationFrames[0];
        p.animated = true;
    }
    if (cfg.trail && m_trailsEnabled) {
        p.trailPositions.push_back(p.position);
        p.trailColors.push_back(p.color);
    }

    p.active = true;
    p.justEmitted = true;

    if (cfg.physics.enabled && cfg.physics.useWorldPhysics && m_worldPhysics != nullptr) {
        p.hasPhysicsBody = true;
        p.physicsBodyTag = "particle_" + std::to_string(m_nextParticleId++);
        Physics::Box2DBodyType box2dType;
        switch (cfg.physics.bodyType) {
            case Physics::BodyType::Static: box2dType = Physics::Box2DBodyType::Static; break;
            case Physics::BodyType::Dynamic: box2dType = Physics::Box2DBodyType::Dynamic; break;
            case Physics::BodyType::Kinematic: box2dType = Physics::Box2DBodyType::Kinematic; break;
            default: box2dType = Physics::Box2DBodyType::Dynamic; break;
        }
        if (cfg.shape == ParticleShape::Circle) {
            m_worldPhysics->createCircle(p.physicsBodyTag, p.position.x, p.position.y, p.size,
                box2dType, cfg.physics.density, cfg.physics.friction, cfg.physics.restitution);
        } else {
            m_worldPhysics->createBox(p.physicsBodyTag, p.position.x, p.position.y, p.size, p.size,
                box2dType, cfg.physics.density, cfg.physics.friction, cfg.physics.restitution);
        }
        m_worldPhysics->setLinearVelocity(p.physicsBodyTag, p.velocity.x, p.velocity.y);
    }
    if (cfg.physics.enabled && cfg.physics.useCollisionSystem && m_collisionSystem != nullptr) {
        registerParticleCollider(p, emitter);
    }
    emitter.particles.push_back(std::move(p));
}

// =========================================================
// UPDATE PHYSICS
// =========================================================
void ParticleSystem::updateParticlePhysics(BuiltInParticle& p, float dt, const ParticlePhysicsConfig& config, Emitter& emitter) {
    if (config.useWorldPhysics && m_worldPhysics != nullptr && p.hasPhysicsBody) {
        p.position = m_worldPhysics->getPosition(p.physicsBodyTag);
        p.velocity = m_worldPhysics->getLinearVelocity(p.physicsBodyTag);
        if (config.useCollisionSystem && p.hasCollider && m_collisionSystem != nullptr) {
            sf::FloatRect bounds;
            if (emitter.config.shape == ParticleShape::Circle) {
                bounds = sf::FloatRect({p.position.x - p.size, p.position.y - p.size}, {p.size * 2.f, p.size * 2.f});
            } else {
                bounds = sf::FloatRect({p.position.x - p.size * 0.5f, p.position.y - p.size * 0.5f}, {p.size, p.size});
            }
            p.collisionBounds = bounds;
            m_collisionSystem->updateCollider(p.collisionTag, p.position, 0.f);   // CENTRE (avant : coin haut-gauche)
        }
        return;
    }

    // Gravité + Vent global
    p.velocity.y += emitter.config.gravity * dt;
    p.velocity += m_globalWind * dt;

    // Champs de force / Attracteurs / Vortex
    for (const auto& att : m_attractors) {
        sf::Vector2f delta = att.position - p.position;
        float distSq = delta.x * delta.x + delta.y * delta.y;
        float radSq = att.radius * att.radius;
        if (distSq > 1.f && distSq < radSq) {
            float dist = std::sqrt(distSq);
            float falloff = 1.f - (dist / att.radius);
            sf::Vector2f dir = delta / dist;
            if (att.vortex) {
                sf::Vector2f tangent = {-dir.y, dir.x};
                p.velocity += (tangent * att.strength + dir * (att.strength * 0.25f)) * falloff * dt;
            } else {
                p.velocity += dir * (att.strength * falloff * dt);
            }
        }
    }

    // Damping sûr (jamais négatif même sur lag spike)
    float damping = std::max(0.f, 1.f - std::max(0.f, emitter.config.drag) * dt);
    p.velocity.x *= damping;
    p.velocity.y *= damping;

    if (emitter.config.turbulence > 0.f) {
        p.velocity.x += randomFloat(-emitter.config.turbulence, emitter.config.turbulence) * dt;
        p.velocity.y += randomFloat(-emitter.config.turbulence, emitter.config.turbulence) * dt;
    }

    p.position += p.velocity * dt;

    if (config.useCollisionSystem && p.hasCollider && m_collisionSystem != nullptr) {
        sf::FloatRect bounds;
        if (emitter.config.shape == ParticleShape::Circle) {
            bounds = sf::FloatRect({p.position.x - p.size, p.position.y - p.size}, {p.size * 2.f, p.size * 2.f});
        } else {
            bounds = sf::FloatRect({p.position.x - p.size * 0.5f, p.position.y - p.size * 0.5f}, {p.size, p.size});
        }
        p.collisionBounds = bounds;
        m_collisionSystem->updateCollider(p.collisionTag, p.position, 0.f);   // CENTRE (avant : coin haut-gauche)
    }
}

// =========================================================
// UPDATE PARTICLE
// =========================================================
void ParticleSystem::updateParticle(BuiltInParticle& p, float dt, const ParticleConfig& cfg, Emitter& emitter) {
    updateParticlePhysics(p, dt, cfg.physics, emitter);
    if (cfg.rotate) p.rotation += p.rotationSpeed * dt;
    if (cfg.alignToDirection && (p.velocity.x != 0.f || p.velocity.y != 0.f)) {
        p.rotation = std::atan2(p.velocity.y, p.velocity.x) * 180.f / kPi;
    }

    p.lifetime -= dt;
    float t = (p.maxLifetime > 0.f) ? std::clamp(1.f - (p.lifetime / p.maxLifetime), 0.f, 1.f) : 1.f;

    if (cfg.fadeOut) {
        auto interpU8 = [t](uint8_t a, uint8_t b) -> uint8_t {
            float v = static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * t;
            return static_cast<uint8_t>(std::clamp(std::lround(v), 0L, 255L));
        };
        p.color = sf::Color(
            interpU8(p.initialColor.r, p.targetColor.r),
            interpU8(p.initialColor.g, p.targetColor.g),
            interpU8(p.initialColor.b, p.targetColor.b),
            interpU8(p.initialColor.a, p.targetColor.a)
        );
    }

    p.size = std::max(0.f, p.initialSize + (p.endSize - p.initialSize) * t);

    if (p.animated && !cfg.animationFrames.empty() && cfg.animationSpeed > 0.f) {
        p.frameTimer += dt;
        float frameInterval = 1.f / cfg.animationSpeed;
        if (p.frameTimer >= frameInterval) {
            p.frameTimer -= frameInterval;
            p.currentFrame = (p.currentFrame + 1) % static_cast<int>(cfg.animationFrames.size());
            p.texture = cfg.animationFrames[p.currentFrame];
        }
    }

    if (cfg.trail && m_trailsEnabled) {
        if (p.justEmitted) p.justEmitted = false;
        p.trailPositions.push_back(p.position);
        p.trailColors.push_back(p.color);
        size_t maxTrail = std::max<size_t>(2, static_cast<size_t>(cfg.trailLength * 45.f * m_resolutionScale));
        while (p.trailPositions.size() > maxTrail) {
            p.trailPositions.erase(p.trailPositions.begin());
            p.trailColors.erase(p.trailColors.begin());
        }
    }
}

// =========================================================
// BATCHING & RENDER
// =========================================================
void ParticleSystem::appendParticleToBatch(const BuiltInParticle& p, const ParticleConfig& cfg) {
    if (p.size <= 0.f || p.color.a == 0) return;

    if (cfg.trail && m_trailsEnabled && p.trailPositions.size() > 1) {
        const size_t n = p.trailPositions.size();
        for (size_t i = 1; i < n; ++i) {
            float alpha = static_cast<float>(i) / static_cast<float>(n);
            sf::Color trailCol = p.trailColors[i];
            trailCol.a = static_cast<uint8_t>(static_cast<float>(trailCol.a) * alpha);
            m_batchLines.append(sf::Vertex{p.trailPositions[i - 1], trailCol});
            m_batchLines.append(sf::Vertex{p.trailPositions[i], trailCol});
        }
    }

    const int circleSegments = (m_quality == ParticleQuality::Low) ? 8 : 12;

    // Halo de glow additif pour toutes les formes géométriques
    if (cfg.glow && m_glowEnabled && cfg.shape != ParticleShape::Sprite) {
        sf::Color glowCol = p.color;
        float glowAlpha = std::clamp(cfg.glowIntensity, 0.f, 1.5f) * 0.45f * static_cast<float>(p.color.a);
        glowCol.a = static_cast<uint8_t>(std::clamp(std::lround(glowAlpha), 0L, 255L));
        appendGlowCircleBatch(m_batchGlowTriangles, p.position, p.size * 2.2f, glowCol, 10);
    }

    const float rad = p.rotation * kPi / 180.f;
    const float cosA = std::cos(rad);
    const float sinA = std::sin(rad);

    switch (cfg.shape) {
        case ParticleShape::Circle: {
            appendCircleBatch(m_batchTriangles, p.position, p.size, p.color, circleSegments);
            break;
        }
        case ParticleShape::Rectangle: {
            float h = p.size * 0.5f;
            sf::Vector2f c0 = p.position + rotateVec({-h, -h}, cosA, sinA);
            sf::Vector2f c1 = p.position + rotateVec({ h, -h}, cosA, sinA);
            sf::Vector2f c2 = p.position + rotateVec({ h,  h}, cosA, sinA);
            sf::Vector2f c3 = p.position + rotateVec({-h,  h}, cosA, sinA);
            appendTriangle(m_batchTriangles, c0, c1, c2, p.color);
            appendTriangle(m_batchTriangles, c0, c2, c3, p.color);
            break;
        }
        case ParticleShape::Line: {
            sf::Vector2f tail = p.position - p.velocity * 0.05f;
            sf::Color tailCol = p.color;
            tailCol.a = 0;
            m_batchLines.append(sf::Vertex{p.position, p.color});
            m_batchLines.append(sf::Vertex{tail, tailCol});
            break;
        }
        case ParticleShape::Triangle: {
            float r = p.size;
            sf::Vector2f v0 = p.position + rotateVec({0.f, -r}, cosA, sinA);
            sf::Vector2f v1 = p.position + rotateVec({r * 0.866f, r * 0.5f}, cosA, sinA);
            sf::Vector2f v2 = p.position + rotateVec({-r * 0.866f, r * 0.5f}, cosA, sinA);
            appendTriangle(m_batchTriangles, v0, v1, v2, p.color);
            break;
        }
        case ParticleShape::Star: {
            sf::Vector2f pts[10];
            for (int i = 0; i < 10; ++i) {
                float a = (static_cast<float>(i) * 36.f) * kPi / 180.f;
                float r = (i % 2 == 0) ? p.size : p.size * 0.45f;
                pts[i] = p.position + rotateVec({std::cos(a) * r, std::sin(a) * r}, cosA, sinA);
            }
            for (int i = 0; i < 10; ++i) {
                appendTriangle(m_batchTriangles, p.position, pts[i], pts[(i + 1) % 10], p.color);
            }
            break;
        }
        case ParticleShape::Heart: {
            float s = p.size;
            const sf::Vector2f raw[8] = {
                {0.f, s * 0.55f},
                {-s * 0.55f, 0.f},
                {-s * 0.55f, -s * 0.35f},
                {-s * 0.28f, -s * 0.55f},
                {0.f, -s * 0.22f},
                {s * 0.28f, -s * 0.55f},
                {s * 0.55f, -s * 0.35f},
                {s * 0.55f, 0.f}
            };
            sf::Vector2f pts[8];
            for (int i = 0; i < 8; ++i) pts[i] = p.position + rotateVec(raw[i], cosA, sinA);
            for (int i = 0; i < 8; ++i) {
                appendTriangle(m_batchTriangles, p.position, pts[i], pts[(i + 1) % 8], p.color);
            }
            break;
        }
        case ParticleShape::Sprite:
            // Géré par renderSpriteParticle
            break;
    }
}

void ParticleSystem::renderSpriteParticle(sf::RenderWindow& window, const BuiltInParticle& p, const ParticleConfig& cfg) {
    if (p.size <= 0.f) return;
    if (p.texture && p.texture->getSize().x > 0) {
        sf::Sprite sprite(*p.texture);
        float texWidth = static_cast<float>(p.texture->getSize().x);
        float texHeight = static_cast<float>(p.texture->getSize().y);
        sprite.setOrigin({texWidth * 0.5f, texHeight * 0.5f});
        sprite.setPosition(p.position);
        sprite.setColor(p.color);
        float scale = p.size / texWidth;
        sprite.setScale({scale, scale});
        sprite.setRotation(sf::degrees(p.rotation));

        if (cfg.glow && m_glowEnabled && m_shadersReady) {
            m_glowShader.setUniform("u_texture", sf::Shader::CurrentTexture);
            m_glowShader.setUniform("u_intensity", cfg.glowIntensity);
            sf::RenderStates states;
            states.shader = &m_glowShader;
            states.blendMode = sf::BlendAdd;
            window.draw(sprite, states);
        } else {
            window.draw(sprite);
        }
    } else {
        appendCircleBatch(m_batchTriangles, p.position, p.size, p.color, 10);
    }
}

// =========================================================
// EMITTER MANAGEMENT
// =========================================================
void ParticleSystem::addEmitter(const std::string& name, const sf::Vector2f& position) {
    if (hasEmitter(name)) {
        auto& existing = getEmitter(name);
        existing.position = position;
        existing.active = true;
        existing.paused = false;
        existing.finished = false;
        existing.burstDone = false;
        existing.emitTimer = 0.f;
        existing.burstTimer = 0.f;
        return;
    }
    Emitter e;
    e.name = name;
    e.position = position;
    e.collisionSystem = m_collisionSystem;
    e.worldPhysics = m_worldPhysics;
    m_emitters.push_back(std::move(e));
}

void ParticleSystem::removeEmitter(const std::string& name) {
    for (auto& e : m_emitters) {
        if (e.name == name) {
            for (auto& p : e.particles) {
                unregisterParticleCollider(p);
                if (p.hasPhysicsBody && m_worldPhysics != nullptr) {
                    m_worldPhysics->destroyBody(p.physicsBodyTag);
                }
            }
            e.particles.clear();
        }
    }
    m_emitters.erase(
        std::remove_if(m_emitters.begin(), m_emitters.end(),
            [&](const Emitter& e) { return e.name == name; }),
        m_emitters.end());
}

Emitter& ParticleSystem::getEmitter(const std::string& name) {
    for (auto& e : m_emitters) if (e.name == name) return e;
    throw std::runtime_error("Emitter not found: " + name);
}

bool ParticleSystem::hasEmitter(const std::string& name) const {
    for (const auto& e : m_emitters) if (e.name == name) return true;
    return false;
}

void ParticleSystem::clear() {
    for (auto& e : m_emitters) {
        for (auto& p : e.particles) {
            unregisterParticleCollider(p);
            if (p.hasPhysicsBody && m_worldPhysics != nullptr) m_worldPhysics->destroyBody(p.physicsBodyTag);
        }
    }
    m_emitters.clear();
}

void ParticleSystem::clearAllEffects() {
    for (auto& emitter : m_emitters) {
        for (auto& p : emitter.particles) {
            unregisterParticleCollider(p);
            if (p.hasPhysicsBody && m_worldPhysics != nullptr) {
                m_worldPhysics->destroyBody(p.physicsBodyTag);
            }
        }
        emitter.particles.clear();
        emitter.active = false;
        emitter.finished = true;
    }
    m_emitters.clear();
    WIN_LOG_INFO("All particle effects cleared");
}

// =========================================================
// CONFIGURATION (setters)
// =========================================================
void ParticleSystem::setPosition(const std::string& name, float x, float y) { getEmitter(name).position = {x, y}; }
void ParticleSystem::setPosition(const std::string& name, const sf::Vector2f& pos) { getEmitter(name).position = pos; }
void ParticleSystem::setActive(const std::string& name, bool active) { getEmitter(name).active = active; }
void ParticleSystem::setPaused(const std::string& name, bool paused) { getEmitter(name).paused = paused; }
void ParticleSystem::setLoop(const std::string& name, bool loop) { getEmitter(name).loop = loop; }
void ParticleSystem::setConfig(const std::string& name, const ParticleConfig& config) { getEmitter(name).config = config; }
ParticleConfig& ParticleSystem::getConfig(const std::string& name) { return getEmitter(name).config; }
void ParticleSystem::setPhysicsEnabled(const std::string& name, bool enabled) { getEmitter(name).config.physics.enabled = enabled; }
void ParticleSystem::setPhysicsCollisionTag(const std::string& name, const std::string& tag) { getEmitter(name).config.physics.collisionTag = tag; }
void ParticleSystem::setSize(const std::string& name, float startSize, float endSize) { auto& cfg = getEmitter(name).config; cfg.startSize = startSize; cfg.endSize = endSize; cfg.sizeRandom = false; }
void ParticleSystem::setSizeRandom(const std::string& name, float minSize, float maxSize) { auto& cfg = getEmitter(name).config; cfg.minSize = minSize; cfg.maxSize = maxSize; cfg.sizeRandom = true; }
void ParticleSystem::setColor(const std::string& name, const sf::Color& start, const sf::Color& end) { auto& cfg = getEmitter(name).config; cfg.startColor = start; cfg.endColor = end; cfg.colorRandom = false; }
void ParticleSystem::setColorRandom(const std::string& name, const sf::Color& min, const sf::Color& max) { auto& cfg = getEmitter(name).config; cfg.minColor = min; cfg.maxColor = max; cfg.colorRandom = true; }
void ParticleSystem::setGravity(const std::string& name, float gravity) { getEmitter(name).config.gravity = gravity; }
void ParticleSystem::setDrag(const std::string& name, float drag) { getEmitter(name).config.drag = drag; }
void ParticleSystem::setTurbulence(const std::string& name, float turbulence) { getEmitter(name).config.turbulence = turbulence; }
void ParticleSystem::setSpeed(const std::string& name, float minSpeed, float maxSpeed) { auto& cfg = getEmitter(name).config; cfg.minSpeed = minSpeed; cfg.maxSpeed = maxSpeed; }
void ParticleSystem::setLifetime(const std::string& name, float minLifetime, float maxLifetime) { auto& cfg = getEmitter(name).config; cfg.minLifetime = minLifetime; cfg.maxLifetime = maxLifetime; }
void ParticleSystem::setDirection(const std::string& name, float angleDegrees, float spread) { auto& cfg = getEmitter(name).config; float angleRad = angleDegrees * kPi / 180.f; cfg.direction = {std::cos(angleRad), std::sin(angleRad)}; cfg.spread = spread; }
void ParticleSystem::setDirection(const std::string& name, const sf::Vector2f& direction, float spread) { auto& cfg = getEmitter(name).config; cfg.direction = direction; cfg.spread = spread; }
void ParticleSystem::setEmissionRate(const std::string& name, float rate) {
    if (std::isfinite(rate)) getEmitter(name).config.emissionRate = rate;
}
void ParticleSystem::setMaxParticles(const std::string& name, int max) { getEmitter(name).config.maxParticles = max; }
void ParticleSystem::setShape(const std::string& name, ParticleShape shape) { getEmitter(name).config.shape = shape; }
void ParticleSystem::setGlow(const std::string& name, bool enable, float intensity) { auto& cfg = getEmitter(name).config; cfg.glow = enable; cfg.glowIntensity = intensity; }
void ParticleSystem::setTrail(const std::string& name, bool enable, float length) { auto& cfg = getEmitter(name).config; cfg.trail = enable; cfg.trailLength = length; }
void ParticleSystem::setTexture(const std::string& name, sf::Texture& texture) { auto& cfg = getEmitter(name).config; cfg.texture = &texture; cfg.useTexture = true; cfg.shape = ParticleShape::Sprite; }
void ParticleSystem::setAnimationFrames(const std::string& name, const std::vector<sf::Texture*>& frames, float fps) { auto& cfg = getEmitter(name).config; cfg.animationFrames = frames; cfg.animationSpeed = fps; cfg.useTexture = true; cfg.shape = ParticleShape::Sprite; if (!frames.empty()) cfg.texture = frames[0]; }
void ParticleSystem::setEmitterPoint(const std::string& name) { getEmitter(name).config.emitterShape = EmitterShape::Point; }
void ParticleSystem::setEmitterCircle(const std::string& name, float radius) { auto& cfg = getEmitter(name).config; cfg.emitterShape = EmitterShape::Circle; cfg.emitterRadius = radius; }
void ParticleSystem::setEmitterRectangle(const std::string& name, float width, float height) { auto& cfg = getEmitter(name).config; cfg.emitterShape = EmitterShape::Rectangle; cfg.emitterSize = {width, height}; }
void ParticleSystem::setEmitterLine(const std::string& name, float length) { auto& cfg = getEmitter(name).config; cfg.emitterShape = EmitterShape::Line; cfg.emitterSize = {length, 0}; }
void ParticleSystem::setEmitterRing(const std::string& name, float radius, float thickness) { auto& cfg = getEmitter(name).config; cfg.emitterShape = EmitterShape::Ring; cfg.emitterRadius = radius; cfg.emitterRingThickness = thickness; }
void ParticleSystem::setEmitterCone(const std::string& name, float radius, float angle) { auto& cfg = getEmitter(name).config; cfg.emitterShape = EmitterShape::Cone; cfg.emitterRadius = radius; cfg.emitterConeAngle = angle; }

// =========================================================
// PRÉDÉFINIS
// =========================================================
void ParticleSystem::addPreset(const std::string& name, PresetType presetType, const sf::Vector2f& position) {
    if (hasEmitter(name)) {
        clearParticles(name);
    }
    addEmitter(name, position);
    getEmitter(name).config = ParticleConfig{};
    getEmitter(name).loop = true;
    switch (presetType) {
        case PresetType::Fire:      presetFire(name, position); break;
        case PresetType::Smoke:     presetSmoke(name, position); break;
        case PresetType::Explosion: presetExplosion(name, position); break;
        case PresetType::Spark:     presetSpark(name, position); break;
        case PresetType::Magic:     presetMagic(name, position); break;
        case PresetType::Blood:     presetBlood(name, position); break;
        case PresetType::Bubble:    presetBubble(name, position); break;
        case PresetType::Stars:     presetStars(name, position); break;
        case PresetType::Rain:      presetRain(name, position); break;
        case PresetType::Snow:      presetSnow(name, position); break;
        case PresetType::Confetti:  presetConfetti(name, position); break;
        case PresetType::Hearts:    presetHearts(name, position); break;
        case PresetType::Portal:    presetPortal(name, position); break;
        case PresetType::Electric:  presetElectric(name, position); break;
    }
}

void ParticleSystem::presetFire(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(255, 170, 20, 255);
    cfg.endColor = sf::Color(255, 30, 0, 0);
    cfg.startSize = 10.f;
    cfg.endSize = 0.f;
    cfg.sizeRandom = true;
    cfg.minSize = 6.f;
    cfg.maxSize = 14.f;
    cfg.gravity = -40.f;
    cfg.minSpeed = 60.f;
    cfg.maxSpeed = 140.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 35.f;
    cfg.turbulence = 80.f;
    cfg.minLifetime = 0.5f;
    cfg.maxLifetime = 1.2f;
    cfg.emissionRate = 65.f;
    cfg.maxParticles = 200;
    cfg.shape = ParticleShape::Circle;
    cfg.glow = true;
    cfg.glowIntensity = 0.85f;
    cfg.fadeOut = true;
}

void ParticleSystem::presetSmoke(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(90, 90, 95, 180);
    cfg.endColor = sf::Color(140, 140, 150, 0);
    cfg.startSize = 10.f;
    cfg.endSize = 34.f;
    cfg.sizeRandom = true;
    cfg.minSize = 8.f;
    cfg.maxSize = 20.f;
    cfg.gravity = -12.f;
    cfg.minSpeed = 25.f;
    cfg.maxSpeed = 55.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 45.f;
    cfg.turbulence = 35.f;
    cfg.minLifetime = 1.5f;
    cfg.maxLifetime = 3.f;
    cfg.emissionRate = 28.f;
    cfg.maxParticles = 150;
    cfg.shape = ParticleShape::Circle;
    cfg.fadeOut = true;
}

void ParticleSystem::presetExplosion(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    e.loop = false;
    e.burstDone = false;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(255, 210, 60, 255);
    cfg.endColor = sf::Color(255, 50, 0, 0);
    cfg.startSize = 8.f;
    cfg.endSize = 0.f;
    cfg.sizeRandom = true;
    cfg.minSize = 4.f;
    cfg.maxSize = 12.f;
    cfg.gravity = 120.f;
    cfg.minSpeed = 120.f;
    cfg.maxSpeed = 380.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 360.f;
    cfg.minLifetime = 0.45f;
    cfg.maxLifetime = 0.95f;
    cfg.emissionRate = 0.f;
    cfg.burstCount = 90;
    cfg.maxParticles = 250;
    cfg.shape = ParticleShape::Circle;
    cfg.glow = true;
    cfg.glowIntensity = 1.0f;
    cfg.trail = true;
    cfg.trailLength = 0.25f;
    cfg.fadeOut = true;
    cfg.emitterShape = EmitterShape::Burst;
}

void ParticleSystem::presetSpark(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(255, 255, 130, 255);
    cfg.endColor = sf::Color(255, 100, 0, 0);
    cfg.startSize = 3.f;
    cfg.endSize = 0.f;
    cfg.sizeRandom = true;
    cfg.minSize = 2.f;
    cfg.maxSize = 5.f;
    cfg.gravity = 240.f;
    cfg.minSpeed = 160.f;
    cfg.maxSpeed = 360.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 60.f;
    cfg.minLifetime = 0.3f;
    cfg.maxLifetime = 0.8f;
    cfg.emissionRate = 95.f;
    cfg.maxParticles = 200;
    cfg.shape = ParticleShape::Line;
    cfg.trail = true;
    cfg.trailLength = 0.2f;
    cfg.fadeOut = true;
}

void ParticleSystem::presetMagic(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(200, 100, 255, 255);
    cfg.endColor = sf::Color(90, 220, 255, 0);
    cfg.startSize = 7.f;
    cfg.endSize = 0.f;
    cfg.sizeRandom = true;
    cfg.minSize = 4.f;
    cfg.maxSize = 10.f;
    cfg.gravity = -30.f;
    cfg.minSpeed = 60.f;
    cfg.maxSpeed = 150.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 55.f;
    cfg.minLifetime = 0.8f;
    cfg.maxLifetime = 1.6f;
    cfg.emissionRate = 50.f;
    cfg.maxParticles = 160;
    cfg.shape = ParticleShape::Star;
    cfg.rotate = true;
    cfg.minRotationSpeed = -180.f;
    cfg.maxRotationSpeed = 180.f;
    cfg.glow = true;
    cfg.glowIntensity = 0.9f;
    cfg.fadeOut = true;
}

void ParticleSystem::presetBlood(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    e.loop = false;
    e.burstDone = false;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(190, 10, 10, 255);
    cfg.endColor = sf::Color(100, 0, 0, 0);
    cfg.startSize = 5.f;
    cfg.endSize = 1.f;
    cfg.sizeRandom = true;
    cfg.minSize = 3.f;
    cfg.maxSize = 8.f;
    cfg.gravity = 360.f;
    cfg.minSpeed = 110.f;
    cfg.maxSpeed = 270.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 95.f;
    cfg.minLifetime = 0.45f;
    cfg.maxLifetime = 0.95f;
    cfg.emissionRate = 0.f;
    cfg.burstCount = 45;
    cfg.maxParticles = 150;
    cfg.shape = ParticleShape::Circle;
    cfg.physics.enabled = true;
    cfg.physics.useCollisionSystem = true;
    cfg.physics.bounceDamping = 0.4f;
    cfg.fadeOut = true;
}

void ParticleSystem::presetBubble(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(150, 210, 255, 190);
    cfg.endColor = sf::Color(100, 160, 220, 0);
    cfg.startSize = 8.f;
    cfg.endSize = 16.f;
    cfg.sizeRandom = true;
    cfg.minSize = 5.f;
    cfg.maxSize = 12.f;
    cfg.gravity = -25.f;
    cfg.minSpeed = 30.f;
    cfg.maxSpeed = 80.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 25.f;
    cfg.turbulence = 40.f;
    cfg.minLifetime = 2.f;
    cfg.maxLifetime = 4.f;
    cfg.emissionRate = 22.f;
    cfg.maxParticles = 120;
    cfg.shape = ParticleShape::Circle;
    cfg.fadeOut = true;
}

void ParticleSystem::presetStars(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(255, 255, 110, 255);
    cfg.endColor = sf::Color(255, 110, 110, 0);
    cfg.startSize = 6.f;
    cfg.endSize = 0.f;
    cfg.sizeRandom = true;
    cfg.minSize = 3.f;
    cfg.maxSize = 9.f;
    cfg.gravity = 10.f;
    cfg.minSpeed = 45.f;
    cfg.maxSpeed = 130.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 360.f;
    cfg.minLifetime = 1.f;
    cfg.maxLifetime = 2.f;
    cfg.emissionRate = 32.f;
    cfg.maxParticles = 120;
    cfg.shape = ParticleShape::Star;
    cfg.rotate = true;
    cfg.minRotationSpeed = -90.f;
    cfg.maxRotationSpeed = 90.f;
    cfg.glow = true;
    cfg.glowIntensity = 0.7f;
    cfg.fadeOut = true;
}

void ParticleSystem::presetRain(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(180, 205, 255, 210);
    cfg.endColor = sf::Color(180, 205, 255, 0);
    cfg.startSize = 2.f;
    cfg.endSize = 2.f;
    cfg.sizeRandom = true;
    cfg.minSize = 1.5f;
    cfg.maxSize = 3.f;
    cfg.gravity = 520.f;
    cfg.minSpeed = 320.f;
    cfg.maxSpeed = 620.f;
    cfg.direction = {0.f, 1.f};
    cfg.spread = 10.f;
    cfg.minLifetime = 0.5f;
    cfg.maxLifetime = 1.1f;
    cfg.emissionRate = 200.f;
    cfg.maxParticles = 500;
    cfg.shape = ParticleShape::Line;
    cfg.emitterShape = EmitterShape::Rectangle;
    cfg.emitterSize = {1920.f, 80.f};
    cfg.fadeOut = true;
}

void ParticleSystem::presetSnow(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(255, 255, 255, 225);
    cfg.endColor = sf::Color(255, 255, 255, 0);
    cfg.startSize = 4.f;
    cfg.endSize = 2.f;
    cfg.sizeRandom = true;
    cfg.minSize = 2.5f;
    cfg.maxSize = 6.f;
    cfg.gravity = 25.f;
    cfg.minSpeed = 30.f;
    cfg.maxSpeed = 80.f;
    cfg.direction = {0.f, 1.f};
    cfg.spread = 30.f;
    cfg.turbulence = 45.f;
    cfg.minLifetime = 3.f;
    cfg.maxLifetime = 5.f;
    cfg.emissionRate = 85.f;
    cfg.maxParticles = 300;
    cfg.shape = ParticleShape::Circle;
    cfg.emitterShape = EmitterShape::Rectangle;
    cfg.emitterSize = {1920.f, 80.f};
    cfg.fadeOut = true;
}

void ParticleSystem::presetConfetti(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    e.loop = false;
    e.burstDone = false;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(255, 100, 100, 255);
    cfg.endColor = sf::Color(100, 100, 255, 0);
    cfg.colorRandom = true;
    cfg.minColor = sf::Color(70, 70, 70, 255);
    cfg.maxColor = sf::Color(255, 255, 255, 255);
    cfg.startSize = 8.f;
    cfg.endSize = 5.f;
    cfg.sizeRandom = true;
    cfg.minSize = 5.f;
    cfg.maxSize = 11.f;
    cfg.gravity = 190.f;
    cfg.minSpeed = 140.f;
    cfg.maxSpeed = 320.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 85.f;
    cfg.minLifetime = 1.5f;
    cfg.maxLifetime = 3.f;
    cfg.emissionRate = 0.f;
    cfg.burstCount = 75;
    cfg.maxParticles = 300;
    cfg.shape = ParticleShape::Rectangle;
    cfg.rotate = true;
    cfg.minRotationSpeed = -220.f;
    cfg.maxRotationSpeed = 220.f;
    cfg.fadeOut = true;
}

void ParticleSystem::presetHearts(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(255, 100, 160, 255);
    cfg.endColor = sf::Color(255, 40, 90, 0);
    cfg.startSize = 10.f;
    cfg.endSize = 0.f;
    cfg.sizeRandom = true;
    cfg.minSize = 6.f;
    cfg.maxSize = 14.f;
    cfg.gravity = -45.f;
    cfg.minSpeed = 40.f;
    cfg.maxSpeed = 100.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 35.f;
    cfg.minLifetime = 1.f;
    cfg.maxLifetime = 2.f;
    cfg.emissionRate = 28.f;
    cfg.maxParticles = 100;
    cfg.shape = ParticleShape::Heart;
    cfg.rotate = true;
    cfg.minRotationSpeed = -60.f;
    cfg.maxRotationSpeed = 60.f;
    cfg.glow = true;
    cfg.glowIntensity = 0.6f;
    cfg.fadeOut = true;
}

void ParticleSystem::presetPortal(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(90, 220, 255, 255);
    cfg.endColor = sf::Color(160, 70, 255, 0);
    cfg.startSize = 6.f;
    cfg.endSize = 1.f;
    cfg.sizeRandom = true;
    cfg.minSize = 3.f;
    cfg.maxSize = 8.f;
    cfg.gravity = 0.f;
    cfg.drag = 0.35f;
    cfg.minSpeed = 25.f;
    cfg.maxSpeed = 75.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 360.f;
    cfg.minLifetime = 0.7f;
    cfg.maxLifetime = 1.4f;
    cfg.emissionRate = 85.f;
    cfg.maxParticles = 240;
    cfg.shape = ParticleShape::Circle;
    cfg.emitterShape = EmitterShape::Ring;
    cfg.emitterRadius = 64.f;
    cfg.emitterRingThickness = 12.f;
    cfg.glow = true;
    cfg.glowIntensity = 1.0f;
    cfg.trail = true;
    cfg.trailLength = 0.25f;
    cfg.fadeOut = true;
}

void ParticleSystem::presetElectric(const std::string& name, const sf::Vector2f& pos) {
    auto& e = getEmitter(name);
    e.position = pos;
    auto& cfg = e.config;
    cfg.startColor = sf::Color(150, 240, 255, 255);
    cfg.endColor = sf::Color(70, 140, 255, 0);
    cfg.startSize = 3.f;
    cfg.endSize = 0.f;
    cfg.gravity = 0.f;
    cfg.minSpeed = 240.f;
    cfg.maxSpeed = 520.f;
    cfg.direction = {0.f, -1.f};
    cfg.spread = 360.f;
    cfg.turbulence = 450.f;
    cfg.minLifetime = 0.15f;
    cfg.maxLifetime = 0.4f;
    cfg.emissionRate = 110.f;
    cfg.maxParticles = 220;
    cfg.shape = ParticleShape::Line;
    cfg.glow = true;
    cfg.glowIntensity = 1.1f;
    cfg.trail = true;
    cfg.trailLength = 0.18f;
    cfg.fadeOut = true;
}

// =========================================================
// ACTIONS
// =========================================================
void ParticleSystem::burst(const std::string& name, int count) {
    auto& emitter = getEmitter(name);
    int scaled = (count > 0) ? std::max(1, static_cast<int>(std::lround(static_cast<float>(count) * m_resolutionScale))) : 0;
    for (int i = 0; i < scaled; i++) spawnParticle(emitter);
}
void ParticleSystem::stop(const std::string& name) { getEmitter(name).active = false; }
void ParticleSystem::stopAll() { for (auto& e : m_emitters) e.active = false; }
void ParticleSystem::clearParticles(const std::string& name) {
    auto& emitter = getEmitter(name);
    for (auto& p : emitter.particles) {
        unregisterParticleCollider(p);
        if (p.hasPhysicsBody && m_worldPhysics != nullptr) m_worldPhysics->destroyBody(p.physicsBodyTag);
    }
    emitter.particles.clear();
}
void ParticleSystem::setOnParticleUpdate(const std::string& name, std::function<void(BuiltInParticle&, float)> callback) { getEmitter(name).onParticleUpdate = callback; }
void ParticleSystem::setOnParticleDeath(const std::string& name, std::function<void(BuiltInParticle&)> callback) { getEmitter(name).onParticleDeath = callback; }
void ParticleSystem::setOnEmitterFinish(const std::string& name, std::function<void()> callback) { getEmitter(name).onEmitterFinish = callback; }

// =========================================================
// SÉRIALISATION JSON
// =========================================================
nlohmann::json ParticleSystem::colorToJson(const sf::Color& c) {
    return {{"r", c.r}, {"g", c.g}, {"b", c.b}, {"a", c.a}};
}

sf::Color ParticleSystem::jsonToColor(const nlohmann::json& j) {
    return sf::Color(
        static_cast<uint8_t>(std::clamp(j.value("r", 255), 0, 255)),
        static_cast<uint8_t>(std::clamp(j.value("g", 255), 0, 255)),
        static_cast<uint8_t>(std::clamp(j.value("b", 255), 0, 255)),
        static_cast<uint8_t>(std::clamp(j.value("a", 255), 0, 255))
    );
}

nlohmann::json ParticleSystem::configToJson(const ParticleConfig& cfg) {
    nlohmann::json j;
    j["startColor"] = colorToJson(cfg.startColor);
    j["endColor"] = colorToJson(cfg.endColor);
    j["minColor"] = colorToJson(cfg.minColor);
    j["maxColor"] = colorToJson(cfg.maxColor);
    j["colorRandom"] = cfg.colorRandom;

    j["startSize"] = cfg.startSize;
    j["endSize"] = cfg.endSize;
    j["minSize"] = cfg.minSize;
    j["maxSize"] = cfg.maxSize;
    j["sizeRandom"] = cfg.sizeRandom;

    j["minSpeed"] = cfg.minSpeed;
    j["maxSpeed"] = cfg.maxSpeed;
    j["direction"] = {{"x", cfg.direction.x}, {"y", cfg.direction.y}};
    j["spread"] = cfg.spread;
    j["gravity"] = cfg.gravity;
    j["drag"] = cfg.drag;
    j["turbulence"] = cfg.turbulence;
    j["radialDirection"] = cfg.radialDirection;

    j["minLifetime"] = cfg.minLifetime;
    j["maxLifetime"] = cfg.maxLifetime;

    j["emissionRate"] = cfg.emissionRate;
    j["maxParticles"] = cfg.maxParticles;
    j["burstCount"] = cfg.burstCount;
    j["burstDelay"] = cfg.burstDelay;

    j["rotate"] = cfg.rotate;
    j["minRotationSpeed"] = cfg.minRotationSpeed;
    j["maxRotationSpeed"] = cfg.maxRotationSpeed;

    j["shape"] = static_cast<int>(cfg.shape);
    j["fadeOut"] = cfg.fadeOut;
    j["glow"] = cfg.glow;
    j["glowIntensity"] = cfg.glowIntensity;
    j["alignToDirection"] = cfg.alignToDirection;

    j["useTexture"] = cfg.useTexture;
    j["animationSpeed"] = cfg.animationSpeed;

    j["trail"] = cfg.trail;
    j["trailLength"] = cfg.trailLength;

    j["emitterShape"] = static_cast<int>(cfg.emitterShape);
    j["emitterRadius"] = cfg.emitterRadius;
    j["emitterSize"] = {{"x", cfg.emitterSize.x}, {"y", cfg.emitterSize.y}};
    j["emitterRingThickness"] = cfg.emitterRingThickness;
    j["emitterConeAngle"] = cfg.emitterConeAngle;

    j["physics"] = {
        {"enabled", cfg.physics.enabled},
        {"useWorldPhysics", cfg.physics.useWorldPhysics},
        {"useCollisionSystem", cfg.physics.useCollisionSystem},
        {"isTrigger", cfg.physics.isTrigger},
        {"density", cfg.physics.density},
        {"friction", cfg.physics.friction},
        {"restitution", cfg.physics.restitution},
        {"bounceDamping", cfg.physics.bounceDamping},
        {"collisionTag", cfg.physics.collisionTag}
    };
    return j;
}

ParticleConfig ParticleSystem::jsonToConfig(const nlohmann::json& j) {
    ParticleConfig cfg;
    if (j.contains("startColor")) cfg.startColor = jsonToColor(j["startColor"]);
    if (j.contains("endColor")) cfg.endColor = jsonToColor(j["endColor"]);
    if (j.contains("minColor")) cfg.minColor = jsonToColor(j["minColor"]);
    if (j.contains("maxColor")) cfg.maxColor = jsonToColor(j["maxColor"]);
    cfg.colorRandom = j.value("colorRandom", false);

    cfg.startSize = j.value("startSize", 5.f);
    cfg.endSize = j.value("endSize", 0.f);
    cfg.minSize = j.value("minSize", 2.f);
    cfg.maxSize = j.value("maxSize", 8.f);
    cfg.sizeRandom = j.value("sizeRandom", false);

    cfg.minSpeed = j.value("minSpeed", 50.f);
    cfg.maxSpeed = j.value("maxSpeed", 150.f);
    if (j.contains("direction")) {
        cfg.direction.x = j["direction"].value("x", 0.f);
        cfg.direction.y = j["direction"].value("y", -1.f);
    }
    cfg.spread = j.value("spread", 45.f);
    cfg.gravity = j.value("gravity", 100.f);
    cfg.drag = j.value("drag", 0.98f);
    cfg.turbulence = j.value("turbulence", 0.f);
    cfg.radialDirection = j.value("radialDirection", false);

    cfg.minLifetime = j.value("minLifetime", 1.f);
    cfg.maxLifetime = j.value("maxLifetime", 2.f);

    cfg.emissionRate = j.value("emissionRate", 30.f);
    cfg.maxParticles = j.value("maxParticles", 200);
    cfg.burstCount = j.value("burstCount", 0);
    cfg.burstDelay = j.value("burstDelay", 0.f);

    cfg.rotate = j.value("rotate", false);
    cfg.minRotationSpeed = j.value("minRotationSpeed", -90.f);
    cfg.maxRotationSpeed = j.value("maxRotationSpeed", 90.f);

    cfg.shape = static_cast<ParticleShape>(j.value("shape", 0));
    cfg.fadeOut = j.value("fadeOut", true);
    cfg.glow = j.value("glow", false);
    cfg.glowIntensity = j.value("glowIntensity", 0.5f);
    cfg.alignToDirection = j.value("alignToDirection", false);

    cfg.useTexture = j.value("useTexture", false);
    cfg.animationSpeed = j.value("animationSpeed", 15.f);

    cfg.trail = j.value("trail", false);
    cfg.trailLength = j.value("trailLength", 0.5f);

    cfg.emitterShape = static_cast<EmitterShape>(j.value("emitterShape", 0));
    cfg.emitterRadius = j.value("emitterRadius", 50.f);
    if (j.contains("emitterSize")) {
        cfg.emitterSize.x = j["emitterSize"].value("x", 100.f);
        cfg.emitterSize.y = j["emitterSize"].value("y", 100.f);
    }
    cfg.emitterRingThickness = j.value("emitterRingThickness", 10.f);
    cfg.emitterConeAngle = j.value("emitterConeAngle", 90.f);

    if (j.contains("physics")) {
        auto& p = j["physics"];
        cfg.physics.enabled = p.value("enabled", false);
        cfg.physics.useWorldPhysics = p.value("useWorldPhysics", false);
        cfg.physics.useCollisionSystem = p.value("useCollisionSystem", false);
        cfg.physics.isTrigger = p.value("isTrigger", false);
        cfg.physics.density = p.value("density", 1.f);
        cfg.physics.friction = p.value("friction", 0.3f);
        cfg.physics.restitution = p.value("restitution", 0.f);
        cfg.physics.bounceDamping = p.value("bounceDamping", 0.5f);
        cfg.physics.collisionTag = p.value("collisionTag", "particle");
    }
    return cfg;
}

bool ParticleSystem::saveConfigJSON(const std::string& emitterName, const std::string& filePath) {
    if (!hasEmitter(emitterName)) {
        WIN_LOG_ERROR("Emitter not found: " + emitterName);
        return false;
    }
    try {
        nlohmann::json j = configToJson(getEmitter(emitterName).config);
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << j.dump(4);
        WIN_LOG_INFO("JSON config saved: " + emitterName + " -> " + filePath);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to save JSON config: " + std::string(e.what()));
        return false;
    }
}

bool ParticleSystem::loadConfigJSON(const std::string& emitterName, const std::string& filePath) {
    if (!hasEmitter(emitterName)) {
        WIN_LOG_ERROR("Emitter not found: " + emitterName);
        return false;
    }
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        getEmitter(emitterName).config = jsonToConfig(j);
        WIN_LOG_INFO("JSON config loaded: " + emitterName + " <- " + filePath);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to load JSON config: " + std::string(e.what()));
        return false;
    }
}

std::string ParticleSystem::exportConfigToJSON(const std::string& emitterName) {
    if (!hasEmitter(emitterName)) return "";
    return configToJson(getEmitter(emitterName).config).dump(4);
}

bool ParticleSystem::importConfigFromJSON(const std::string& emitterName, const std::string& jsonString) {
    if (!hasEmitter(emitterName)) {
        WIN_LOG_ERROR("Emitter not found: " + emitterName);
        return false;
    }
    try {
        nlohmann::json j = nlohmann::json::parse(jsonString);
        getEmitter(emitterName).config = jsonToConfig(j);
        WIN_LOG_INFO("JSON config imported from string: " + emitterName);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to import JSON config: " + std::string(e.what()));
        return false;
    }
}

// =========================================================
// IMPORT / EXPORT INI
// =========================================================
void ParticleSystem::saveToINI(const std::string& emitterName, const std::string& filePath) {
    if (!hasEmitter(emitterName)) {
        WIN_LOG_ERROR("Emitter not found: " + emitterName);
        return;
    }

    CSimpleIniA ini;
    ini.SetUnicode();
    const auto& cfg = getEmitter(emitterName).config;

    ini.SetLongValue("colors", "startColorR", cfg.startColor.r);
    ini.SetLongValue("colors", "startColorG", cfg.startColor.g);
    ini.SetLongValue("colors", "startColorB", cfg.startColor.b);
    ini.SetLongValue("colors", "startColorA", cfg.startColor.a);
    ini.SetLongValue("colors", "endColorR", cfg.endColor.r);
    ini.SetLongValue("colors", "endColorG", cfg.endColor.g);
    ini.SetLongValue("colors", "endColorB", cfg.endColor.b);
    ini.SetLongValue("colors", "endColorA", cfg.endColor.a);
    ini.SetLongValue("colors", "minColorR", cfg.minColor.r);
    ini.SetLongValue("colors", "minColorG", cfg.minColor.g);
    ini.SetLongValue("colors", "minColorB", cfg.minColor.b);
    ini.SetLongValue("colors", "minColorA", cfg.minColor.a);
    ini.SetLongValue("colors", "maxColorR", cfg.maxColor.r);
    ini.SetLongValue("colors", "maxColorG", cfg.maxColor.g);
    ini.SetLongValue("colors", "maxColorB", cfg.maxColor.b);
    ini.SetLongValue("colors", "maxColorA", cfg.maxColor.a);
    ini.SetBoolValue("colors", "colorRandom", cfg.colorRandom);

    ini.SetDoubleValue("size", "startSize", cfg.startSize);
    ini.SetDoubleValue("size", "endSize", cfg.endSize);
    ini.SetDoubleValue("size", "minSize", cfg.minSize);
    ini.SetDoubleValue("size", "maxSize", cfg.maxSize);
    ini.SetBoolValue("size", "sizeRandom", cfg.sizeRandom);

    ini.SetDoubleValue("movement", "minSpeed", cfg.minSpeed);
    ini.SetDoubleValue("movement", "maxSpeed", cfg.maxSpeed);
    ini.SetDoubleValue("movement", "directionX", cfg.direction.x);
    ini.SetDoubleValue("movement", "directionY", cfg.direction.y);
    ini.SetDoubleValue("movement", "spread", cfg.spread);
    ini.SetDoubleValue("movement", "gravity", cfg.gravity);
    ini.SetDoubleValue("movement", "drag", cfg.drag);
    ini.SetDoubleValue("movement", "turbulence", cfg.turbulence);
    ini.SetBoolValue("movement", "radialDirection", cfg.radialDirection);

    ini.SetDoubleValue("lifetime", "minLifetime", cfg.minLifetime);
    ini.SetDoubleValue("lifetime", "maxLifetime", cfg.maxLifetime);

    ini.SetDoubleValue("emission", "emissionRate", cfg.emissionRate);
    ini.SetLongValue("emission", "maxParticles", cfg.maxParticles);
    ini.SetLongValue("emission", "burstCount", cfg.burstCount);
    ini.SetDoubleValue("emission", "burstDelay", cfg.burstDelay);

    ini.SetBoolValue("rotation", "rotate", cfg.rotate);
    ini.SetDoubleValue("rotation", "minRotationSpeed", cfg.minRotationSpeed);
    ini.SetDoubleValue("rotation", "maxRotationSpeed", cfg.maxRotationSpeed);

    ini.SetLongValue("visual", "shape", static_cast<int>(cfg.shape));
    ini.SetBoolValue("visual", "fadeOut", cfg.fadeOut);
    ini.SetBoolValue("visual", "glow", cfg.glow);
    ini.SetDoubleValue("visual", "glowIntensity", cfg.glowIntensity);
    ini.SetBoolValue("visual", "alignToDirection", cfg.alignToDirection);
    ini.SetBoolValue("visual", "useTexture", cfg.useTexture);
    ini.SetDoubleValue("visual", "animationSpeed", cfg.animationSpeed);

    ini.SetBoolValue("trail", "enabled", cfg.trail);
    ini.SetDoubleValue("trail", "length", cfg.trailLength);

    ini.SetLongValue("emitterShape", "type", static_cast<int>(cfg.emitterShape));
    ini.SetDoubleValue("emitterShape", "radius", cfg.emitterRadius);
    ini.SetDoubleValue("emitterShape", "sizeX", cfg.emitterSize.x);
    ini.SetDoubleValue("emitterShape", "sizeY", cfg.emitterSize.y);
    ini.SetDoubleValue("emitterShape", "ringThickness", cfg.emitterRingThickness);
    ini.SetDoubleValue("emitterShape", "coneAngle", cfg.emitterConeAngle);

    ini.SetBoolValue("physics", "enabled", cfg.physics.enabled);
    ini.SetBoolValue("physics", "useWorldPhysics", cfg.physics.useWorldPhysics);
    ini.SetBoolValue("physics", "useCollisionSystem", cfg.physics.useCollisionSystem);
    ini.SetBoolValue("physics", "isTrigger", cfg.physics.isTrigger);
    ini.SetDoubleValue("physics", "density", cfg.physics.density);
    ini.SetDoubleValue("physics", "friction", cfg.physics.friction);
    ini.SetDoubleValue("physics", "restitution", cfg.physics.restitution);
    ini.SetDoubleValue("physics", "bounceDamping", cfg.physics.bounceDamping);
    ini.SetValue("physics", "collisionTag", cfg.physics.collisionTag.c_str());

    SI_Error rc = ini.SaveFile(filePath.c_str());
    if (rc < 0) WIN_LOG_ERROR("Failed to save INI: " + filePath);
    else WIN_LOG_INFO("INI saved: " + emitterName + " -> " + filePath);
}

void ParticleSystem::loadFromINI(const std::string& emitterName, const std::string& filePath) {
    if (!hasEmitter(emitterName)) {
        WIN_LOG_ERROR("Emitter not found: " + emitterName);
        return;
    }

    CSimpleIniA ini;
    ini.SetUnicode();
    SI_Error rc = ini.LoadFile(filePath.c_str());
    if (rc < 0) {
        WIN_LOG_ERROR("Failed to load INI: " + filePath);
        return;
    }

    auto& cfg = getEmitter(emitterName).config;
    cfg.startColor = sf::Color(
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "startColorR", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "startColorG", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "startColorB", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "startColorA", 255), 0L, 255L))
    );
    cfg.endColor = sf::Color(
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "endColorR", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "endColorG", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "endColorB", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "endColorA", 0), 0L, 255L))
    );
    cfg.minColor = sf::Color(
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "minColorR", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "minColorG", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "minColorB", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "minColorA", 255), 0L, 255L))
    );
    cfg.maxColor = sf::Color(
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "maxColorR", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "maxColorG", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "maxColorB", 255), 0L, 255L)),
        static_cast<uint8_t>(std::clamp(ini.GetLongValue("colors", "maxColorA", 255), 0L, 255L))
    );
    cfg.colorRandom = ini.GetBoolValue("colors", "colorRandom", false);

    cfg.startSize = static_cast<float>(ini.GetDoubleValue("size", "startSize", 5.0));
    cfg.endSize = static_cast<float>(ini.GetDoubleValue("size", "endSize", 0.0));
    cfg.minSize = static_cast<float>(ini.GetDoubleValue("size", "minSize", 2.0));
    cfg.maxSize = static_cast<float>(ini.GetDoubleValue("size", "maxSize", 8.0));
    cfg.sizeRandom = ini.GetBoolValue("size", "sizeRandom", false);

    cfg.minSpeed = static_cast<float>(ini.GetDoubleValue("movement", "minSpeed", 50.0));
    cfg.maxSpeed = static_cast<float>(ini.GetDoubleValue("movement", "maxSpeed", 150.0));
    cfg.direction.x = static_cast<float>(ini.GetDoubleValue("movement", "directionX", 0.0));
    cfg.direction.y = static_cast<float>(ini.GetDoubleValue("movement", "directionY", -1.0));
    cfg.spread = static_cast<float>(ini.GetDoubleValue("movement", "spread", 45.0));
    cfg.gravity = static_cast<float>(ini.GetDoubleValue("movement", "gravity", 100.0));
    cfg.drag = static_cast<float>(ini.GetDoubleValue("movement", "drag", 0.98));
    cfg.turbulence = static_cast<float>(ini.GetDoubleValue("movement", "turbulence", 0.0));
    cfg.radialDirection = ini.GetBoolValue("movement", "radialDirection", false);

    cfg.minLifetime = static_cast<float>(ini.GetDoubleValue("lifetime", "minLifetime", 1.0));
    cfg.maxLifetime = static_cast<float>(ini.GetDoubleValue("lifetime", "maxLifetime", 2.0));

    cfg.emissionRate = static_cast<float>(ini.GetDoubleValue("emission", "emissionRate", 30.0));
    cfg.maxParticles = ini.GetLongValue("emission", "maxParticles", 200);
    cfg.burstCount = ini.GetLongValue("emission", "burstCount", 0);
    cfg.burstDelay = static_cast<float>(ini.GetDoubleValue("emission", "burstDelay", 0.0));

    cfg.rotate = ini.GetBoolValue("rotation", "rotate", false);
    cfg.minRotationSpeed = static_cast<float>(ini.GetDoubleValue("rotation", "minRotationSpeed", -90.0));
    cfg.maxRotationSpeed = static_cast<float>(ini.GetDoubleValue("rotation", "maxRotationSpeed", 90.0));

    cfg.shape = static_cast<ParticleShape>(ini.GetLongValue("visual", "shape", 0));
    cfg.fadeOut = ini.GetBoolValue("visual", "fadeOut", true);
    cfg.glow = ini.GetBoolValue("visual", "glow", false);
    cfg.glowIntensity = static_cast<float>(ini.GetDoubleValue("visual", "glowIntensity", 0.5));
    cfg.alignToDirection = ini.GetBoolValue("visual", "alignToDirection", false);
    cfg.useTexture = ini.GetBoolValue("visual", "useTexture", false);
    cfg.animationSpeed = static_cast<float>(ini.GetDoubleValue("visual", "animationSpeed", 15.0));

    cfg.trail = ini.GetBoolValue("trail", "enabled", false);
    cfg.trailLength = static_cast<float>(ini.GetDoubleValue("trail", "length", 0.5));

    cfg.emitterShape = static_cast<EmitterShape>(ini.GetLongValue("emitterShape", "type", 0));
    cfg.emitterRadius = static_cast<float>(ini.GetDoubleValue("emitterShape", "radius", 50.0));
    cfg.emitterSize.x = static_cast<float>(ini.GetDoubleValue("emitterShape", "sizeX", 100.0));
    cfg.emitterSize.y = static_cast<float>(ini.GetDoubleValue("emitterShape", "sizeY", 100.0));
    cfg.emitterRingThickness = static_cast<float>(ini.GetDoubleValue("emitterShape", "ringThickness", 10.0));
    cfg.emitterConeAngle = static_cast<float>(ini.GetDoubleValue("emitterShape", "coneAngle", 90.0));

    cfg.physics.enabled = ini.GetBoolValue("physics", "enabled", false);
    cfg.physics.useWorldPhysics = ini.GetBoolValue("physics", "useWorldPhysics", false);
    cfg.physics.useCollisionSystem = ini.GetBoolValue("physics", "useCollisionSystem", false);
    cfg.physics.isTrigger = ini.GetBoolValue("physics", "isTrigger", false);
    cfg.physics.density = static_cast<float>(ini.GetDoubleValue("physics", "density", 1.0));
    cfg.physics.friction = static_cast<float>(ini.GetDoubleValue("physics", "friction", 0.3));
    cfg.physics.restitution = static_cast<float>(ini.GetDoubleValue("physics", "restitution", 0.0));
    cfg.physics.bounceDamping = static_cast<float>(ini.GetDoubleValue("physics", "bounceDamping", 0.5));

    const char* tag = ini.GetValue("physics", "collisionTag", "particle");
    if (tag) cfg.physics.collisionTag = tag;
    WIN_LOG_INFO("INI loaded: " + emitterName + " <- " + filePath);
}

bool ParticleSystem::saveConfigINI(const std::string& emitterName, const std::string& filePath) {
    if (!hasEmitter(emitterName)) {
        WIN_LOG_ERROR("Emitter not found: " + emitterName);
        return false;
    }
    saveToINI(emitterName, filePath);
    return true;
}

bool ParticleSystem::loadConfigINI(const std::string& emitterName, const std::string& filePath) {
    if (!hasEmitter(emitterName)) {
        WIN_LOG_ERROR("Emitter not found: " + emitterName);
        return false;
    }
    loadFromINI(emitterName, filePath);
    return true;
}

bool ParticleSystem::saveAllConfigsJSON(const std::string& directoryPath) {
    bool allSuccess = true;
    for (const auto& emitter : m_emitters) {
        std::string filePath = directoryPath + "/" + emitter.name + ".json";
        if (!saveConfigJSON(emitter.name, filePath)) allSuccess = false;
    }
    return allSuccess;
}

bool ParticleSystem::loadAllConfigsJSON(const std::string& directoryPath) {
    bool allSuccess = true;
    for (const auto& emitter : m_emitters) {
        std::string filePath = directoryPath + "/" + emitter.name + ".json";
        if (std::filesystem::exists(filePath)) {
            if (!loadConfigJSON(emitter.name, filePath)) allSuccess = false;
        }
    }
    return allSuccess;
}

std::vector<std::string> ParticleSystem::getEmitterNames() const {
    std::vector<std::string> names;
    for (const auto& e : m_emitters) names.push_back(e.name);
    return names;
}

// =========================================================
// UPDATE
// =========================================================
void ParticleSystem::update(float dt) {
    if (!std::isfinite(dt) || !std::isfinite(m_timeScale)) return;
    float scaledDt = dt * m_timeScale;
    if (!std::isfinite(scaledDt) || scaledDt <= 0.f) return;

    for (auto& emitter : m_emitters) {
        if (emitter.paused) continue;

        if (emitter.active) {
            float effRate = emitter.config.emissionRate * m_resolutionScale;
            if (std::isfinite(effRate) && effRate > 0.f) {
                emitter.emitTimer += scaledDt;
                float interval = 1.f / effRate;
                while (emitter.emitTimer >= interval) {
                    emitter.emitTimer -= interval;
                    spawnParticle(emitter);
                }
            }

            if (emitter.config.burstCount > 0 && !emitter.burstDone) {
                emitter.burstTimer += scaledDt;
                if (emitter.burstTimer >= emitter.config.burstDelay) {
                    int scaledBurst = std::max(1, static_cast<int>(std::lround(
                        static_cast<float>(emitter.config.burstCount) * m_resolutionScale)));
                    for (int i = 0; i < scaledBurst; i++) spawnParticle(emitter);
                    emitter.burstDone = true;
                }
            }
        }

        for (auto& p : emitter.particles) {
            if (!p.active) continue;

            updateParticle(p, scaledDt, emitter.config, emitter);
            if (emitter.onParticleUpdate) emitter.onParticleUpdate(p, scaledDt);

            if (p.lifetime <= 0.f) {
                p.active = false;
                unregisterParticleCollider(p);
                if (p.hasPhysicsBody && m_worldPhysics != nullptr) m_worldPhysics->destroyBody(p.physicsBodyTag);
                if (emitter.onParticleDeath) emitter.onParticleDeath(p);
            }
        }

        emitter.particles.erase(
            std::remove_if(emitter.particles.begin(), emitter.particles.end(),
                [](const BuiltInParticle& p) { return !p.active; }),
            emitter.particles.end());

        if (!emitter.loop && emitter.particles.empty() &&
            (emitter.config.burstCount <= 0 || emitter.burstDone)) {
            emitter.active = false;
            if (!emitter.finished) {
                emitter.finished = true;
                if (emitter.onEmitterFinish) emitter.onEmitterFinish();
            }
        }
    }
}

// =========================================================
// RENDER (BATCHED VERTEXARRAYS)
// =========================================================
void ParticleSystem::render(sf::RenderWindow& window) {
    m_batchTriangles.clear();
    m_batchGlowTriangles.clear();
    m_batchLines.clear();

    for (auto& emitter : m_emitters) {
        if (!emitter.active && emitter.particles.empty()) continue;

        for (const auto& p : emitter.particles) {
            if (emitter.config.shape == ParticleShape::Sprite) {
                renderSpriteParticle(window, p, emitter.config);
            } else {
                appendParticleToBatch(p, emitter.config);
            }
        }
    }

    if (m_batchGlowTriangles.getVertexCount() > 0) {
        window.draw(m_batchGlowTriangles, sf::BlendAdd);
    }
    if (m_batchLines.getVertexCount() > 0) {
        window.draw(m_batchLines);
    }
    if (m_batchTriangles.getVertexCount() > 0) {
        window.draw(m_batchTriangles);
    }
}

// =========================================================
// STATS
// =========================================================
size_t ParticleSystem::getEmitterCount() const { return m_emitters.size(); }
size_t ParticleSystem::getParticleCount() const {
    size_t count = 0;
    for (const auto& e : m_emitters) count += e.particles.size();
    return count;
}
size_t ParticleSystem::getParticleCount(const std::string& name) const {
    for (const auto& e : m_emitters) if (e.name == name) return e.particles.size();
    return 0;
}
void ParticleSystem::printStats() const {
    WIN_LOG_INFO("=== Particle System Stats ===");
    WIN_LOG_INFO("Emitters: " + std::to_string(getEmitterCount()));
    WIN_LOG_INFO("Total Particles: " + std::to_string(getParticleCount()));
    for (const auto& e : m_emitters) {
        std::string msg = "  - " + e.name + ": " + std::to_string(e.particles.size()) + " particles";
        WIN_LOG_INFO(msg);
    }
}

} // namespace Effects
} // namespace win