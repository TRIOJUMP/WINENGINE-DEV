// win/Physics/WorldPhysics.cpp
#include "win/Physics/WorldPhysics.hpp"
#include <cstring>
#include <iostream>
#include <cmath>
#include <algorithm>
#include <cstddef>

namespace win {
namespace Physics {

namespace {
constexpr float kDegToRad = 3.14159265358979323846f / 180.f;
constexpr float kRadToDeg = 180.f / 3.14159265358979323846f;
} // namespace

// =========================================================
// CONVERSIONS
// =========================================================
b2Vec2 WorldPhysics::toBox2D(const sf::Vector2f& v) const {
    float s = m_scale > 0.f ? m_scale : 32.f;
    return {v.x / s, v.y / s};
}

sf::Vector2f WorldPhysics::toSFML(const b2Vec2& v) const {
    return {v.x * m_scale, v.y * m_scale};
}

float WorldPhysics::toBox2D(float pixels) const {
    float s = m_scale > 0.f ? m_scale : 32.f;
    return pixels / s;
}

float WorldPhysics::toSFML(float meters) const {
    return meters * m_scale;
}

uint64_t WorldPhysics::getBodyIdKey(const b2BodyId& id) const {
    uint64_t key = 0;
    std::memcpy(&key, &id, std::min(sizeof(key), sizeof(b2BodyId)));
    return key;
}

uint64_t WorldPhysics::getShapeIdKey(const b2ShapeId& id) const {
    uint64_t key = 0;
    std::memcpy(&key, &id, std::min(sizeof(key), sizeof(b2ShapeId)));
    return key;
}

// =========================================================
// CONSTRUCTEUR / DESTRUCTEUR
// =========================================================
WorldPhysics::WorldPhysics() {
    m_initialized = false;
}

WorldPhysics::~WorldPhysics() {
    if (m_initialized) {
        b2DestroyWorld(m_worldId);
        m_worldId = b2_nullWorldId;
        m_initialized = false;
    }
}

// =========================================================
// INITIALISATION
// =========================================================
void WorldPhysics::init(float gravityX, float gravityY) {
    if (m_initialized) {
        b2DestroyWorld(m_worldId);
        m_bodies.clear();
        m_shapes.clear();
        m_shapeMetadata.clear();
        m_reverseLookup.clear();
    }
    m_shapeOwners.clear();
    m_contactEventsThisStep.clear();

    b2WorldDef worldDef = b2DefaultWorldDef();
    worldDef.gravity = {gravityX, gravityY};
    m_worldId = b2CreateWorld(&worldDef);
    m_initialized = true;
}

void WorldPhysics::setGravity(float x, float y) {
    if (m_initialized) {
        b2World_SetGravity(m_worldId, {x, y});
    }
}

void WorldPhysics::setScale(float pixelsPerMeter) {
    if (pixelsPerMeter > 0.f) {
        m_scale = pixelsPerMeter;
    }
}

void WorldPhysics::setContactListener(std::function<void(const Box2DContact&)> callback) {
    m_onCollision = callback;
}

b2ShapeDef WorldPhysics::createShapeDef(const ShapeConfig& config) const {
    b2ShapeDef shapeDef = b2DefaultShapeDef();
    shapeDef.density = config.density;
    shapeDef.material.friction = config.friction;
    shapeDef.material.restitution = config.restitution;
    shapeDef.isSensor = config.isSensor;
    shapeDef.filter.categoryBits = config.categoryBits;
    shapeDef.filter.maskBits = config.maskBits;
    shapeDef.filter.groupIndex = config.groupIndex;
    // Sans ces deux options, selon la version de Box2D, les callbacks de contact et de trigger
    // ne se déclenchent jamais (les évènements sont opt-in par forme).
    shapeDef.enableContactEvents = true;
    shapeDef.enableSensorEvents = true;
    return shapeDef;
}

void WorldPhysics::trackShape(const std::string& bodyTag, b2ShapeId shapeId,
                              const ShapeConfig& config) {
    m_shapes[bodyTag].push_back(shapeId);
    auto metadata = std::make_unique<ShapeMetadata>();
    metadata->name = config.colliderName;
    metadata->semantic = config.semantic;
    b2Shape_SetUserData(shapeId, metadata.get());
    m_shapeMetadata[bodyTag].push_back(std::move(metadata));
    ShapeOwner owner;
    owner.id = shapeId;
    owner.bodyTag = bodyTag;
    owner.colliderName = config.colliderName;
    owner.semantic = config.semantic;
    m_shapeOwners[getShapeIdKey(shapeId)] = std::move(owner);
}

// =========================================================
// CRÉATION DE CORPS
// =========================================================
b2BodyId WorldPhysics::createBody(const std::string& tag, const BodyConfig& config) {
    if (!m_initialized) return b2_nullBodyId;
    auto existing = m_bodies.find(tag);
    if (existing != m_bodies.end()) return existing->second;

    b2BodyDef bodyDef = b2DefaultBodyDef();

    switch (config.type) {
        case Box2DBodyType::Static:    bodyDef.type = b2_staticBody; break;
        case Box2DBodyType::Dynamic:   bodyDef.type = b2_dynamicBody; break;
        case Box2DBodyType::Kinematic: bodyDef.type = b2_kinematicBody; break;
    }

    bodyDef.position = toBox2D(config.position);
    bodyDef.rotation = b2MakeRot(config.angle * kDegToRad);
    bodyDef.linearDamping = config.linearDamping;
    bodyDef.angularDamping = config.angularDamping;
    bodyDef.fixedRotation = config.fixedRotation;
    bodyDef.isBullet = config.isBullet;
    bodyDef.isEnabled = config.isEnabled;
    bodyDef.gravityScale = config.gravityScale;

    b2BodyId bodyId = b2CreateBody(m_worldId, &bodyDef);
    m_bodies[tag] = bodyId;
    m_reverseLookup[getBodyIdKey(bodyId)] = tag;

    return bodyId;
}

void WorldPhysics::destroyBody(const std::string& tag) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end()) {
        uint64_t key = getBodyIdKey(it->second);
        m_reverseLookup.erase(key);
        if (b2Body_IsValid(it->second)) {
            b2DestroyBody(it->second);
        }
        m_bodies.erase(it);
        m_shapes.erase(tag);
        m_shapeMetadata.erase(tag);
    }
}

// =========================================================
// AJOUT DE FORMES
// =========================================================
b2ShapeId WorldPhysics::addBox(const std::string& bodyTag, const ShapeConfig& config) {
    if (!m_initialized) return b2_nullShapeId;
    auto it = m_bodies.find(bodyTag);
    if (it == m_bodies.end() || !b2Body_IsValid(it->second)) return b2_nullShapeId;
    if (config.size.x <= 0.f || config.size.y <= 0.f) return b2_nullShapeId;

    b2ShapeDef shapeDef = createShapeDef(config);
    float hx = toBox2D(config.size.x / 2.f);
    float hy = toBox2D(config.size.y / 2.f);

    b2Polygon box;
    if (config.offset.x != 0.f || config.offset.y != 0.f || config.angle != 0.f) {
        box = b2MakeOffsetBox(hx, hy, toBox2D(config.offset), b2MakeRot(config.angle * kDegToRad));
    } else {
        box = b2MakeBox(hx, hy);
    }

    b2ShapeId shapeId = b2CreatePolygonShape(it->second, &shapeDef, &box);
    if (b2Shape_IsValid(shapeId)) trackShape(bodyTag, shapeId, config);

    return shapeId;
}

b2ShapeId WorldPhysics::addCircle(const std::string& bodyTag, const ShapeConfig& config) {
    if (!m_initialized) return b2_nullShapeId;
    auto it = m_bodies.find(bodyTag);
    if (it == m_bodies.end() || !b2Body_IsValid(it->second)) return b2_nullShapeId;
    if (config.radius <= 0.f) return b2_nullShapeId;

    b2ShapeDef shapeDef = createShapeDef(config);
    b2Circle circle;
    circle.center = toBox2D(config.offset);
    circle.radius = toBox2D(config.radius);

    b2ShapeId shapeId = b2CreateCircleShape(it->second, &shapeDef, &circle);
    if (b2Shape_IsValid(shapeId)) trackShape(bodyTag, shapeId, config);

    return shapeId;
}

b2ShapeId WorldPhysics::addPolygon(const std::string& bodyTag, const ShapeConfig& config) {
    if (!m_initialized) return b2_nullShapeId;
    auto it = m_bodies.find(bodyTag);
    if (it == m_bodies.end() || !b2Body_IsValid(it->second)) return b2_nullShapeId;
    if (config.vertices.size() < 3) return b2_nullShapeId;

    b2ShapeDef shapeDef = createShapeDef(config);

    std::vector<b2Vec2> b2Verts;
    b2Verts.reserve(config.vertices.size());
    for (const auto& v : config.vertices) {
        b2Verts.push_back(toBox2D(v + config.offset));
    }

    b2Hull hull = b2ComputeHull(b2Verts.data(), static_cast<int>(b2Verts.size()));
    if (hull.count == 0) return b2_nullShapeId;

    b2Polygon polygon = b2MakePolygon(&hull, 0.f);
    b2ShapeId shapeId = b2CreatePolygonShape(it->second, &shapeDef, &polygon);
    if (b2Shape_IsValid(shapeId)) trackShape(bodyTag, shapeId, config);

    return shapeId;
}

b2ShapeId WorldPhysics::addCapsule(const std::string& bodyTag, const ShapeConfig& config) {
    if (!m_initialized) return b2_nullShapeId;
    auto it = m_bodies.find(bodyTag);
    if (it == m_bodies.end() || !b2Body_IsValid(it->second)) return b2_nullShapeId;
    if (config.capsuleRadius <= 0.f) return b2_nullShapeId;

    b2ShapeDef shapeDef = createShapeDef(config);

    float halfSeg = std::max(0.f, config.capsuleHeight / 2.f - config.capsuleRadius);
    const float angle = config.angle * kDegToRad;
    const float xOffset = std::sin(angle) * halfSeg;
    const float yOffset = std::cos(angle) * halfSeg;
    b2Capsule capsule;
    capsule.center1 = toBox2D({config.offset.x + xOffset, config.offset.y - yOffset});
    capsule.center2 = toBox2D({config.offset.x - xOffset, config.offset.y + yOffset});
    capsule.radius = toBox2D(config.capsuleRadius);

    b2ShapeId shapeId = b2CreateCapsuleShape(it->second, &shapeDef, &capsule);
    if (b2Shape_IsValid(shapeId)) trackShape(bodyTag, shapeId, config);

    return shapeId;
}

// Avant : ShapeConfig/Box2DShapeType proposaient un type Edge sans aucune fonction pour le créer.
b2ShapeId WorldPhysics::addEdge(const std::string& bodyTag, const ShapeConfig& config) {
    if (!m_initialized) return b2_nullShapeId;
    auto it = m_bodies.find(bodyTag);
    if (it == m_bodies.end() || !b2Body_IsValid(it->second)) return b2_nullShapeId;

    sf::Vector2f d = config.end - config.start;
    if (d.x * d.x + d.y * d.y < 1e-6f) return b2_nullShapeId;   // segment dégénéré

    b2ShapeDef shapeDef = createShapeDef(config);
    b2Segment segment;
    segment.point1 = toBox2D(config.start + config.offset);
    segment.point2 = toBox2D(config.end + config.offset);

    b2ShapeId shapeId = b2CreateSegmentShape(it->second, &shapeDef, &segment);
    if (b2Shape_IsValid(shapeId)) trackShape(bodyTag, shapeId, config);
    return shapeId;
}

bool WorldPhysics::replaceShapes(const std::string& bodyTag,
                                const std::vector<ShapeConfig>& configs) {
    if (!m_initialized) return false;
    const auto body = m_bodies.find(bodyTag);
    if (body == m_bodies.end() || !b2Body_IsValid(body->second)) return false;

    auto& shapes = m_shapes[bodyTag];
    auto& metadata = m_shapeMetadata[bodyTag];
    const std::size_t oldCount = shapes.size();
    const std::size_t oldMetadataCount = metadata.size();
    const sf::Vector2f linearVelocity = getLinearVelocity(bodyTag);
    const float angularVelocity = getAngularVelocity(bodyTag);
    const auto restoreVelocity = [this, &bodyTag, linearVelocity, angularVelocity]() {
        setLinearVelocity(bodyTag, linearVelocity);
        setAngularVelocity(bodyTag, angularVelocity);
    };

    for (const auto& config : configs) {
        b2ShapeId shapeId = b2_nullShapeId;
        switch (config.type) {
        case Box2DShapeType::Box:
            shapeId = addBox(bodyTag, config);
            break;
        case Box2DShapeType::Circle:
            shapeId = addCircle(bodyTag, config);
            break;
        case Box2DShapeType::Polygon:
            shapeId = addPolygon(bodyTag, config);
            break;
        case Box2DShapeType::Edge:
            shapeId = addEdge(bodyTag, config);
            break;
        case Box2DShapeType::Capsule:
            shapeId = addCapsule(bodyTag, config);
            break;
        case Box2DShapeType::Chain:
            break;
        }

        if (!b2Shape_IsValid(shapeId)) {
            for (std::size_t index = oldCount; index < shapes.size(); ++index) {
                b2DestroyShape(shapes[index], false);
            }
            shapes.resize(oldCount);
            metadata.resize(oldMetadataCount);
            b2Body_ApplyMassFromShapes(body->second);
            restoreVelocity();
            return false;
        }
    }

    for (std::size_t index = 0; index < oldCount; ++index) {
        b2DestroyShape(shapes[index], false);
    }
    shapes.erase(shapes.begin(), shapes.begin() + static_cast<std::ptrdiff_t>(oldCount));
    metadata.erase(metadata.begin(), metadata.begin() +
                                      static_cast<std::ptrdiff_t>(oldMetadataCount));
    b2Body_ApplyMassFromShapes(body->second);
    restoreVelocity();
    return true;
}

// =========================================================
// CRÉATION DIRECTE
// =========================================================
b2BodyId WorldPhysics::createBox(const std::string& tag, float x, float y,
                                  float width, float height,
                                  Box2DBodyType type,
                                  float density, float friction,
                                  float restitution) {
    if (!m_initialized) return b2_nullBodyId;
    if (exists(tag)) return m_bodies[tag];

    BodyConfig bodyConfig;
    bodyConfig.type = type;
    bodyConfig.position = {x, y};

    ShapeConfig shapeConfig;
    shapeConfig.type = Box2DShapeType::Box;
    shapeConfig.size = {width, height};
    shapeConfig.density = density;
    shapeConfig.friction = friction;
    shapeConfig.restitution = restitution;

    b2BodyId bodyId = createBody(tag, bodyConfig);
    addBox(tag, shapeConfig);

    return bodyId;
}

b2BodyId WorldPhysics::createCircle(const std::string& tag, float x, float y,
                                     float radius,
                                     Box2DBodyType type,
                                     float density, float friction,
                                     float restitution) {
    if (!m_initialized) return b2_nullBodyId;
    if (exists(tag)) return m_bodies[tag];

    BodyConfig bodyConfig;
    bodyConfig.type = type;
    bodyConfig.position = {x, y};

    ShapeConfig shapeConfig;
    shapeConfig.type = Box2DShapeType::Circle;
    shapeConfig.radius = radius;
    shapeConfig.density = density;
    shapeConfig.friction = friction;
    shapeConfig.restitution = restitution;

    b2BodyId bodyId = createBody(tag, bodyConfig);
    addCircle(tag, shapeConfig);

    return bodyId;
}

b2BodyId WorldPhysics::createCapsule(const std::string& tag, float x, float y,
                                      float radius, float height,
                                      Box2DBodyType type,
                                      float density, float friction,
                                      float restitution) {
    if (!m_initialized) return b2_nullBodyId;
    if (exists(tag)) return m_bodies[tag];

    BodyConfig bodyConfig;
    bodyConfig.type = type;
    bodyConfig.position = {x, y};

    ShapeConfig shapeConfig;
    shapeConfig.type = Box2DShapeType::Capsule;
    shapeConfig.capsuleRadius = radius;
    shapeConfig.capsuleHeight = height;
    shapeConfig.density = density;
    shapeConfig.friction = friction;
    shapeConfig.restitution = restitution;

    b2BodyId bodyId = createBody(tag, bodyConfig);
    addCapsule(tag, shapeConfig);

    return bodyId;
}

// =========================================================
// ACCÈS AUX CORPS
// =========================================================
b2BodyId WorldPhysics::getBody(const std::string& tag) {
    auto it = m_bodies.find(tag);
    return it != m_bodies.end() ? it->second : b2_nullBodyId;
}

bool WorldPhysics::exists(const std::string& tag) const {
    return m_bodies.find(tag) != m_bodies.end();
}

std::vector<std::string> WorldPhysics::getAllBodyTags() const {
    std::vector<std::string> tags;
    tags.reserve(m_bodies.size());
    for (const auto& pair : m_bodies) {
        tags.push_back(pair.first);
    }
    return tags;
}

size_t WorldPhysics::getShapeCount(const std::string& bodyTag) const {
    const auto it = m_shapes.find(bodyTag);
    return it == m_shapes.end() ? 0 : it->second.size();
}

// =========================================================
// POSITION ET ROTATION
// =========================================================
void WorldPhysics::setPosition(const std::string& tag, float x, float y) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_SetTransform(it->second, toBox2D({x, y}), b2Body_GetRotation(it->second));
    }
}

void WorldPhysics::setPosition(const std::string& tag, const sf::Vector2f& pos) {
    setPosition(tag, pos.x, pos.y);
}

sf::Vector2f WorldPhysics::getPosition(const std::string& tag) const {
    if (!m_initialized) return {0.f, 0.f};
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Vec2 pos = b2Body_GetPosition(it->second);
        return toSFML(pos);
    }
    return {0.f, 0.f};
}

void WorldPhysics::setRotation(const std::string& tag, float angleDegrees) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        float angleRad = angleDegrees * kDegToRad;
        b2Vec2 currentPos = b2Body_GetPosition(it->second);
        b2Body_SetTransform(it->second, currentPos, b2MakeRot(angleRad));
    }
}

float WorldPhysics::getRotation(const std::string& tag) const {
    if (!m_initialized) return 0.f;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Rot rot = b2Body_GetRotation(it->second);
        return b2Rot_GetAngle(rot) * kRadToDeg;
    }
    return 0.f;
}

void WorldPhysics::setTransform(const std::string& tag, float x, float y, float angleDegrees) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        float angleRad = angleDegrees * kDegToRad;
        b2Body_SetTransform(it->second, toBox2D({x, y}), b2MakeRot(angleRad));
    }
}

// =========================================================
// VITESSE
// =========================================================
void WorldPhysics::setLinearVelocity(const std::string& tag, float x, float y) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_SetLinearVelocity(it->second, toBox2D({x, y}));
    }
}

void WorldPhysics::setLinearVelocity(const std::string& tag, const sf::Vector2f& vel) {
    setLinearVelocity(tag, vel.x, vel.y);
}

sf::Vector2f WorldPhysics::getLinearVelocity(const std::string& tag) const {
    if (!m_initialized) return {0.f, 0.f};
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Vec2 vel = b2Body_GetLinearVelocity(it->second);
        return toSFML(vel);
    }
    return {0.f, 0.f};
}

void WorldPhysics::setAngularVelocity(const std::string& tag, float omega) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_SetAngularVelocity(it->second, omega);
    }
}

float WorldPhysics::getAngularVelocity(const std::string& tag) const {
    if (!m_initialized) return 0.f;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        return b2Body_GetAngularVelocity(it->second);
    }
    return 0.f;
}

// =========================================================
// FORCES ET IMPULSIONS
// =========================================================
void WorldPhysics::applyForce(const std::string& tag, float fx, float fy) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_ApplyForceToCenter(it->second, toBox2D({fx, fy}), true);
    }
}

void WorldPhysics::applyForce(const std::string& tag, const sf::Vector2f& force) {
    applyForce(tag, force.x, force.y);
}

void WorldPhysics::applyForceToPoint(const std::string& tag, const sf::Vector2f& force, const sf::Vector2f& point) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_ApplyForce(it->second, toBox2D(force), toBox2D(point), true);
    }
}

void WorldPhysics::applyImpulse(const std::string& tag, float ix, float iy) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_ApplyLinearImpulseToCenter(it->second, toBox2D({ix, iy}), true);
    }
}

void WorldPhysics::applyImpulse(const std::string& tag, const sf::Vector2f& impulse) {
    applyImpulse(tag, impulse.x, impulse.y);
}

void WorldPhysics::applyImpulseToPoint(const std::string& tag, const sf::Vector2f& impulse, const sf::Vector2f& point) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_ApplyLinearImpulse(it->second, toBox2D(impulse), toBox2D(point), true);
    }
}

void WorldPhysics::applyTorque(const std::string& tag, float torque) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_ApplyTorque(it->second, torque, true);
    }
}

// =========================================================
// PROPRIÉTÉS PHYSIQUES
// =========================================================
void WorldPhysics::setLinearDamping(const std::string& tag, float damping) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_SetLinearDamping(it->second, damping);
    }
}

void WorldPhysics::setAngularDamping(const std::string& tag, float damping) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_SetAngularDamping(it->second, damping);
    }
}

void WorldPhysics::setGravityScale(const std::string& tag, float scale) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_SetGravityScale(it->second, scale);
    }
}

void WorldPhysics::setFixedRotation(const std::string& tag, bool fixed) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_SetFixedRotation(it->second, fixed);
    }
}

void WorldPhysics::setBullet(const std::string& tag, bool bullet) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        b2Body_SetBullet(it->second, bullet);
    }
}

void WorldPhysics::setEnabled(const std::string& tag, bool enabled) {
    if (!m_initialized) return;
    auto it = m_bodies.find(tag);
    if (it != m_bodies.end() && b2Body_IsValid(it->second)) {
        if (enabled)
            b2Body_Enable(it->second);
        else
            b2Body_Disable(it->second);
    }
}

// =========================================================
// FILTRES DE COLLISION
// =========================================================
void WorldPhysics::setCollisionFilter(const std::string& bodyTag, uint16_t categoryBits, uint16_t maskBits, int16_t groupIndex) {
    if (!m_initialized) return;
    auto it = m_shapes.find(bodyTag);
    if (it == m_shapes.end()) return;

    b2Filter filter = b2DefaultFilter();
    filter.categoryBits = categoryBits;
    filter.maskBits = maskBits;
    filter.groupIndex = groupIndex;

    for (b2ShapeId shapeId : it->second) {
        if (b2Shape_IsValid(shapeId)) {
            b2Shape_SetFilter(shapeId, filter);
        }
    }
}

// =========================================================
// UPDATE AVEC GESTION DES COLLISIONS
// =========================================================
bool WorldPhysics::claimStepOwnership(const void* owner) {
    if (!owner) return false;
    std::lock_guard<std::mutex> lock(m_stepMutex);
    if (m_stepOwner && m_stepOwner != owner) return false;
    m_stepOwner = owner;
    return true;
}

void WorldPhysics::releaseStepOwnership(const void* owner) {
    std::lock_guard<std::mutex> lock(m_stepMutex);
    if (m_stepOwner == owner) m_stepOwner = nullptr;
}

bool WorldPhysics::stepOwned(float dt, int subStepCount, const void* owner) {
    return stepInternal(dt, subStepCount, owner);
}

void WorldPhysics::step(float dt, int subStepCount) {
    stepInternal(dt, subStepCount, nullptr);
}

bool WorldPhysics::stepInternal(float dt, int subStepCount, const void* owner) {
    std::unique_lock<std::mutex> stepLock(m_stepMutex, std::try_to_lock);
    if (!stepLock.owns_lock()) {
        std::cerr << "WorldPhysics::step ignored: another step is in progress\n";
        return false;
    }
    if (m_stepOwner && m_stepOwner != owner) {
        std::cerr << "WorldPhysics::step ignored: step ownership belongs to another caller\n";
        return false;
    }
    if (!std::isfinite(dt) || dt < 0.f || subStepCount <= 0) {
        std::cerr << "WorldPhysics::step ignored: invalid timestep or substep count\n";
        return false;
    }
    if (!m_initialized) return false;
    if (dt == 0.f) {
        m_contactEventsThisStep.clear();
        return true;
    }

    b2World_Step(m_worldId, dt, subStepCount);
    m_contactEventsThisStep.clear();

    b2ContactEvents contactEvents = b2World_GetContactEvents(m_worldId);
    std::vector<b2ContactBeginTouchEvent> contactBegins;
    std::vector<b2ContactEndTouchEvent> contactEnds;
    if (contactEvents.beginCount > 0) {
        contactBegins.assign(contactEvents.beginEvents,
                             contactEvents.beginEvents + contactEvents.beginCount);
    }
    if (contactEvents.endCount > 0) {
        contactEnds.assign(contactEvents.endEvents,
                           contactEvents.endEvents + contactEvents.endCount);
    }

    b2SensorEvents sensorEvents = b2World_GetSensorEvents(m_worldId);
    std::vector<b2SensorBeginTouchEvent> sensorBegins;
    std::vector<b2SensorEndTouchEvent> sensorEnds;
    if (sensorEvents.beginCount > 0) {
        sensorBegins.assign(sensorEvents.beginEvents,
                            sensorEvents.beginEvents + sensorEvents.beginCount);
    }
    if (sensorEvents.endCount > 0) {
        sensorEnds.assign(sensorEvents.endEvents,
                          sensorEvents.endEvents + sensorEvents.endCount);
    }

    const auto makeContact = [this](b2ShapeId shapeA, b2ShapeId shapeB,
                                    bool sensor, const b2Manifold* manifold) {
        Box2DContact contact;
        const auto a = m_shapeOwners.find(getShapeIdKey(shapeA));
        const auto b = m_shapeOwners.find(getShapeIdKey(shapeB));
        if (a == m_shapeOwners.end() || b == m_shapeOwners.end()) return contact;
        contact.tagA = a->second.bodyTag;
        contact.tagB = b->second.bodyTag;
        contact.colliderNameA = a->second.colliderName;
        contact.semanticA = a->second.semantic;
        contact.colliderNameB = b->second.colliderName;
        contact.semanticB = b->second.semantic;
        contact.isSensor = sensor;
        if (manifold) {
            contact.normal = {manifold->normal.x, manifold->normal.y};
            contact.point = manifold->pointCount > 0
                                ? toSFML(manifold->points[0].point)
                                : sf::Vector2f{0.f, 0.f};
        }
        return contact;
    };
    const auto appendEvent = [this](const Box2DContact& contact, bool began) {
        if (!contact.tagA.empty() && !contact.tagB.empty()) {
            m_contactEventsThisStep.push_back({contact, began});
        }
    };

    for (const auto& event : contactBegins) {
        Box2DContact contact = makeContact(event.shapeIdA, event.shapeIdB, false,
                                           &event.manifold);
        appendEvent(contact, true);
        if (m_onCollision && !contact.tagA.empty() && !contact.tagB.empty()) {
            m_onCollision(contact);
        }
    }
    for (const auto& event : contactEnds) {
        appendEvent(makeContact(event.shapeIdA, event.shapeIdB, false, nullptr), false);
    }
    for (const auto& event : sensorBegins) {
        Box2DContact contact = makeContact(event.sensorShapeId, event.visitorShapeId,
                                           true, nullptr);
        appendEvent(contact, true);
        if (contact.tagA.empty() || contact.tagB.empty()) continue;
        if (m_onTrigger) m_onTrigger(contact.tagA, contact.tagB);
        if (m_onTriggerContact) m_onTriggerContact(contact);
    }
    for (const auto& event : sensorEnds) {
        appendEvent(makeContact(event.sensorShapeId, event.visitorShapeId, true, nullptr),
                    false);
    }

    for (auto it = m_shapeOwners.begin(); it != m_shapeOwners.end();) {
        if (!b2Shape_IsValid(it->second.id)) it = m_shapeOwners.erase(it);
        else ++it;
    }
    return true;
}

// =========================================================
// DEBUG
// =========================================================
void WorldPhysics::renderDebug(sf::RenderWindow& window) {
    if (!m_debugEnabled || !m_initialized) return;

    for (const auto& pair : m_bodies) {
        if (!b2Body_IsValid(pair.second)) continue;
        const std::string& tag = pair.first;
        sf::Vector2f pos = getPosition(tag);
        float rot = getRotation(tag);

        sf::CircleShape debugCircle(3.f);
        debugCircle.setOrigin({3.f, 3.f});
        debugCircle.setPosition(pos);
        debugCircle.setFillColor(m_debugColor);
        window.draw(debugCircle);

        sf::Vertex line[] = {
            sf::Vertex{pos, m_debugColor},
            sf::Vertex{pos + sf::Vector2f(std::cos(rot * kDegToRad) * 15.f,
                                          std::sin(rot * kDegToRad) * 15.f), m_debugColor}
        };
        window.draw(line, 2, sf::PrimitiveType::Lines);
    }
}

void WorldPhysics::printStats() const {
    std::cout << "\n=== WORLD PHYSICS STATS ===" << std::endl;
    std::cout << "Initialized: " << (m_initialized ? "Yes" : "No") << std::endl;
    std::cout << "Bodies: " << m_bodies.size() << std::endl;
    std::cout << "Scale: " << m_scale << " px/m" << std::endl;
    if (m_initialized) {
        b2Vec2 gravity = b2World_GetGravity(m_worldId);
        std::cout << "Gravity: (" << gravity.x << ", " << gravity.y << ")" << std::endl;
    }
    std::cout << "===========================" << std::endl;
}

} // namespace Physics
} // namespace win