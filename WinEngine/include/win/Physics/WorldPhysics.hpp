// win/Physics/WorldPhysics.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include <box2d/box2d.h>
#include <string>
#include <unordered_map>
#include <functional>
#include <memory>
#include <vector>
#include <mutex>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <utility>

namespace win {
class EntityManager;
}

namespace win {
namespace Physics {

// Types de corps Box2D
enum class Box2DBodyType {
    Static,
    Dynamic,
    Kinematic
};

// Types de formes Box2D
enum class Box2DShapeType {
    Box,
    Circle,
    Polygon,
    Chain,
    Edge,
    Capsule
};

// Configuration d'un corps
struct BodyConfig {
    Box2DBodyType type = Box2DBodyType::Static;
    sf::Vector2f position = {0.f, 0.f};
    float angle = 0.f;
    float linearDamping = 0.f;
    float angularDamping = 0.f;
    bool fixedRotation = false;
    bool isBullet = false;
    bool isEnabled = true;
    float gravityScale = 1.f;
};

// Configuration d'une forme
struct ShapeConfig {
    Box2DShapeType type = Box2DShapeType::Box;

    // Box
    sf::Vector2f size = {1.f, 1.f};

    // Circle
    float radius = 0.5f;

    // Polygon
    std::vector<sf::Vector2f> vertices;

    // Chain
    std::vector<sf::Vector2f> chainVertices;
    bool isLoop = false;

    // Edge
    sf::Vector2f start = {-0.5f, 0.f};
    sf::Vector2f end = {0.5f, 0.f};

    // Capsule
    float capsuleRadius = 0.5f;
    float capsuleHeight = 1.f;

    // Propriétés
    float density = 1.f;
    float friction = 0.3f;
    float restitution = 0.f;

    sf::Vector2f offset = {0.f, 0.f};
    float angle = 0.f;
    bool isSensor = false;

    uint16_t categoryBits = 0x0001;
    uint16_t maskBits = 0xFFFF;
    int16_t groupIndex = 0;
    std::string colliderName;
    std::string semantic;
};

// Contact data
struct Box2DContact {
    std::string tagA;
    std::string tagB;
    sf::Vector2f point;
    sf::Vector2f normal;
    float impulse = 0.f;
    bool isSensor = false;
    std::string colliderNameA;
    std::string colliderNameB;
    std::string semanticA;
    std::string semanticB;
};

struct Box2DContactEvent {
    Box2DContact contact;
    bool began = false;
};

// WorldPhysics
class WorldPhysics {
private:
    friend class win::EntityManager;

    struct ShapeMetadata {
        std::string name;
        std::string semantic;
    };
    struct ShapeOwner {
        b2ShapeId id = b2_nullShapeId;
        std::string bodyTag;
        std::string colliderName;
        std::string semantic;
    };

    b2WorldId m_worldId = b2_nullWorldId;
    std::unordered_map<std::string, b2BodyId> m_bodies;
    std::unordered_map<std::string, std::vector<b2ShapeId>> m_shapes;
    std::unordered_map<std::string, std::vector<std::unique_ptr<ShapeMetadata>>> m_shapeMetadata;
    std::unordered_map<uint64_t, std::string> m_reverseLookup;
    std::unordered_map<uint64_t, ShapeOwner> m_shapeOwners;
    std::vector<Box2DContactEvent> m_contactEventsThisStep;
    std::mutex m_stepMutex;
    const void* m_stepOwner = nullptr;

    float m_scale = 32.f;
    bool m_initialized = false;
    bool m_autoClearForces = true;

    // Callbacks
    std::function<void(const Box2DContact&)> m_onCollision;
    std::function<void(const std::string&, const std::string&)> m_onTrigger;
    std::function<void(const Box2DContact&)> m_onTriggerContact;

    // Conversion
    b2Vec2 toBox2D(const sf::Vector2f& v) const;
    sf::Vector2f toSFML(const b2Vec2& v) const;
    float toBox2D(float pixels) const;
    float toSFML(float meters) const;

    // Helper robuste pour obtenir un identifiant unique d'un b2BodyId
    uint64_t getBodyIdKey(const b2BodyId& id) const;
    uint64_t getShapeIdKey(const b2ShapeId& id) const;
    void trackShape(const std::string& bodyTag, b2ShapeId shapeId, const ShapeConfig& config);
    bool claimStepOwnership(const void* owner);
    void releaseStepOwnership(const void* owner);
    bool stepOwned(float dt, int subStepCount, const void* owner);
    bool stepInternal(float dt, int subStepCount, const void* owner);

    // Debug
    bool m_debugEnabled = false;
    sf::Color m_debugColor = sf::Color::Cyan;

    b2ShapeDef createShapeDef(const ShapeConfig& config) const;

public:
    WorldPhysics();
    ~WorldPhysics();

    // Le monde Box2D appartient à cette instance : une copie le détruirait deux fois.
    WorldPhysics(const WorldPhysics&) = delete;
    WorldPhysics& operator=(const WorldPhysics&) = delete;

    // INITIALISATION
    void init(float gravityX = 0.f, float gravityY = 9.8f);
    void setGravity(float x, float y);
    void setScale(float pixelsPerMeter);
    void setAutoClearForces(bool autoClear) { m_autoClearForces = autoClear; }
    void setContactListener(std::function<void(const Box2DContact&)> callback);
    void setTriggerListener(std::function<void(const std::string&, const std::string&)> callback) { m_onTrigger = callback; }
    void setTriggerContactListener(std::function<void(const Box2DContact&)> callback) {
        m_onTriggerContact = std::move(callback);
    }

    // CRÉATION DE CORPS
    b2BodyId createBody(const std::string& tag, const BodyConfig& config = BodyConfig());
    void destroyBody(const std::string& tag);

    // AJOUT DE FORMES
    b2ShapeId addBox(const std::string& bodyTag, const ShapeConfig& config);
    b2ShapeId addCircle(const std::string& bodyTag, const ShapeConfig& config);
    b2ShapeId addPolygon(const std::string& bodyTag, const ShapeConfig& config);
    b2ShapeId addCapsule(const std::string& bodyTag, const ShapeConfig& config);
    b2ShapeId addEdge(const std::string& bodyTag, const ShapeConfig& config);   // segment start -> end (+ offset)
    bool replaceShapes(const std::string& bodyTag, const std::vector<ShapeConfig>& configs);

    // CRÉATION DIRECTE
    b2BodyId createBox(const std::string& tag, float x, float y,
                       float width, float height,
                       Box2DBodyType type = Box2DBodyType::Dynamic,
                       float density = 1.f, float friction = 0.3f,
                       float restitution = 0.f);

    b2BodyId createCircle(const std::string& tag, float x, float y,
                          float radius,
                          Box2DBodyType type = Box2DBodyType::Dynamic,
                          float density = 1.f, float friction = 0.3f,
                          float restitution = 0.f);

    b2BodyId createCapsule(const std::string& tag, float x, float y,
                           float radius, float height,
                           Box2DBodyType type = Box2DBodyType::Dynamic,
                           float density = 1.f, float friction = 0.3f,
                           float restitution = 0.f);

    // ACCÈS
    b2BodyId getBody(const std::string& tag);
    bool exists(const std::string& tag) const;
    std::vector<std::string> getAllBodyTags() const;
    size_t getShapeCount(const std::string& bodyTag) const;

    // POSITION ET ROTATION
    void setPosition(const std::string& tag, float x, float y);
    void setPosition(const std::string& tag, const sf::Vector2f& pos);
    sf::Vector2f getPosition(const std::string& tag) const;

    void setRotation(const std::string& tag, float angleDegrees);
    float getRotation(const std::string& tag) const;

    void setTransform(const std::string& tag, float x, float y, float angleDegrees);

    // VITESSE
    void setLinearVelocity(const std::string& tag, float x, float y);
    void setLinearVelocity(const std::string& tag, const sf::Vector2f& vel);
    sf::Vector2f getLinearVelocity(const std::string& tag) const;

    void setAngularVelocity(const std::string& tag, float omega);
    float getAngularVelocity(const std::string& tag) const;

    // FORCES
    void applyForce(const std::string& tag, float fx, float fy);
    void applyForce(const std::string& tag, const sf::Vector2f& force);
    void applyForceToPoint(const std::string& tag, const sf::Vector2f& force, const sf::Vector2f& point);

    void applyImpulse(const std::string& tag, float ix, float iy);
    void applyImpulse(const std::string& tag, const sf::Vector2f& impulse);
    void applyImpulseToPoint(const std::string& tag, const sf::Vector2f& impulse, const sf::Vector2f& point);

    void applyTorque(const std::string& tag, float torque);

    // PROPRIÉTÉS
    void setLinearDamping(const std::string& tag, float damping);
    void setAngularDamping(const std::string& tag, float damping);
    void setGravityScale(const std::string& tag, float scale);
    void setFixedRotation(const std::string& tag, bool fixed);
    void setBullet(const std::string& tag, bool bullet);
    void setEnabled(const std::string& tag, bool enabled);

    // FILTRES
    void setCollisionFilter(const std::string& bodyTag, uint16_t categoryBits, uint16_t maskBits, int16_t groupIndex = 0);

    // UPDATE (Adapté pour Box2D v3)
    void step(float dt, int subStepCount = 4);
    const std::vector<Box2DContactEvent>& getContactEventsThisStep() const {
        return m_contactEventsThisStep;
    }

    // DEBUG
    void renderDebug(sf::RenderWindow& window);
    void setDebugEnabled(bool enabled) { m_debugEnabled = enabled; }
    void setDebugColor(const sf::Color& color) { m_debugColor = color; }

    // STATS
    size_t getBodyCount() const { return m_bodies.size(); }
    void printStats() const;
};

} // namespace Physics
} // namespace win