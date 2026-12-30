// win/Physics/CollisionSystem.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include <functional>
#include <vector>
#include <string>
#include <unordered_map>
#include <memory>
#include <cmath>
#include <cfloat>
#include <algorithm>
#include <limits>
#include <iostream>
#include <mutex>

namespace win {
class EntityManager;
}

namespace win {
namespace Physics {

// =========================================================
// ÉNUMÉRATIONS
// =========================================================
enum class CollisionSide {
    None, Top, Bottom, Left, Right
};

enum class CollisionShape {
    Box, Circle, Capsule, Polygon, Line, Point
};

enum class BodyType {
    Static,     // Ne bouge pas
    Dynamic,    // Répond aux forces
    Kinematic,  // Contrôlé par le code
    Trigger     // Détecte mais ne bloque pas
};

using CollisionLayerMask = uint32_t;

enum CollisionLayerValues : CollisionLayerMask {
    CollisionLayer_None        = 0,
    CollisionLayer_Default     = 1 << 0,
    CollisionLayer_Player      = 1 << 1,
    CollisionLayer_Enemy       = 1 << 2,
    CollisionLayer_Wall        = 1 << 3,
    CollisionLayer_Floor       = 1 << 4,
    CollisionLayer_Ceiling     = 1 << 5,
    CollisionLayer_Bullet      = 1 << 6,
    CollisionLayer_Item        = 1 << 7,
    CollisionLayer_Trigger     = 1 << 8,
    CollisionLayer_Projectile  = 1 << 9,
    CollisionLayer_Destructible = 1 << 10,
    CollisionLayer_PlayerAttack = 1 << 11,
    CollisionLayer_EnemyAttack  = 1 << 12,
    CollisionLayer_Custom1     = 1 << 13,
    CollisionLayer_Custom2     = 1 << 14,
    CollisionLayer_Custom3     = 1 << 15,
    CollisionLayer_All         = 0xFFFFFFFF
};

inline bool hasLayer(CollisionLayerMask value, CollisionLayerMask layer) {
    return (value & layer) != 0;
}

// =========================================================
// STRUCTURES
// =========================================================
struct RaycastHit {
    bool hit = false;
    sf::Vector2f point;
    sf::Vector2f normal;
    float distance = 0.f;
    std::string tag;
    void* userData = nullptr;
    int hitEdgeIndex = -1;
};

struct Contact {
    std::string tagA;
    std::string tagB;
    sf::Vector2f point;
    sf::Vector2f normal;
    float penetration = 0.f;
    float impulse = 0.f;
    void* userDataA = nullptr;
    void* userDataB = nullptr;
};

struct CollisionShapeData {
    CollisionShape type = CollisionShape::Box;

    // Box
    sf::Vector2f size = {0.f, 0.f};

    // Circle
    float radius = 0.f;

    // Capsule
    float capsuleRadius = 0.f;
    float capsuleHeight = 0.f;

    // Polygon
    std::vector<sf::Vector2f> vertices;
    std::vector<sf::Vector2f> normals;
    std::vector<float> edges;

    // Line
    sf::Vector2f start;
    sf::Vector2f end;

    // Point
    sf::Vector2f point;

    // Transformations
    sf::Vector2f offset = {0.f, 0.f};
    float rotation = 0.f;
};

struct Collider {
    std::string tag;
    CollisionShapeData shape;
    sf::FloatRect bounds;
    BodyType bodyType = BodyType::Static;
    CollisionLayerMask layer = CollisionLayer_Default;
    CollisionLayerMask mask = CollisionLayer_All;
    bool isTrigger = false;
    bool enabled = true;
    void* userData = nullptr;

    // Physique
    float density = 1.f;
    float friction = 0.3f;
    float restitution = 0.f;
    float gravityScale = 1.f;
    sf::Vector2f velocity = {0.f, 0.f};
    sf::Vector2f acceleration = {0.f, 0.f};
    float mass = 1.f;
    float invMass = 1.f;

    // Callbacks
    std::function<void(const Contact&)> onCollisionEnter;
    std::function<void(const Contact&)> onCollisionStay;
    std::function<void(const Contact&)> onCollisionExit;
    std::function<void(const std::string&)> onTriggerEnter;
    std::function<void(const std::string&)> onTriggerExit;

    // État
    bool pendingRemoval = false;   // retiré pendant update() : encore en mémoire jusqu'à la fin de la frame
    bool justEntered = false;
    bool justExited = false;
    std::vector<std::string> currentContacts;
    std::vector<std::string> previousContacts;
};

struct CollisionResult {
    bool collided = false;
    CollisionSide side = CollisionSide::None;
    sf::Vector2f overlap = {0.f, 0.f};
    sf::Vector2f normal = {0.f, 0.f};
    float penetration = 0.f;
    sf::Vector2f contactPoint = {0.f, 0.f};
};

// =========================================================
// QUADTREE
// =========================================================
class Quadtree {
private:
    struct Node {
        sf::FloatRect bounds;
        std::vector<Collider*> colliders;
        std::unique_ptr<Node> children[4];
        bool isLeaf = true;
        int maxDepth = 5;
        int maxObjects = 4;
    };

    std::unique_ptr<Node> m_root;
    sf::FloatRect m_worldBounds;
    int m_maxDepth;
    int m_maxObjects;
    std::vector<Collider*> m_outside;   // colliders pas entièrement dans le monde (ou sans surface) : toujours candidats

    bool fitsInTree(const Collider* collider) const;

    void subdivide(Node* node, int depth);
    void insert(Node* node, Collider* collider, int depth);
    bool remove(Node* node, Collider* collider);
    void query(Node* node, const sf::FloatRect& bounds, std::vector<Collider*>& results);
    void clear(Node* node);

public:
    Quadtree(const sf::FloatRect& bounds, int maxDepth = 5, int maxObjects = 4);
    ~Quadtree();

    void insert(Collider* collider);
    void remove(Collider* collider);
    void update(Collider* collider);
    std::vector<Collider*> query(const sf::FloatRect& bounds);
    std::vector<Collider*> queryPoint(const sf::Vector2f& point);
    void clear();
};

// Résultat d'un déplacement avec collision (moveAndSlide)
struct MoveResult {
    sf::Vector2f position;          // position finale (centre du collider)
    bool collided = false;          // a-t-on touché un obstacle solide ?
    sf::Vector2f normal{0.f, 0.f};  // dernière normale de contact (pointe HORS de l'obstacle)
    std::vector<std::string> hits;  // tags des obstacles touchés
};

// =========================================================
// COLLISION SYSTEM
// =========================================================
class CollisionSystem {
private:
    friend class win::EntityManager;

    std::unordered_map<std::string, std::unique_ptr<Collider>> m_colliders;
    std::unique_ptr<Quadtree> m_quadtree;

    std::unordered_map<std::string, std::unordered_map<std::string, Contact>> m_activeContacts;
    std::vector<Contact> m_contactsThisFrame;

    std::function<void(const Contact&)> m_onCollision;
    std::function<void(const std::string&, const std::string&)> m_onTrigger;

    sf::FloatRect m_worldBounds;
    bool m_useQuadtree = true;
    bool m_debugEnabled = false;
    sf::Color m_debugColor = sf::Color::Green;

    // Mise à jour réentrante : un callback peut retirer/ajouter des colliders pendant update().
    bool m_updating = false;
    std::mutex m_stepMutex;
    const void* m_stepOwner = nullptr;

    // Si true : update() repousse automatiquement les colliders Dynamic hors des obstacles solides
    // (Static/Kinematic) et annule leur vitesse dans le mur. Désactivé par défaut (ancien comportement).
    bool m_resolveCollisions = false;
    bool m_contactsClearRequested = false;
    std::vector<std::unique_ptr<Collider>> m_graveyard;   // colliders retirés pendant update(), détruits à la fin

    // Fonctions de collision
    CollisionResult collideBoxBox(const CollisionShapeData& a, const sf::Transform& ta,
                                   const CollisionShapeData& b, const sf::Transform& tb);
    CollisionResult collideCircleCircle(const CollisionShapeData& a, const sf::Transform& ta,
                                         const CollisionShapeData& b, const sf::Transform& tb);
    CollisionResult collideBoxCircle(const CollisionShapeData& box, const sf::Transform& tbox,
                                      const CollisionShapeData& circle, const sf::Transform& tcircle);
    CollisionResult collideCapsuleCapsule(const CollisionShapeData& a, const sf::Transform& ta,
                                           const CollisionShapeData& b, const sf::Transform& tb);
    CollisionResult collidePolygonPolygon(const CollisionShapeData& a, const sf::Transform& ta,
                                           const CollisionShapeData& b, const sf::Transform& tb);
    CollisionResult collideLineLine(const CollisionShapeData& a, const sf::Transform& ta,
                                     const CollisionShapeData& b, const sf::Transform& tb);
    CollisionResult collidePolygonCircle(const std::vector<sf::Vector2f>& polyVerts,
                                          const sf::Vector2f& circleCenter, float radius);
    CollisionResult collideCircleCapsule(const sf::Vector2f& circleCenter, float circleRadius,
                                          const CollisionShapeData& capsule, const sf::Transform& tcap);
    CollisionResult collidePolygonCapsule(const std::vector<sf::Vector2f>& polyVerts,
                                           const CollisionShapeData& capsule, const sf::Transform& tcap);
    CollisionResult collideLineCircle(const sf::Vector2f& l1, const sf::Vector2f& l2,
                                       const sf::Vector2f& center, float radius);
    CollisionResult collideLinePolygon(const sf::Vector2f& l1, const sf::Vector2f& l2,
                                        const std::vector<sf::Vector2f>& polyVerts);
    CollisionResult collidePointShape(const sf::Vector2f& pt, const Collider& target);

    // Test de formes SANS filtrage de couches (utilisé par checkCollision et par les requêtes)
    CollisionResult checkShapes(const Collider& a, const Collider& b);
    // Raycast exact contre la forme réelle du collider (et non son rectangle englobant)
    bool raycastCollider(const Collider& c, const sf::Vector2f& origin, const sf::Vector2f& dirNorm,
                         float maxDistance, float& outT, sf::Vector2f& outNormal, int& outEdge) const;
    void applyTransform(Collider& collider, const sf::Vector2f& position, float rotation);
    // Repousse `c` hors des obstacles solides qui le chevauchent. Renvoie true si elle a bougé.
    // Si `velocity` est fourni, la part de vitesse qui rentre dans CHAQUE obstacle touché est annulée.
    bool pushOut(Collider& c, sf::Vector2f& lastNormal, std::vector<std::string>* hits, bool includeDynamic,
                 sf::Vector2f* velocity = nullptr);

    // Helpers
    sf::Transform getTransform(const Collider& collider) const;
    std::vector<sf::Vector2f> getWorldPolygon(const CollisionShapeData& shape, const sf::Transform& t) const;
    sf::FloatRect getWorldBounds(const Collider& collider) const;
    void updateContactCallbacks(Collider& a, Collider& b, const Contact& contact);
    bool shouldCollide(const Collider& a, const Collider& b) const;
    bool claimStepOwnership(const void* owner);
    void releaseStepOwnership(const void* owner);
    bool updateOwned(float dt, const void* owner);
    bool updateInternal(float dt, const void* owner);

public:
    CollisionSystem();
    ~CollisionSystem();

    // =========================================================
    // INITIALISATION
    // =========================================================
    void init(const sf::FloatRect& worldBounds);
    void setWorldBounds(const sf::FloatRect& bounds);
    void setUseQuadtree(bool use) { m_useQuadtree = use; }
    void setDebugEnabled(bool enabled) { m_debugEnabled = enabled; }
    void setDebugColor(const sf::Color& color) { m_debugColor = color; }

    // =========================================================
    // CRÉATION DE COLLIDERS
    // =========================================================
    Collider* addBox(const std::string& tag, const sf::Vector2f& size,
                      const sf::Vector2f& offset = {0.f, 0.f},
                      BodyType type = BodyType::Static);
    Collider* addCircle(const std::string& tag, float radius,
                         const sf::Vector2f& offset = {0.f, 0.f},
                         BodyType type = BodyType::Static);
    Collider* addCapsule(const std::string& tag, float radius, float height,
                          const sf::Vector2f& offset = {0.f, 0.f},
                          BodyType type = BodyType::Static);
    Collider* addPolygon(const std::string& tag, const std::vector<sf::Vector2f>& vertices,
                          const sf::Vector2f& offset = {0.f, 0.f},
                          BodyType type = BodyType::Static);
    Collider* addLine(const std::string& tag, const sf::Vector2f& start, const sf::Vector2f& end,
                       BodyType type = BodyType::Static);
    Collider* addPoint(const std::string& tag, const sf::Vector2f& point,
                        BodyType type = BodyType::Static);

    // =========================================================
    // GESTION DES COLLIDERS
    // =========================================================
    void removeCollider(const std::string& tag);
    Collider* getCollider(const std::string& tag);
    bool hasCollider(const std::string& tag) const;
    void clear();

    // =========================================================
    // MISE À JOUR
    // =========================================================
    void update(float dt);
    void updateCollider(const std::string& tag, const sf::Vector2f& position, float rotation = 0.f);
    void setVelocity(const std::string& tag, const sf::Vector2f& velocity);
    void applyForce(const std::string& tag, const sf::Vector2f& force);
    void applyImpulse(const std::string& tag, const sf::Vector2f& impulse);

    // =========================================================
    // DÉPLACEMENT AVEC COLLISION (RPG, roguelike, shooter, MOBA...)
    // =========================================================
    // Déplace le collider de `delta` en le faisant glisser le long des obstacles solides.
    // Le déplacement est découpé en petits pas : un objet rapide ne traverse pas un mur fin.
    // Les triggers ne bloquent pas. Les colliders Dynamic ne bloquent que si includeDynamic = true.
    MoveResult moveAndSlide(const std::string& tag, const sf::Vector2f& delta, bool includeDynamic = false);
    // Sort un collider d'un obstacle dans lequel il serait posé/téléporté.
    bool depenetrate(const std::string& tag, bool includeDynamic = false);
    void setResolveCollisions(bool enabled) { m_resolveCollisions = enabled; }
    bool getResolveCollisions() const { return m_resolveCollisions; }

    // =========================================================
    // COLLISION TESTS
    // =========================================================
    CollisionResult checkCollision(const Collider& a, const Collider& b);
    std::vector<Contact> checkAllCollisions();
    std::vector<Collider*> queryPoint(const sf::Vector2f& point, CollisionLayerMask layerMask = CollisionLayer_All);
    std::vector<Collider*> queryRect(const sf::FloatRect& rect, CollisionLayerMask layerMask = CollisionLayer_All);
    std::vector<Collider*> queryCircle(const sf::Vector2f& center, float radius, CollisionLayerMask layerMask = CollisionLayer_All);

    // =========================================================
    // RAYCAST
    // =========================================================
    RaycastHit raycast(const sf::Vector2f& origin, const sf::Vector2f& direction,
                        float maxDistance = 10000.f, CollisionLayerMask layerMask = CollisionLayer_All);
    std::vector<RaycastHit> raycastAll(const sf::Vector2f& origin, const sf::Vector2f& direction,
                                         float maxDistance = 10000.f, CollisionLayerMask layerMask = CollisionLayer_All);

    // =========================================================
    // CALLBACKS GLOBAUX
    // =========================================================
    void setOnCollision(std::function<void(const Contact&)> callback) { m_onCollision = callback; }
    void setOnTrigger(std::function<void(const std::string&, const std::string&)> callback) { m_onTrigger = callback; }

    // =========================================================
    // RENDU DEBUG
    // =========================================================
    void renderDebug(sf::RenderWindow& window);

    // =========================================================
    // STATISTIQUES
    // =========================================================
    size_t getColliderCount() const { return m_colliders.size(); }
    size_t getActiveContactCount() const {
        size_t n = 0;
        for (const auto& kv : m_activeContacts) n += kv.second.size();
        return n;
    }
    const std::vector<Contact>& getContactsThisFrame() const {
        return m_contactsThisFrame;
    }
    void printStats() const;
};

} // namespace Physics
} // namespace win