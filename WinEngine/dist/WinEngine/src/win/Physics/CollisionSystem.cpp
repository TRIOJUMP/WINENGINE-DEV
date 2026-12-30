// win/Physics/CollisionSystem.cpp
#include "win/Physics/CollisionSystem.hpp"
#include <algorithm>
#include <limits>
#include <iostream>
#include <cmath>

namespace win {
namespace Physics {

namespace {

sf::Vector2f closestPointOnSegment(const sf::Vector2f& p, const sf::Vector2f& s1, const sf::Vector2f& s2) {
    sf::Vector2f ab = s2 - s1;
    float denom = ab.x * ab.x + ab.y * ab.y;
    if (denom <= 1e-6f) return s1;
    float t = std::max(0.f, std::min(1.f, ((p.x - s1.x) * ab.x + (p.y - s1.y) * ab.y) / denom));
    return s1 + ab * t;
}

float clamp01(float v) {
    return std::max(0.f, std::min(1.f, v));
}

void closestPointsBetweenSegments(const sf::Vector2f& p1, const sf::Vector2f& q1,
                                  const sf::Vector2f& p2, const sf::Vector2f& q2,
                                  sf::Vector2f& c1, sf::Vector2f& c2) {
    sf::Vector2f d1 = q1 - p1;
    sf::Vector2f d2 = q2 - p2;
    sf::Vector2f r = p1 - p2;
    float a = d1.x * d1.x + d1.y * d1.y;
    float e = d2.x * d2.x + d2.y * d2.y;
    float f = d2.x * r.x + d2.y * r.y;

    float s = 0.f, t = 0.f;
    if (a <= 1e-6f && e <= 1e-6f) {
        c1 = p1;
        c2 = p2;
        return;
    }
    if (a <= 1e-6f) {
        s = 0.f;
        t = clamp01(f / e);
    } else {
        float c = d1.x * r.x + d1.y * r.y;
        if (e <= 1e-6f) {
            t = 0.f;
            s = clamp01(-c / a);
        } else {
            float b = d1.x * d2.x + d1.y * d2.y;
            float denom = a * e - b * b;
            if (denom != 0.f) {
                s = clamp01((b * f - c * e) / denom);
            } else {
                s = 0.f;
            }
            t = (b * s + f) / e;
            if (t < 0.f) {
                t = 0.f;
                s = clamp01(-c / a);
            } else if (t > 1.f) {
                t = 1.f;
                s = clamp01((b - c) / a);
            }
        }
    }
    c1 = p1 + d1 * s;
    c2 = p2 + d2 * t;
}

bool pointInPolygon(const sf::Vector2f& pt, const std::vector<sf::Vector2f>& verts) {
    if (verts.size() < 3) return false;
    bool inside = false;
    for (size_t i = 0, j = verts.size() - 1; i < verts.size(); j = i++) {
        bool intersect = ((verts[i].y > pt.y) != (verts[j].y > pt.y)) &&
                         (pt.x < (verts[j].x - verts[i].x) * (pt.y - verts[i].y) /
                                      ((verts[j].y - verts[i].y) + 1e-12f) + verts[i].x);
        if (intersect) inside = !inside;
    }
    return inside;
}

bool segmentsIntersect(const sf::Vector2f& a1, const sf::Vector2f& a2,
                       const sf::Vector2f& b1, const sf::Vector2f& b2,
                       sf::Vector2f& outPoint) {
    float denom = (b2.y - b1.y) * (a2.x - a1.x) - (b2.x - b1.x) * (a2.y - a1.y);
    if (std::abs(denom) < 1e-6f) return false;

    float ua = ((b2.x - b1.x) * (a1.y - b1.y) - (b2.y - b1.y) * (a1.x - b1.x)) / denom;
    float ub = ((a2.x - a1.x) * (a1.y - b1.y) - (a2.y - a1.y) * (a1.x - b1.x)) / denom;
    if (ua >= 0.f && ua <= 1.f && ub >= 0.f && ub <= 1.f) {
        outPoint = {a1.x + ua * (a2.x - a1.x), a1.y + ua * (a2.y - a1.y)};
        return true;
    }
    return false;
}

bool intersectRayAABB(const sf::Vector2f& origin, const sf::Vector2f& dirNorm, float maxDistance,
                      const sf::FloatRect& box, float& outT, sf::Vector2f& outNormal) {
    float tmin = 0.f;
    float tmax = maxDistance;
    sf::Vector2f normal{0.f, 0.f};

    if (std::abs(dirNorm.x) < 1e-8f) {
        if (origin.x < box.position.x || origin.x > box.position.x + box.size.x) return false;
    } else {
        float invD = 1.f / dirNorm.x;
        float t1 = (box.position.x - origin.x) * invD;
        float t2 = (box.position.x + box.size.x - origin.x) * invD;
        sf::Vector2f n{-1.f, 0.f};
        if (t1 > t2) {
            std::swap(t1, t2);
            n = {1.f, 0.f};
        }
        if (t1 > tmin) {
            tmin = t1;
            normal = n;
        }
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return false;
    }

    if (std::abs(dirNorm.y) < 1e-8f) {
        if (origin.y < box.position.y || origin.y > box.position.y + box.size.y) return false;
    } else {
        float invD = 1.f / dirNorm.y;
        float t1 = (box.position.y - origin.y) * invD;
        float t2 = (box.position.y + box.size.y - origin.y) * invD;
        sf::Vector2f n{0.f, -1.f};
        if (t1 > t2) {
            std::swap(t1, t2);
            n = {0.f, 1.f};
        }
        if (t1 > tmin) {
            tmin = t1;
            normal = n;
        }
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return false;
    }

    outT = tmin;
    outNormal = normal;
    return tmin >= 0.f && tmin <= maxDistance;
}

// Rayon contre un cercle. Origine dans le cercle : touche à t = 0.
bool rayCircle(const sf::Vector2f& o, const sf::Vector2f& d, const sf::Vector2f& c, float r,
               float& outT, sf::Vector2f& outN) {
    sf::Vector2f m = o - c;
    float cc = m.x * m.x + m.y * m.y - r * r;
    if (cc <= 0.f) {
        outT = 0.f;
        outN = -d;
        return true;
    }
    float b = m.x * d.x + m.y * d.y;
    if (b > 0.f) return false;                       // le rayon s'éloigne
    float disc = b * b - cc;
    if (disc < 0.f) return false;
    float t = -b - std::sqrt(disc);
    sf::Vector2f n = (o + d * t) - c;
    float len = std::sqrt(n.x * n.x + n.y * n.y);
    outN = (len > 1e-6f) ? n / len : -d;
    outT = t;
    return true;
}

// Rayon contre un segment. La normale renvoyée regarde le rayon.
bool raySegment(const sf::Vector2f& o, const sf::Vector2f& d, const sf::Vector2f& a, const sf::Vector2f& b,
                float& outT, sf::Vector2f& outN) {
    sf::Vector2f e = b - a;
    float denom = d.x * e.y - d.y * e.x;
    if (std::abs(denom) < 1e-8f) return false;      // parallèles
    sf::Vector2f ao = a - o;
    float t = (ao.x * e.y - ao.y * e.x) / denom;
    float s = (ao.x * d.y - ao.y * d.x) / denom;
    if (t < 0.f || s < 0.f || s > 1.f) return false;
    float len = std::sqrt(e.x * e.x + e.y * e.y);
    sf::Vector2f n = {e.y / len, -e.x / len};
    if (n.x * d.x + n.y * d.y > 0.f) n = -n;
    outT = t;
    outN = n;
    return true;
}

} // namespace

// =========================================================
// QUADTREE IMPLEMENTATION
// =========================================================

Quadtree::Quadtree(const sf::FloatRect& bounds, int maxDepth, int maxObjects)
    : m_worldBounds(bounds), m_maxDepth(maxDepth), m_maxObjects(maxObjects) {
    m_root = std::make_unique<Node>();
    m_root->bounds = bounds;
    m_root->isLeaf = true;
    m_root->maxDepth = maxDepth;
    m_root->maxObjects = maxObjects;
}

Quadtree::~Quadtree() {
    clear();
}

void Quadtree::subdivide(Node* node, int depth) {
    float halfW = node->bounds.size.x / 2.f;
    float halfH = node->bounds.size.y / 2.f;
    float x = node->bounds.position.x;
    float y = node->bounds.position.y;

    node->children[0] = std::make_unique<Node>();
    node->children[0]->bounds = sf::FloatRect({x, y}, {halfW, halfH});
    node->children[0]->isLeaf = true;
    node->children[0]->maxDepth = node->maxDepth;
    node->children[0]->maxObjects = node->maxObjects;

    node->children[1] = std::make_unique<Node>();
    node->children[1]->bounds = sf::FloatRect({x + halfW, y}, {halfW, halfH});
    node->children[1]->isLeaf = true;
    node->children[1]->maxDepth = node->maxDepth;
    node->children[1]->maxObjects = node->maxObjects;

    node->children[2] = std::make_unique<Node>();
    node->children[2]->bounds = sf::FloatRect({x, y + halfH}, {halfW, halfH});
    node->children[2]->isLeaf = true;
    node->children[2]->maxDepth = node->maxDepth;
    node->children[2]->maxObjects = node->maxObjects;

    node->children[3] = std::make_unique<Node>();
    node->children[3]->bounds = sf::FloatRect({x + halfW, y + halfH}, {halfW, halfH});
    node->children[3]->isLeaf = true;
    node->children[3]->maxDepth = node->maxDepth;
    node->children[3]->maxObjects = node->maxObjects;

    node->isLeaf = false;

    std::vector<Collider*> existing = std::move(node->colliders);
    node->colliders.clear();

    for (auto* collider : existing) {
        for (int i = 0; i < 4; i++) {
            if (node->children[i]->bounds.findIntersection(collider->bounds).has_value()) {
                insert(node->children[i].get(), collider, depth + 1);
            }
        }
    }
}

void Quadtree::insert(Node* node, Collider* collider, int depth) {
    if (!collider) return;

    if (node->isLeaf) {
        if (std::find(node->colliders.begin(), node->colliders.end(), collider) == node->colliders.end()) {
            node->colliders.push_back(collider);
        }
        if (static_cast<int>(node->colliders.size()) > node->maxObjects && depth < node->maxDepth) {
            subdivide(node, depth);
        }
    } else {
        for (int i = 0; i < 4; i++) {
            if (node->children[i] && node->children[i]->bounds.findIntersection(collider->bounds).has_value()) {
                insert(node->children[i].get(), collider, depth + 1);
            }
        }
    }
}

bool Quadtree::remove(Node* node, Collider* collider) {
    if (!node || !collider) return false;

    bool removed = false;
    auto it = std::find(node->colliders.begin(), node->colliders.end(), collider);
    if (it != node->colliders.end()) {
        node->colliders.erase(it);
        removed = true;
    }

    if (!node->isLeaf) {
        for (int i = 0; i < 4; i++) {
            if (node->children[i]) {
                if (remove(node->children[i].get(), collider)) {
                    removed = true;
                }
            }
        }
    }
    return removed;
}

void Quadtree::query(Node* node, const sf::FloatRect& bounds, std::vector<Collider*>& results) {
    if (!node || !node->bounds.findIntersection(bounds).has_value()) return;

    if (node->isLeaf) {
        for (auto* collider : node->colliders) {
            if (bounds.findIntersection(collider->bounds).has_value()) {
                results.push_back(collider);
            }
        }
    } else {
        for (int i = 0; i < 4; i++) {
            if (node->children[i]) {
                query(node->children[i].get(), bounds, results);
            }
        }
    }
}

void Quadtree::clear(Node* node) {
    if (!node) return;
    node->colliders.clear();
    for (int i = 0; i < 4; i++) {
        if (node->children[i]) {
            clear(node->children[i].get());
            node->children[i].reset();
        }
    }
    node->isLeaf = true;
}

// Un collider n'est mis dans l'arbre que s'il est ENTIÈREMENT dans le monde et a une surface.
// Avant : un collider hors du monde (ou à cheval sur sa limite) disparaissait de l'arbre dès la
// première subdivision, et ses collisions n'étaient plus détectées. Les autres vont dans m_outside,
// toujours renvoyée comme candidats.
bool Quadtree::fitsInTree(const Collider* c) const {
    const sf::FloatRect& b = c->bounds;
    const sf::FloatRect& w = m_worldBounds;
    return b.size.x > 0.f && b.size.y > 0.f &&
           b.position.x >= w.position.x && b.position.y >= w.position.y &&
           b.position.x + b.size.x <= w.position.x + w.size.x &&
           b.position.y + b.size.y <= w.position.y + w.size.y;
}

void Quadtree::insert(Collider* collider) {
    if (!collider || !m_root) return;
    if (!fitsInTree(collider)) {
        if (std::find(m_outside.begin(), m_outside.end(), collider) == m_outside.end()) {
            m_outside.push_back(collider);
        }
        return;
    }
    insert(m_root.get(), collider, 0);
}

void Quadtree::remove(Collider* collider) {
    if (!collider || !m_root) return;
    m_outside.erase(std::remove(m_outside.begin(), m_outside.end(), collider), m_outside.end());
    remove(m_root.get(), collider);
}

void Quadtree::update(Collider* collider) {
    if (!collider) return;
    remove(collider);
    insert(collider);
}

std::vector<Collider*> Quadtree::query(const sf::FloatRect& bounds) {
    std::vector<Collider*> results;
    if (!m_root) return results;
    query(m_root.get(), bounds, results);
    for (Collider* c : m_outside) {
        const sf::FloatRect& cb = c->bounds;
        if (cb.size.x <= 0.f || cb.size.y <= 0.f || bounds.findIntersection(cb).has_value()) {
            results.push_back(c);
        }
    }
    std::sort(results.begin(), results.end());
    results.erase(std::unique(results.begin(), results.end()), results.end());
    return results;
}

std::vector<Collider*> Quadtree::queryPoint(const sf::Vector2f& point) {
    return query(sf::FloatRect({point.x - 0.1f, point.y - 0.1f}, {0.2f, 0.2f}));
}

void Quadtree::clear() {
    m_outside.clear();
    if (m_root) {
        clear(m_root.get());
    }
}

// =========================================================
// COLLISION SYSTEM IMPLEMENTATION
// =========================================================

CollisionSystem::CollisionSystem() = default;
CollisionSystem::~CollisionSystem() = default;

void CollisionSystem::init(const sf::FloatRect& worldBounds) {
    m_worldBounds = worldBounds;
    m_quadtree = std::make_unique<Quadtree>(worldBounds);
    for (auto& pair : m_colliders) {
        m_quadtree->insert(pair.second.get());
    }
}

void CollisionSystem::setWorldBounds(const sf::FloatRect& bounds) {
    m_worldBounds = bounds;
    if (m_quadtree) {
        m_quadtree = std::make_unique<Quadtree>(bounds);
        for (auto& pair : m_colliders) {
            m_quadtree->insert(pair.second.get());
        }
    }
}

sf::Transform CollisionSystem::getTransform(const Collider& collider) const {
    sf::Transform t;
    t.translate(collider.shape.offset);
    t.rotate(sf::degrees(collider.shape.rotation));
    return t;
}

std::vector<sf::Vector2f> CollisionSystem::getWorldPolygon(const CollisionShapeData& shape, const sf::Transform& t) const {
    std::vector<sf::Vector2f> verts;
    if (shape.type == CollisionShape::Box) {
        float hw = shape.size.x * 0.5f;
        float hh = shape.size.y * 0.5f;
        verts = {
            t.transformPoint({-hw, -hh}),
            t.transformPoint({ hw, -hh}),
            t.transformPoint({ hw,  hh}),
            t.transformPoint({-hw,  hh})
        };
    } else if (shape.type == CollisionShape::Polygon) {
        verts.reserve(shape.vertices.size());
        for (const auto& v : shape.vertices) {
            verts.push_back(t.transformPoint(v));
        }
    }
    return verts;
}

sf::FloatRect CollisionSystem::getWorldBounds(const Collider& collider) const {
    return collider.bounds;
}

bool CollisionSystem::shouldCollide(const Collider& a, const Collider& b) const {
    if (!a.enabled || !b.enabled) return false;
    if (a.tag == b.tag) return false;
    return (a.mask & b.layer) != 0 && (b.mask & a.layer) != 0;
}

// =========================================================
// SHAPE COLLISION FUNCTIONS
// =========================================================

CollisionResult CollisionSystem::collideBoxBox(const CollisionShapeData& a, const sf::Transform& ta,
                                                const CollisionShapeData& b, const sf::Transform& tb) {
    // Si une des boîtes est tournée, utiliser SAT sur les 4 sommets
    if (std::abs(a.rotation) > 1e-3f || std::abs(b.rotation) > 1e-3f) {
        CollisionShapeData pa, pb;
        pa.type = CollisionShape::Polygon;
        pb.type = CollisionShape::Polygon;
        float ahw = a.size.x * 0.5f, ahh = a.size.y * 0.5f;
        float bhw = b.size.x * 0.5f, bhh = b.size.y * 0.5f;
        pa.vertices = {{-ahw, -ahh}, {ahw, -ahh}, {ahw, ahh}, {-ahw, ahh}};
        pb.vertices = {{-bhw, -bhh}, {bhw, -bhh}, {bhw, bhh}, {-bhw, bhh}};
        return collidePolygonPolygon(pa, ta, pb, tb);
    }

    CollisionResult result;
    sf::Vector2f aPos = ta.transformPoint({0.f, 0.f});
    sf::Vector2f bPos = tb.transformPoint({0.f, 0.f});
    sf::Vector2f aSize = a.size;
    sf::Vector2f bSize = b.size;

    float aLeft = aPos.x - aSize.x / 2.f;
    float aRight = aPos.x + aSize.x / 2.f;
    float aTop = aPos.y - aSize.y / 2.f;
    float aBottom = aPos.y + aSize.y / 2.f;

    float bLeft = bPos.x - bSize.x / 2.f;
    float bRight = bPos.x + bSize.x / 2.f;
    float bTop = bPos.y - bSize.y / 2.f;
    float bBottom = bPos.y + bSize.y / 2.f;

    float overlapX = std::min(aRight, bRight) - std::max(aLeft, bLeft);
    float overlapY = std::min(aBottom, bBottom) - std::max(aTop, bTop);

    if (overlapX > 0.f && overlapY > 0.f) {
        result.collided = true;
        result.penetration = std::min(overlapX, overlapY);
        result.overlap = {overlapX, overlapY};

        if (overlapX < overlapY) {
            result.normal = (aPos.x < bPos.x) ? sf::Vector2f(1.f, 0.f) : sf::Vector2f(-1.f, 0.f);
            result.side = (aPos.x < bPos.x) ? CollisionSide::Right : CollisionSide::Left;
        } else {
            result.normal = (aPos.y < bPos.y) ? sf::Vector2f(0.f, 1.f) : sf::Vector2f(0.f, -1.f);
            result.side = (aPos.y < bPos.y) ? CollisionSide::Bottom : CollisionSide::Top;
        }
        result.contactPoint = {
            (std::max(aLeft, bLeft) + std::min(aRight, bRight)) * 0.5f,
            (std::max(aTop, bTop) + std::min(aBottom, bBottom)) * 0.5f
        };
    }

    return result;
}

CollisionResult CollisionSystem::collideCircleCircle(const CollisionShapeData& a, const sf::Transform& ta,
                                                      const CollisionShapeData& b, const sf::Transform& tb) {
    CollisionResult result;

    sf::Vector2f aPos = ta.transformPoint({0.f, 0.f});
    sf::Vector2f bPos = tb.transformPoint({0.f, 0.f});
    float aRad = a.radius;
    float bRad = b.radius;

    float dx = bPos.x - aPos.x;
    float dy = bPos.y - aPos.y;
    float dist = std::sqrt(dx * dx + dy * dy);
    float radiusSum = aRad + bRad;

    if (dist < radiusSum) {
        result.collided = true;
        result.penetration = radiusSum - dist;
        result.overlap = {result.penetration, result.penetration};

        if (dist > 0.0001f) {
            result.normal = {dx / dist, dy / dist};
            result.contactPoint = {aPos.x + result.normal.x * aRad, aPos.y + result.normal.y * aRad};
        } else {
            result.normal = {1.f, 0.f};
            result.contactPoint = aPos;
        }
    }

    return result;
}

CollisionResult CollisionSystem::collideBoxCircle(const CollisionShapeData& box, const sf::Transform& tbox,
                                                   const CollisionShapeData& circle, const sf::Transform& tcircle) {
    sf::Vector2f circlePos = tcircle.transformPoint({0.f, 0.f});
    if (std::abs(box.rotation) > 1e-3f) {
        return collidePolygonCircle(getWorldPolygon(box, tbox), circlePos, circle.radius);
    }

    CollisionResult result;
    sf::Vector2f boxPos = tbox.transformPoint({0.f, 0.f});
    sf::Vector2f boxSize = box.size;
    float radius = circle.radius;

    float closestX = std::max(boxPos.x - boxSize.x / 2.f, std::min(circlePos.x, boxPos.x + boxSize.x / 2.f));
    float closestY = std::max(boxPos.y - boxSize.y / 2.f, std::min(circlePos.y, boxPos.y + boxSize.y / 2.f));

    float dx = circlePos.x - closestX;
    float dy = circlePos.y - closestY;
    float dist = std::sqrt(dx * dx + dy * dy);

    if (dist < radius) {
        result.collided = true;
        result.penetration = radius - dist;
        result.overlap = {result.penetration, result.penetration};

        if (dist > 0.0001f) {
            result.normal = {dx / dist, dy / dist};
            result.contactPoint = {closestX, closestY};
        } else {
            // Centre du cercle à l'intérieur de la boîte
            float leftPen = circlePos.x - (boxPos.x - boxSize.x / 2.f);
            float rightPen = (boxPos.x + boxSize.x / 2.f) - circlePos.x;
            float topPen = circlePos.y - (boxPos.y - boxSize.y / 2.f);
            float bottomPen = (boxPos.y + boxSize.y / 2.f) - circlePos.y;
            float minPen = std::min({leftPen, rightPen, topPen, bottomPen});
            result.penetration = radius + minPen;
            if (minPen == leftPen) result.normal = {-1.f, 0.f};
            else if (minPen == rightPen) result.normal = {1.f, 0.f};
            else if (minPen == topPen) result.normal = {0.f, -1.f};
            else result.normal = {0.f, 1.f};
            result.contactPoint = circlePos;
        }
    }

    return result;
}

CollisionResult CollisionSystem::collideCapsuleCapsule(const CollisionShapeData& a, const sf::Transform& ta,
                                                       const CollisionShapeData& b, const sf::Transform& tb) {
    CollisionResult result;

    float aHalfSeg = std::max(0.f, a.capsuleHeight / 2.f - a.capsuleRadius);
    float bHalfSeg = std::max(0.f, b.capsuleHeight / 2.f - b.capsuleRadius);

    sf::Vector2f aTop = ta.transformPoint({0.f, -aHalfSeg});
    sf::Vector2f aBottom = ta.transformPoint({0.f, aHalfSeg});
    sf::Vector2f bTop = tb.transformPoint({0.f, -bHalfSeg});
    sf::Vector2f bBottom = tb.transformPoint({0.f, bHalfSeg});

    sf::Vector2f closestA, closestB;
    closestPointsBetweenSegments(aTop, aBottom, bTop, bBottom, closestA, closestB);

    float dx = closestB.x - closestA.x;
    float dy = closestB.y - closestA.y;
    float dist = std::sqrt(dx * dx + dy * dy);
    float radiusSum = a.capsuleRadius + b.capsuleRadius;

    if (dist < radiusSum) {
        result.collided = true;
        result.penetration = radiusSum - dist;
        result.overlap = {result.penetration, result.penetration};
        if (dist > 0.0001f) {
            result.normal = {dx / dist, dy / dist};
            result.contactPoint = closestA + result.normal * a.capsuleRadius;
        } else {
            result.normal = {1.f, 0.f};
            result.contactPoint = closestA;
        }
    }

    return result;
}

CollisionResult CollisionSystem::collidePolygonPolygon(const CollisionShapeData& a, const sf::Transform& ta,
                                                       const CollisionShapeData& b, const sf::Transform& tb) {
    CollisionResult result;
    if (a.vertices.empty() || b.vertices.empty()) return result;

    std::vector<sf::Vector2f> vertsA, vertsB;
    vertsA.reserve(a.vertices.size());
    vertsB.reserve(b.vertices.size());
    sf::Vector2f centerA{0.f, 0.f};
    sf::Vector2f centerB{0.f, 0.f};

    for (const auto& v : a.vertices) {
        sf::Vector2f tv = ta.transformPoint(v);
        vertsA.push_back(tv);
        centerA += tv;
    }
    centerA /= static_cast<float>(vertsA.size());

    for (const auto& v : b.vertices) {
        sf::Vector2f tv = tb.transformPoint(v);
        vertsB.push_back(tv);
        centerB += tv;
    }
    centerB /= static_cast<float>(vertsB.size());

    float minOverlap = std::numeric_limits<float>::max();
    sf::Vector2f smallestAxis;

    auto testAxis = [&](const sf::Vector2f& axis) {
        float minA = std::numeric_limits<float>::max(), maxA = -std::numeric_limits<float>::max();
        float minB = std::numeric_limits<float>::max(), maxB = -std::numeric_limits<float>::max();

        for (const auto& v : vertsA) {
            float proj = v.x * axis.x + v.y * axis.y;
            minA = std::min(minA, proj);
            maxA = std::max(maxA, proj);
        }
        for (const auto& v : vertsB) {
            float proj = v.x * axis.x + v.y * axis.y;
            minB = std::min(minB, proj);
            maxB = std::max(maxB, proj);
        }

        float overlap = std::min(maxA, maxB) - std::max(minA, minB);
        if (overlap <= 0.f) return false;

        if (overlap < minOverlap) {
            minOverlap = overlap;
            smallestAxis = axis;
        }
        return true;
    };

    for (size_t i = 0; i < vertsA.size(); i++) {
        sf::Vector2f edge = vertsA[(i + 1) % vertsA.size()] - vertsA[i];
        sf::Vector2f axis = {-edge.y, edge.x};
        float len = std::sqrt(axis.x * axis.x + axis.y * axis.y);
        if (len > 1e-6f) {
            axis = {axis.x / len, axis.y / len};
            if (!testAxis(axis)) return result;
        }
    }

    for (size_t i = 0; i < vertsB.size(); i++) {
        sf::Vector2f edge = vertsB[(i + 1) % vertsB.size()] - vertsB[i];
        sf::Vector2f axis = {-edge.y, edge.x};
        float len = std::sqrt(axis.x * axis.x + axis.y * axis.y);
        if (len > 1e-6f) {
            axis = {axis.x / len, axis.y / len};
            if (!testAxis(axis)) return result;
        }
    }

    sf::Vector2f dir = centerB - centerA;
    if (dir.x * smallestAxis.x + dir.y * smallestAxis.y < 0.f) {
        smallestAxis = -smallestAxis;
    }

    result.collided = true;
    result.penetration = minOverlap;
    result.normal = smallestAxis;
    result.contactPoint = (centerA + centerB) * 0.5f;

    return result;
}

CollisionResult CollisionSystem::collideLineLine(const CollisionShapeData& a, const sf::Transform& ta,
                                                  const CollisionShapeData& b, const sf::Transform& tb) {
    CollisionResult result;

    sf::Vector2f a1 = ta.transformPoint(a.start);
    sf::Vector2f a2 = ta.transformPoint(a.end);
    sf::Vector2f b1 = tb.transformPoint(b.start);
    sf::Vector2f b2 = tb.transformPoint(b.end);

    sf::Vector2f hitPt;
    if (segmentsIntersect(a1, a2, b1, b2, hitPt)) {
        result.collided = true;
        result.contactPoint = hitPt;
        sf::Vector2f lineDir = a2 - a1;
        result.normal = {-lineDir.y, lineDir.x};
        float len = std::sqrt(result.normal.x * result.normal.x + result.normal.y * result.normal.y);
        if (len > 0.f) result.normal = {result.normal.x / len, result.normal.y / len};
    }

    return result;
}

CollisionResult CollisionSystem::collidePolygonCircle(const std::vector<sf::Vector2f>& polyVerts,
                                                       const sf::Vector2f& circleCenter, float radius) {
    CollisionResult result;
    if (polyVerts.size() < 3) return result;

    float minDistSq = std::numeric_limits<float>::max();
    sf::Vector2f bestClosest;
    sf::Vector2f polyCenter{0.f, 0.f};

    for (size_t i = 0; i < polyVerts.size(); ++i) {
        polyCenter += polyVerts[i];
        sf::Vector2f cp = closestPointOnSegment(circleCenter, polyVerts[i], polyVerts[(i + 1) % polyVerts.size()]);
        sf::Vector2f diff = circleCenter - cp;
        float dSq = diff.x * diff.x + diff.y * diff.y;
        if (dSq < minDistSq) {
            minDistSq = dSq;
            bestClosest = cp;
        }
    }
    polyCenter /= static_cast<float>(polyVerts.size());

    float dist = std::sqrt(minDistSq);
    bool inside = pointInPolygon(circleCenter, polyVerts);

    if (inside || dist < radius) {
        result.collided = true;
        result.contactPoint = bestClosest;
        if (inside) {
            result.penetration = radius + dist;
            sf::Vector2f diff = bestClosest - polyCenter;
            float dLen = std::sqrt(diff.x * diff.x + diff.y * diff.y);
            result.normal = (dLen > 1e-6f) ? sf::Vector2f(diff.x / dLen, diff.y / dLen) : sf::Vector2f(1.f, 0.f);
        } else {
            result.penetration = radius - dist;
            if (dist > 1e-6f) {
                result.normal = (circleCenter - bestClosest) / dist;
            } else {
                sf::Vector2f diff = circleCenter - polyCenter;
                float dLen = std::sqrt(diff.x * diff.x + diff.y * diff.y);
                result.normal = (dLen > 1e-6f) ? sf::Vector2f(diff.x / dLen, diff.y / dLen) : sf::Vector2f(1.f, 0.f);
            }
        }
        result.overlap = {result.penetration, result.penetration};
    }

    return result;
}

CollisionResult CollisionSystem::collideCircleCapsule(const sf::Vector2f& circleCenter, float circleRadius,
                                                       const CollisionShapeData& capsule, const sf::Transform& tcap) {
    CollisionResult result;
    float halfSeg = std::max(0.f, capsule.capsuleHeight / 2.f - capsule.capsuleRadius);
    sf::Vector2f capTop = tcap.transformPoint({0.f, -halfSeg});
    sf::Vector2f capBottom = tcap.transformPoint({0.f, halfSeg});

    sf::Vector2f closest = closestPointOnSegment(circleCenter, capTop, capBottom);
    sf::Vector2f diff = closest - circleCenter;
    float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y);
    float radiusSum = circleRadius + capsule.capsuleRadius;

    if (dist < radiusSum) {
        result.collided = true;
        result.penetration = radiusSum - dist;
        result.overlap = {result.penetration, result.penetration};
        result.normal = (dist > 1e-6f) ? (diff / dist) : sf::Vector2f(1.f, 0.f);
        result.contactPoint = circleCenter + result.normal * circleRadius;
    }
    return result;
}

CollisionResult CollisionSystem::collidePolygonCapsule(const std::vector<sf::Vector2f>& polyVerts,
                                                        const CollisionShapeData& capsule, const sf::Transform& tcap) {
    CollisionResult result;
    if (polyVerts.size() < 3) return result;

    float halfSeg = std::max(0.f, capsule.capsuleHeight / 2.f - capsule.capsuleRadius);
    sf::Vector2f capTop = tcap.transformPoint({0.f, -halfSeg});
    sf::Vector2f capBottom = tcap.transformPoint({0.f, halfSeg});

    float minDistSq = std::numeric_limits<float>::max();
    sf::Vector2f bestCap, bestEdge;
    sf::Vector2f polyCenter{0.f, 0.f};

    for (size_t i = 0; i < polyVerts.size(); ++i) {
        polyCenter += polyVerts[i];
        sf::Vector2f cCap, cEdge;
        closestPointsBetweenSegments(capTop, capBottom, polyVerts[i], polyVerts[(i + 1) % polyVerts.size()], cCap, cEdge);
        sf::Vector2f diff = cCap - cEdge;
        float dSq = diff.x * diff.x + diff.y * diff.y;
        if (dSq < minDistSq) {
            minDistSq = dSq;
            bestCap = cCap;
            bestEdge = cEdge;
        }
    }
    polyCenter /= static_cast<float>(polyVerts.size());

    float dist = std::sqrt(minDistSq);
    bool inside = pointInPolygon(capTop, polyVerts) || pointInPolygon(capBottom, polyVerts);

    if (inside || dist < capsule.capsuleRadius) {
        result.collided = true;
        result.contactPoint = bestEdge;
        if (inside) {
            result.penetration = capsule.capsuleRadius + dist;
            sf::Vector2f diff = bestEdge - polyCenter;
            float dLen = std::sqrt(diff.x * diff.x + diff.y * diff.y);
            result.normal = (dLen > 1e-6f) ? (diff / dLen) : sf::Vector2f(1.f, 0.f);
        } else {
            result.penetration = capsule.capsuleRadius - dist;
            result.normal = (dist > 1e-6f) ? ((bestCap - bestEdge) / dist) : sf::Vector2f(1.f, 0.f);
        }
        result.overlap = {result.penetration, result.penetration};
    }

    return result;
}

CollisionResult CollisionSystem::collideLineCircle(const sf::Vector2f& l1, const sf::Vector2f& l2,
                                                    const sf::Vector2f& center, float radius) {
    CollisionResult result;
    sf::Vector2f cp = closestPointOnSegment(center, l1, l2);
    sf::Vector2f diff = center - cp;
    float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y);
    if (dist < radius) {
        result.collided = true;
        result.penetration = radius - dist;
        result.overlap = {result.penetration, result.penetration};
        result.normal = (dist > 1e-6f) ? (diff / dist) : sf::Vector2f(0.f, -1.f);
        result.contactPoint = cp;
    }
    return result;
}

CollisionResult CollisionSystem::collideLinePolygon(const sf::Vector2f& l1, const sf::Vector2f& l2,
                                                     const std::vector<sf::Vector2f>& polyVerts) {
    CollisionResult result;
    if (polyVerts.size() < 3) return result;

    for (size_t i = 0; i < polyVerts.size(); ++i) {
        sf::Vector2f hitPt;
        if (segmentsIntersect(l1, l2, polyVerts[i], polyVerts[(i + 1) % polyVerts.size()], hitPt)) {
            result.collided = true;
            result.contactPoint = hitPt;
            sf::Vector2f edge = polyVerts[(i + 1) % polyVerts.size()] - polyVerts[i];
            float len = std::sqrt(edge.x * edge.x + edge.y * edge.y);
            result.normal = (len > 1e-6f) ? sf::Vector2f(-edge.y / len, edge.x / len) : sf::Vector2f(0.f, -1.f);
            return result;
        }
    }

    if (pointInPolygon(l1, polyVerts) || pointInPolygon(l2, polyVerts)) {
        result.collided = true;
        result.contactPoint = pointInPolygon(l1, polyVerts) ? l1 : l2;
        result.normal = {0.f, -1.f};
    }

    return result;
}

CollisionResult CollisionSystem::collidePointShape(const sf::Vector2f& pt, const Collider& target) {
    CollisionResult result;
    sf::Transform t = getTransform(target);

    switch (target.shape.type) {
        case CollisionShape::Box:
        case CollisionShape::Polygon: {
            auto verts = getWorldPolygon(target.shape, t);
            if (pointInPolygon(pt, verts)) {
                result.collided = true;
                result.contactPoint = pt;
                result.normal = {0.f, -1.f};
            }
            break;
        }
        case CollisionShape::Circle: {
            sf::Vector2f center = t.transformPoint({0.f, 0.f});
            sf::Vector2f diff = center - pt;
            float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y);
            if (dist <= target.shape.radius) {
                result.collided = true;
                result.penetration = target.shape.radius - dist;
                result.contactPoint = pt;
                result.normal = (dist > 1e-6f) ? (diff / dist) : sf::Vector2f(1.f, 0.f);
            }
            break;
        }
        case CollisionShape::Capsule: {
            float halfSeg = std::max(0.f, target.shape.capsuleHeight / 2.f - target.shape.capsuleRadius);
            sf::Vector2f capTop = t.transformPoint({0.f, -halfSeg});
            sf::Vector2f capBottom = t.transformPoint({0.f, halfSeg});
            sf::Vector2f cp = closestPointOnSegment(pt, capTop, capBottom);
            sf::Vector2f diff = cp - pt;
            float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y);
            if (dist <= target.shape.capsuleRadius) {
                result.collided = true;
                result.penetration = target.shape.capsuleRadius - dist;
                result.contactPoint = pt;
                result.normal = (dist > 1e-6f) ? (diff / dist) : sf::Vector2f(1.f, 0.f);
            }
            break;
        }
        case CollisionShape::Line: {
            sf::Vector2f l1 = t.transformPoint(target.shape.start);
            sf::Vector2f l2 = t.transformPoint(target.shape.end);
            sf::Vector2f cp = closestPointOnSegment(pt, l1, l2);
            sf::Vector2f diff = cp - pt;
            if (diff.x * diff.x + diff.y * diff.y <= 1.f) {
                result.collided = true;
                result.contactPoint = cp;
                result.normal = {0.f, -1.f};
            }
            break;
        }
        case CollisionShape::Point: {
            sf::Vector2f other = t.transformPoint({0.f, 0.f});
            sf::Vector2f diff = other - pt;
            if (diff.x * diff.x + diff.y * diff.y <= 1.f) {
                result.collided = true;
                result.contactPoint = pt;
                result.normal = {1.f, 0.f};
            }
            break;
        }
    }
    return result;
}

// =========================================================
// CHECK COLLISION PRINCIPALE (TOUTES PAIRES DE FORMES)
// =========================================================

CollisionResult CollisionSystem::checkCollision(const Collider& a, const Collider& b) {
    if (!shouldCollide(a, b)) return CollisionResult();
    return checkShapes(a, b);
}

CollisionResult CollisionSystem::checkShapes(const Collider& a, const Collider& b) {
    sf::Transform ta = getTransform(a);
    sf::Transform tb = getTransform(b);
    auto typeA = a.shape.type;
    auto typeB = b.shape.type;

    // Point vs Any
    if (typeA == CollisionShape::Point) {
        return collidePointShape(ta.transformPoint({0.f, 0.f}), b);
    }
    if (typeB == CollisionShape::Point) {
        CollisionResult res = collidePointShape(tb.transformPoint({0.f, 0.f}), a);
        res.normal = -res.normal;
        return res;
    }

    // Box vs Box
    if (typeA == CollisionShape::Box && typeB == CollisionShape::Box) {
        return collideBoxBox(a.shape, ta, b.shape, tb);
    }

    // Circle vs Circle
    if (typeA == CollisionShape::Circle && typeB == CollisionShape::Circle) {
        return collideCircleCircle(a.shape, ta, b.shape, tb);
    }

    // Box vs Circle
    if (typeA == CollisionShape::Box && typeB == CollisionShape::Circle) {
        return collideBoxCircle(a.shape, ta, b.shape, tb);
    }
    if (typeA == CollisionShape::Circle && typeB == CollisionShape::Box) {
        CollisionResult res = collideBoxCircle(b.shape, tb, a.shape, ta);
        res.normal = -res.normal;
        return res;
    }

    // Polygon vs Circle
    if (typeA == CollisionShape::Polygon && typeB == CollisionShape::Circle) {
        return collidePolygonCircle(getWorldPolygon(a.shape, ta), tb.transformPoint({0.f, 0.f}), b.shape.radius);
    }
    if (typeA == CollisionShape::Circle && typeB == CollisionShape::Polygon) {
        CollisionResult res = collidePolygonCircle(getWorldPolygon(b.shape, tb), ta.transformPoint({0.f, 0.f}), a.shape.radius);
        res.normal = -res.normal;
        return res;
    }

    // Circle vs Capsule
    if (typeA == CollisionShape::Circle && typeB == CollisionShape::Capsule) {
        return collideCircleCapsule(ta.transformPoint({0.f, 0.f}), a.shape.radius, b.shape, tb);
    }
    if (typeA == CollisionShape::Capsule && typeB == CollisionShape::Circle) {
        CollisionResult res = collideCircleCapsule(tb.transformPoint({0.f, 0.f}), b.shape.radius, a.shape, ta);
        res.normal = -res.normal;
        return res;
    }

    // Capsule vs Capsule
    if (typeA == CollisionShape::Capsule && typeB == CollisionShape::Capsule) {
        return collideCapsuleCapsule(a.shape, ta, b.shape, tb);
    }

    // Box/Polygon vs Capsule
    if ((typeA == CollisionShape::Box || typeA == CollisionShape::Polygon) && typeB == CollisionShape::Capsule) {
        return collidePolygonCapsule(getWorldPolygon(a.shape, ta), b.shape, tb);
    }
    if (typeA == CollisionShape::Capsule && (typeB == CollisionShape::Box || typeB == CollisionShape::Polygon)) {
        CollisionResult res = collidePolygonCapsule(getWorldPolygon(b.shape, tb), a.shape, ta);
        res.normal = -res.normal;
        return res;
    }

    // Box vs Polygon / Polygon vs Polygon
    if ((typeA == CollisionShape::Box || typeA == CollisionShape::Polygon) &&
        (typeB == CollisionShape::Box || typeB == CollisionShape::Polygon)) {
        CollisionShapeData pa, pb;
        pa.type = CollisionShape::Polygon;
        pb.type = CollisionShape::Polygon;
        pa.vertices = getWorldPolygon(a.shape, ta);
        pb.vertices = getWorldPolygon(b.shape, tb);
        return collidePolygonPolygon(pa, sf::Transform::Identity, pb, sf::Transform::Identity);
    }

    // Line vs Line
    if (typeA == CollisionShape::Line && typeB == CollisionShape::Line) {
        return collideLineLine(a.shape, ta, b.shape, tb);
    }

    // Line vs Circle
    if (typeA == CollisionShape::Line && typeB == CollisionShape::Circle) {
        return collideLineCircle(ta.transformPoint(a.shape.start), ta.transformPoint(a.shape.end),
                                 tb.transformPoint({0.f, 0.f}), b.shape.radius);
    }
    if (typeA == CollisionShape::Circle && typeB == CollisionShape::Line) {
        CollisionResult res = collideLineCircle(tb.transformPoint(b.shape.start), tb.transformPoint(b.shape.end),
                                                ta.transformPoint({0.f, 0.f}), a.shape.radius);
        res.normal = -res.normal;
        return res;
    }

    // Line vs Box/Polygon
    if (typeA == CollisionShape::Line && (typeB == CollisionShape::Box || typeB == CollisionShape::Polygon)) {
        return collideLinePolygon(ta.transformPoint(a.shape.start), ta.transformPoint(a.shape.end),
                                  getWorldPolygon(b.shape, tb));
    }
    if ((typeA == CollisionShape::Box || typeA == CollisionShape::Polygon) && typeB == CollisionShape::Line) {
        CollisionResult res = collideLinePolygon(tb.transformPoint(b.shape.start), tb.transformPoint(b.shape.end),
                                                 getWorldPolygon(a.shape, ta));
        res.normal = -res.normal;
        return res;
    }

    // Line vs Capsule
    if (typeA == CollisionShape::Line && typeB == CollisionShape::Capsule) {
        float halfSeg = std::max(0.f, b.shape.capsuleHeight / 2.f - b.shape.capsuleRadius);
        sf::Vector2f cLine, cCap;
        closestPointsBetweenSegments(ta.transformPoint(a.shape.start), ta.transformPoint(a.shape.end),
                                     tb.transformPoint({0.f, -halfSeg}), tb.transformPoint({0.f, halfSeg}),
                                     cLine, cCap);
        sf::Vector2f diff = cCap - cLine;
        float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y);
        CollisionResult res;
        if (dist < b.shape.capsuleRadius) {
            res.collided = true;
            res.penetration = b.shape.capsuleRadius - dist;
            res.contactPoint = cLine;
            res.normal = (dist > 1e-6f) ? (diff / dist) : sf::Vector2f(1.f, 0.f);
        }
        return res;
    }
    if (typeA == CollisionShape::Capsule && typeB == CollisionShape::Line) {
        float halfSeg = std::max(0.f, a.shape.capsuleHeight / 2.f - a.shape.capsuleRadius);
        sf::Vector2f cCap, cLine;
        closestPointsBetweenSegments(ta.transformPoint({0.f, -halfSeg}), ta.transformPoint({0.f, halfSeg}),
                                     tb.transformPoint(b.shape.start), tb.transformPoint(b.shape.end),
                                     cCap, cLine);
        sf::Vector2f diff = cLine - cCap;
        float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y);
        CollisionResult res;
        if (dist < a.shape.capsuleRadius) {
            res.collided = true;
            res.penetration = a.shape.capsuleRadius - dist;
            res.contactPoint = cLine;
            res.normal = (dist > 1e-6f) ? (diff / dist) : sf::Vector2f(1.f, 0.f);
        }
        return res;
    }

    return CollisionResult();
}

// =========================================================
// CRÉATION DE COLLIDERS
// =========================================================

Collider* CollisionSystem::addBox(const std::string& tag, const sf::Vector2f& size,
                                   const sf::Vector2f& offset, BodyType type) {
    if (hasCollider(tag)) removeCollider(tag);

    auto collider = std::make_unique<Collider>();
    collider->tag = tag;
    collider->shape.type = CollisionShape::Box;
    collider->shape.size = size;
    collider->shape.offset = offset;
    collider->bodyType = type;
    collider->isTrigger = (type == BodyType::Trigger);
    collider->bounds = sf::FloatRect({offset.x - size.x / 2.f, offset.y - size.y / 2.f}, size);

    Collider* ptr = collider.get();
    m_colliders[tag] = std::move(collider);
    if (m_quadtree) m_quadtree->insert(ptr);
    return ptr;
}

Collider* CollisionSystem::addCircle(const std::string& tag, float radius,
                                      const sf::Vector2f& offset, BodyType type) {
    if (hasCollider(tag)) removeCollider(tag);

    auto collider = std::make_unique<Collider>();
    collider->tag = tag;
    collider->shape.type = CollisionShape::Circle;
    collider->shape.radius = radius;
    collider->shape.offset = offset;
    collider->bodyType = type;
    collider->isTrigger = (type == BodyType::Trigger);
    collider->bounds = sf::FloatRect({offset.x - radius, offset.y - radius}, {radius * 2.f, radius * 2.f});

    Collider* ptr = collider.get();
    m_colliders[tag] = std::move(collider);
    if (m_quadtree) m_quadtree->insert(ptr);
    return ptr;
}

Collider* CollisionSystem::addCapsule(const std::string& tag, float radius, float height,
                                       const sf::Vector2f& offset, BodyType type) {
    if (hasCollider(tag)) removeCollider(tag);

    auto collider = std::make_unique<Collider>();
    collider->tag = tag;
    collider->shape.type = CollisionShape::Capsule;
    collider->shape.capsuleRadius = radius;
    collider->shape.capsuleHeight = height;
    collider->shape.offset = offset;
    collider->bodyType = type;
    collider->isTrigger = (type == BodyType::Trigger);
    collider->bounds = sf::FloatRect({offset.x - radius, offset.y - height / 2.f}, {radius * 2.f, height});

    Collider* ptr = collider.get();
    m_colliders[tag] = std::move(collider);
    if (m_quadtree) m_quadtree->insert(ptr);
    return ptr;
}

Collider* CollisionSystem::addPolygon(const std::string& tag, const std::vector<sf::Vector2f>& vertices,
                                       const sf::Vector2f& offset, BodyType type) {
    if (hasCollider(tag)) removeCollider(tag);

    auto collider = std::make_unique<Collider>();
    collider->tag = tag;
    collider->shape.type = CollisionShape::Polygon;
    collider->shape.vertices = vertices;
    collider->shape.offset = offset;
    collider->bodyType = type;
    collider->isTrigger = (type == BodyType::Trigger);

    if (!vertices.empty()) {
        float minX = std::numeric_limits<float>::max();
        float minY = std::numeric_limits<float>::max();
        float maxX = -std::numeric_limits<float>::max();
        float maxY = -std::numeric_limits<float>::max();
        for (const auto& v : vertices) {
            minX = std::min(minX, v.x + offset.x);
            minY = std::min(minY, v.y + offset.y);
            maxX = std::max(maxX, v.x + offset.x);
            maxY = std::max(maxY, v.y + offset.y);
        }
        collider->bounds = sf::FloatRect({minX, minY}, {maxX - minX, maxY - minY});
    } else {
        collider->bounds = sf::FloatRect(offset, {0.f, 0.f});
    }

    Collider* ptr = collider.get();
    m_colliders[tag] = std::move(collider);
    if (m_quadtree) m_quadtree->insert(ptr);
    return ptr;
}

Collider* CollisionSystem::addLine(const std::string& tag, const sf::Vector2f& start, const sf::Vector2f& end,
                                    BodyType type) {
    if (hasCollider(tag)) removeCollider(tag);

    auto collider = std::make_unique<Collider>();
    collider->tag = tag;
    collider->shape.type = CollisionShape::Line;
    collider->shape.start = start;
    collider->shape.end = end;
    collider->bodyType = type;
    collider->isTrigger = (type == BodyType::Trigger);
    collider->bounds = sf::FloatRect({
        std::min(start.x, end.x),
        std::min(start.y, end.y)
    }, {
        std::max(1.f, std::abs(end.x - start.x)),
        std::max(1.f, std::abs(end.y - start.y))
    });

    Collider* ptr = collider.get();
    m_colliders[tag] = std::move(collider);
    if (m_quadtree) m_quadtree->insert(ptr);
    return ptr;
}

Collider* CollisionSystem::addPoint(const std::string& tag, const sf::Vector2f& point,
                                     BodyType type) {
    if (hasCollider(tag)) removeCollider(tag);

    auto collider = std::make_unique<Collider>();
    collider->tag = tag;
    collider->shape.type = CollisionShape::Point;
    collider->shape.point = point;
    collider->shape.offset = point;
    collider->bodyType = type;
    collider->isTrigger = (type == BodyType::Trigger);
    collider->bounds = sf::FloatRect({point.x - 1.f, point.y - 1.f}, {2.f, 2.f});

    Collider* ptr = collider.get();
    m_colliders[tag] = std::move(collider);
    if (m_quadtree) m_quadtree->insert(ptr);
    return ptr;
}

// =========================================================
// GESTION DES COLLIDERS
// =========================================================

void CollisionSystem::removeCollider(const std::string& tagRef) {
    const std::string tag = tagRef;   // copie : tagRef peut pointer dans le collider qu'on détruit
    auto it = m_colliders.find(tag);
    if (it == m_colliders.end()) return;

    std::unique_ptr<Collider> owned = std::move(it->second);
    m_colliders.erase(it);
    owned->pendingRemoval = true;
    if (m_quadtree) m_quadtree->remove(owned.get());
    m_activeContacts.erase(tag);
    for (auto& pair : m_activeContacts) {
        pair.second.erase(tag);
    }
    // Retiré depuis un callback de update() : le collider (et le std::function en cours d'exécution)
    // doit rester en mémoire jusqu'à la fin de la frame. Avant : destruction immédiate = crash.
    if (m_updating) m_graveyard.push_back(std::move(owned));
}

Collider* CollisionSystem::getCollider(const std::string& tag) {
    auto it = m_colliders.find(tag);
    return it != m_colliders.end() ? it->second.get() : nullptr;
}

bool CollisionSystem::hasCollider(const std::string& tag) const {
    return m_colliders.find(tag) != m_colliders.end();
}

void CollisionSystem::clear() {
    if (m_quadtree) m_quadtree->clear();
    for (auto& pair : m_colliders) {
        pair.second->pendingRemoval = true;
        if (m_updating) m_graveyard.push_back(std::move(pair.second));
    }
    m_colliders.clear();
    m_activeContacts.clear();
    if (m_updating) m_contactsClearRequested = true;   // update() parcourt encore cette liste
    else m_contactsThisFrame.clear();
}

// =========================================================
// MISE À JOUR
// =========================================================

void CollisionSystem::updateCollider(const std::string& tag, const sf::Vector2f& position, float rotation) {
    auto it = m_colliders.find(tag);
    if (it == m_colliders.end()) return;
    applyTransform(*it->second, position, rotation);
}

void CollisionSystem::applyTransform(Collider& colliderRef, const sf::Vector2f& position, float rotation) {
    Collider* collider = &colliderRef;
    collider->shape.offset = position;
    collider->shape.rotation = rotation;

    if (collider->shape.type == CollisionShape::Box) {
        if (std::abs(rotation) > 1e-3f) {
            auto verts = getWorldPolygon(collider->shape, getTransform(*collider));
            float minX = verts[0].x, maxX = verts[0].x;
            float minY = verts[0].y, maxY = verts[0].y;
            for (const auto& v : verts) {
                minX = std::min(minX, v.x);
                minY = std::min(minY, v.y);
                maxX = std::max(maxX, v.x);
                maxY = std::max(maxY, v.y);
            }
            collider->bounds = sf::FloatRect({minX, minY}, {maxX - minX, maxY - minY});
        } else {
            collider->bounds = sf::FloatRect({
                position.x - collider->shape.size.x / 2.f,
                position.y - collider->shape.size.y / 2.f
            }, collider->shape.size);
        }
    } else if (collider->shape.type == CollisionShape::Circle) {
        float r = collider->shape.radius;
        collider->bounds = sf::FloatRect({position.x - r, position.y - r}, {r * 2.f, r * 2.f});
    } else if (collider->shape.type == CollisionShape::Capsule) {
        // Rectangle englobant de la capsule APRÈS rotation (avant : la rotation était ignorée)
        float r = collider->shape.capsuleRadius;
        float halfSeg = std::max(0.f, collider->shape.capsuleHeight / 2.f - r);
        sf::Transform t = getTransform(*collider);
        sf::Vector2f p1 = t.transformPoint({0.f, -halfSeg});
        sf::Vector2f p2 = t.transformPoint({0.f, halfSeg});
        float minX = std::min(p1.x, p2.x) - r, maxX = std::max(p1.x, p2.x) + r;
        float minY = std::min(p1.y, p2.y) - r, maxY = std::max(p1.y, p2.y) + r;
        collider->bounds = sf::FloatRect({minX, minY}, {maxX - minX, maxY - minY});
    } else if (collider->shape.type == CollisionShape::Line) {
        // Avant : le rectangle englobant d'une ligne n'était jamais mis à jour quand elle bougeait
        sf::Transform t = getTransform(*collider);
        sf::Vector2f p1 = t.transformPoint(collider->shape.start);
        sf::Vector2f p2 = t.transformPoint(collider->shape.end);
        collider->bounds = sf::FloatRect({std::min(p1.x, p2.x), std::min(p1.y, p2.y)},
                                         {std::max(1.f, std::abs(p2.x - p1.x)), std::max(1.f, std::abs(p2.y - p1.y))});
    } else if (collider->shape.type == CollisionShape::Polygon && !collider->shape.vertices.empty()) {
        auto verts = getWorldPolygon(collider->shape, getTransform(*collider));
        float minX = std::numeric_limits<float>::max();
        float minY = std::numeric_limits<float>::max();
        float maxX = -std::numeric_limits<float>::max();
        float maxY = -std::numeric_limits<float>::max();
        for (const auto& tv : verts) {
            minX = std::min(minX, tv.x);
            minY = std::min(minY, tv.y);
            maxX = std::max(maxX, tv.x);
            maxY = std::max(maxY, tv.y);
        }
        collider->bounds = sf::FloatRect({minX, minY}, {maxX - minX, maxY - minY});
    } else if (collider->shape.type == CollisionShape::Point) {
        collider->shape.point = position;
        collider->bounds = sf::FloatRect({position.x - 1.f, position.y - 1.f}, {2.f, 2.f});
    }

    if (m_quadtree) m_quadtree->update(collider);
}

void CollisionSystem::setVelocity(const std::string& tag, const sf::Vector2f& velocity) {
    auto it = m_colliders.find(tag);
    if (it != m_colliders.end()) {
        it->second->velocity = velocity;
    }
}

void CollisionSystem::applyForce(const std::string& tag, const sf::Vector2f& force) {
    auto it = m_colliders.find(tag);
    if (it != m_colliders.end() && it->second->bodyType == BodyType::Dynamic && it->second->mass > 0.f) {
        it->second->acceleration += force / it->second->mass;
    }
}

void CollisionSystem::applyImpulse(const std::string& tag, const sf::Vector2f& impulse) {
    auto it = m_colliders.find(tag);
    if (it != m_colliders.end() && it->second->bodyType == BodyType::Dynamic && it->second->mass > 0.f) {
        it->second->velocity += impulse / it->second->mass;
    }
}

bool CollisionSystem::pushOut(Collider& c, sf::Vector2f& lastNormal, std::vector<std::string>* hits, bool includeDynamic,
                              sf::Vector2f* velocity) {
    bool any = false;
    for (int iter = 0; iter < 8; ++iter) {
        std::vector<Collider*> candidates;
        if (m_useQuadtree && m_quadtree) {
            candidates = m_quadtree->query(c.bounds);
        } else {
            for (auto& pair : m_colliders) candidates.push_back(pair.second.get());
        }

        bool moved = false;
        for (Collider* o : candidates) {
            if (o == &c || o->pendingRemoval || o->isTrigger || o->bodyType == BodyType::Trigger) continue;
            if (o->bodyType == BodyType::Dynamic && !includeDynamic) continue;
            if (!shouldCollide(c, *o)) continue;

            CollisionResult r = checkShapes(c, *o);
            if (!r.collided || r.penetration <= 1e-4f) continue;

            float len = std::sqrt(r.normal.x * r.normal.x + r.normal.y * r.normal.y);
            if (len < 1e-6f) continue;
            sf::Vector2f n = r.normal / len;

            // On ne se fie pas au sens de la normale renvoyée par chaque forme : on la fait
            // pointer de c vers l'obstacle (selon leurs centres), puis on recule dans l'autre sens.
            sf::Vector2f cc = c.bounds.position + c.bounds.size * 0.5f;
            sf::Vector2f oc = o->bounds.position + o->bounds.size * 0.5f;
            if (n.x * (oc.x - cc.x) + n.y * (oc.y - cc.y) < 0.f) n = -n;

            const float skin = 0.01f;   // petit jeu pour ne pas rester collé
            applyTransform(c, c.shape.offset - n * (r.penetration + skin), c.shape.rotation);
            lastNormal = -n;
            if (velocity) {
                // n pointe vers l'obstacle : on retire la part de vitesse qui rentre dedans, à CHAQUE contact
                // (sol ET mur dans la même frame). Avant : seule la dernière normale était prise en compte.
                float vn = velocity->x * n.x + velocity->y * n.y;
                if (vn > 0.f) *velocity -= n * (vn * (1.f + std::max(0.f, c.restitution)));
            }
            if (hits) hits->push_back(o->tag);
            moved = true;
            any = true;
            break;   // la boîte englobante a changé : on re-demande les candidats
        }
        if (!moved) break;
    }
    return any;
}

MoveResult CollisionSystem::moveAndSlide(const std::string& tag, const sf::Vector2f& delta, bool includeDynamic) {
    MoveResult res;
    auto it = m_colliders.find(tag);
    if (it == m_colliders.end()) return res;
    Collider& c = *it->second;
    res.position = c.shape.offset;

    float dist = std::sqrt(delta.x * delta.x + delta.y * delta.y);
    float minDim = std::max(1.f, std::min(c.bounds.size.x, c.bounds.size.y)) * 0.5f;
    // Pas <= moitié de la plus petite dimension du collider : il chevauche forcément tout mur qu'il croise.
    int steps = std::max(1, std::min(4096, static_cast<int>(std::ceil(dist / minDim))));
    sf::Vector2f step = delta / static_cast<float>(steps);

    for (int s = 0; s < steps; ++s) {
        applyTransform(c, c.shape.offset + step, c.shape.rotation);
        sf::Vector2f n;
        if (pushOut(c, n, &res.hits, includeDynamic)) {
            res.collided = true;
            res.normal = n;
        }
    }

    std::sort(res.hits.begin(), res.hits.end());
    res.hits.erase(std::unique(res.hits.begin(), res.hits.end()), res.hits.end());
    res.position = c.shape.offset;
    return res;
}

bool CollisionSystem::depenetrate(const std::string& tag, bool includeDynamic) {
    auto it = m_colliders.find(tag);
    if (it == m_colliders.end()) return false;
    sf::Vector2f n;
    return pushOut(*it->second, n, nullptr, includeDynamic);
}

bool CollisionSystem::claimStepOwnership(const void* owner) {
    if (!owner) return false;
    std::lock_guard<std::mutex> lock(m_stepMutex);
    if (m_stepOwner && m_stepOwner != owner) return false;
    m_stepOwner = owner;
    return true;
}

void CollisionSystem::releaseStepOwnership(const void* owner) {
    std::lock_guard<std::mutex> lock(m_stepMutex);
    if (m_stepOwner == owner) m_stepOwner = nullptr;
}

void CollisionSystem::update(float dt) {
    updateInternal(dt, nullptr);
}

bool CollisionSystem::updateOwned(float dt, const void* owner) {
    return updateInternal(dt, owner);
}

bool CollisionSystem::updateInternal(float dt, const void* owner) {
    std::unique_lock<std::mutex> stepLock(m_stepMutex, std::try_to_lock);
    if (!stepLock.owns_lock()) {
        std::cerr << "CollisionSystem::update ignored: another step is in progress\n";
        return false;
    }
    if (m_stepOwner && m_stepOwner != owner) {
        std::cerr << "CollisionSystem::update ignored: step ownership belongs to another caller\n";
        return false;
    }
    if (!std::isfinite(dt) || dt < 0.f) {
        std::cerr << "CollisionSystem::update ignored: invalid timestep\n";
        return false;
    }
    if (dt == 0.f) return true;

    struct UpdateScope {
        bool& flag;
        explicit UpdateScope(bool& f) : flag(f) { flag = true; }
        ~UpdateScope() { flag = false; }
    } scope(m_updating);

    // Copie de travail : un callback peut ajouter, retirer ou vider les colliders pendant la frame.
    // Les colliders retirés restent en mémoire (m_graveyard) jusqu'à la fin de update().
    std::vector<Collider*> snapshot;
    snapshot.reserve(m_colliders.size());
    for (auto& pair : m_colliders) snapshot.push_back(pair.second.get());

    for (Collider* c : snapshot) {
        if (c->bodyType == BodyType::Dynamic && c->enabled) {
            c->velocity += c->acceleration * dt;
            float damping = std::max(0.f, 1.f - c->friction * dt);
            c->velocity *= damping;
            c->acceleration = {0.f, 0.f};
            if (!m_resolveCollisions) {
                applyTransform(*c, c->shape.offset + c->velocity * dt, c->shape.rotation);
            } else {
                // Déplacement en petits pas (<= moitié de la plus petite dimension) : un corps rapide
                // ne traverse pas un sol fin. La vitesse est corrigée à chaque contact.
                float minDim = std::max(1.f, std::min(c->bounds.size.x, c->bounds.size.y)) * 0.5f;
                float dist = std::sqrt(c->velocity.x * c->velocity.x + c->velocity.y * c->velocity.y) * dt;
                int steps = std::max(1, std::min(256, static_cast<int>(std::ceil(dist / minDim))));
                for (int s = 0; s < steps; ++s) {
                    applyTransform(*c, c->shape.offset + c->velocity * (dt / static_cast<float>(steps)), c->shape.rotation);
                    sf::Vector2f n;
                    pushOut(*c, n, nullptr, false, &c->velocity);
                }
            }
        }
        c->previousContacts = c->currentContacts;
        c->justEntered = false;
        c->justExited = false;
    }

    m_contactsThisFrame = checkAllCollisions();
    m_activeContacts.clear();

    for (Collider* c : snapshot) {
        c->currentContacts.clear();
    }

    // Parcours d'une COPIE : un callback qui appelle clear() ne doit pas invalider la boucle.
    const std::vector<Contact> contacts = m_contactsThisFrame;
    for (const auto& contact : contacts) {
        auto itA = m_colliders.find(contact.tagA);
        auto itB = m_colliders.find(contact.tagB);
        if (itA != m_colliders.end() && itB != m_colliders.end()) {
            Collider* a = itA->second.get();
            Collider* b = itB->second.get();
            a->currentContacts.push_back(contact.tagB);
            b->currentContacts.push_back(contact.tagA);
            m_activeContacts[contact.tagA][contact.tagB] = contact;
            updateContactCallbacks(*a, *b, contact);
        }
    }

    for (Collider* c : snapshot) {
        if (c->pendingRemoval) continue;
        const std::vector<std::string> previous = c->previousContacts;   // copie : les callbacks tournent ici
        for (const auto& otherTag : previous) {
            if (std::find(c->currentContacts.begin(), c->currentContacts.end(), otherTag) == c->currentContacts.end()) {
                c->justExited = true;
                if (c->onCollisionExit) {
                    Contact exitContact;
                    exitContact.tagA = c->tag;
                    exitContact.tagB = otherTag;
                    c->onCollisionExit(exitContact);
                }
                if (c->pendingRemoval) break;   // le callback a retiré ce collider
                if (c->onTriggerExit) {
                    auto itOther = m_colliders.find(otherTag);
                    if (itOther != m_colliders.end() && (c->isTrigger || itOther->second->isTrigger)) {
                        c->onTriggerExit(otherTag);
                    }
                }
                if (c->pendingRemoval) break;
            }
        }
    }

    m_graveyard.clear();   // plus aucun callback en cours : on peut détruire pour de bon
    if (m_contactsClearRequested) {
        m_contactsThisFrame.clear();
        m_contactsClearRequested = false;
    }
    return true;
}

void CollisionSystem::updateContactCallbacks(Collider& a, Collider& b, const Contact& contact) {
    bool wasContact = std::find(a.previousContacts.begin(), a.previousContacts.end(), b.tag) != a.previousContacts.end();

    if (!wasContact) {
        a.justEntered = true;
        b.justEntered = true;

        if (a.onCollisionEnter) a.onCollisionEnter(contact);
        if (b.onCollisionEnter) b.onCollisionEnter(contact);
        if (m_onCollision) m_onCollision(contact);

        if (a.isTrigger || b.isTrigger) {
            if (m_onTrigger) m_onTrigger(a.tag, b.tag);
            if (a.onTriggerEnter && b.isTrigger) a.onTriggerEnter(b.tag);
            if (b.onTriggerEnter && a.isTrigger) b.onTriggerEnter(a.tag);
        }
    } else {
        if (a.onCollisionStay) a.onCollisionStay(contact);
        if (b.onCollisionStay) b.onCollisionStay(contact);
    }
}

// =========================================================
// COLLISION TESTS
// =========================================================

std::vector<Contact> CollisionSystem::checkAllCollisions() {
    std::vector<Contact> contacts;
    std::vector<Collider*> allColliders;
    allColliders.reserve(m_colliders.size());

    for (auto& pair : m_colliders) {
        allColliders.push_back(pair.second.get());
    }

    for (size_t i = 0; i < allColliders.size(); i++) {
        Collider* a = allColliders[i];
        if (!a->enabled) continue;

        std::vector<Collider*> candidates;
        if (m_useQuadtree && m_quadtree) {
            candidates = m_quadtree->query(a->bounds);
        } else {
            candidates = allColliders;
        }

        for (Collider* b : candidates) {
            if (a->tag >= b->tag) continue;

            CollisionResult result = checkCollision(*a, *b);
            if (result.collided) {
                Contact contact;
                contact.tagA = a->tag;
                contact.tagB = b->tag;
                contact.point = result.contactPoint;
                contact.normal = result.normal;
                contact.penetration = result.penetration;
                contact.userDataA = a->userData;
                contact.userDataB = b->userData;
                contacts.push_back(contact);
            }
        }
    }

    return contacts;
}

std::vector<Collider*> CollisionSystem::queryPoint(const sf::Vector2f& point, CollisionLayerMask layerMask) {
    std::vector<Collider*> results;
    for (auto& pair : m_colliders) {
        Collider* c = pair.second.get();
        if (!c->enabled || !hasLayer(c->layer, layerMask)) continue;
        if (collidePointShape(point, *c).collided) results.push_back(c);
    }
    return results;
}

std::vector<Collider*> CollisionSystem::queryRect(const sf::FloatRect& rect, CollisionLayerMask layerMask) {
    std::vector<Collider*> results;
    Collider rectCol;
    rectCol.tag = "__query_rect__";
    rectCol.shape.type = CollisionShape::Box;
    rectCol.shape.size = rect.size;
    rectCol.shape.offset = rect.position + rect.size * 0.5f;
    rectCol.bounds = rect;

    for (auto& pair : m_colliders) {
        Collider* c = pair.second.get();
        if (!c->enabled || !hasLayer(c->layer, layerMask)) continue;
        if (checkShapes(rectCol, *c).collided) results.push_back(c);
    }
    return results;
}

std::vector<Collider*> CollisionSystem::queryCircle(const sf::Vector2f& center, float radius, CollisionLayerMask layerMask) {
    std::vector<Collider*> results;
    Collider circleCol;
    circleCol.tag = "__query_circle__";
    circleCol.shape.type = CollisionShape::Circle;
    circleCol.shape.radius = radius;
    circleCol.shape.offset = center;
    circleCol.bounds = sf::FloatRect({center.x - radius, center.y - radius}, {radius * 2.f, radius * 2.f});

    for (auto& pair : m_colliders) {
        Collider* c = pair.second.get();
        if (!c->enabled || !hasLayer(c->layer, layerMask)) continue;
        if (checkShapes(circleCol, *c).collided) results.push_back(c);
    }
    return results;
}

// Raycast exact contre la forme du collider, en coordonnées monde.
bool CollisionSystem::raycastCollider(const Collider& c, const sf::Vector2f& origin, const sf::Vector2f& dirNorm,
                                      float maxDistance, float& outT, sf::Vector2f& outNormal, int& outEdge) const {
    const sf::Transform t = getTransform(c);

    bool hit = false;
    float bestT = std::numeric_limits<float>::max();
    sf::Vector2f bestN{0.f, 0.f};
    int bestEdge = -1;
    auto consider = [&](float tt, const sf::Vector2f& n, int edge) {
        if (tt >= 0.f && tt <= maxDistance && tt < bestT) {
            bestT = tt;
            bestN = n;
            bestEdge = edge;
            hit = true;
        }
    };

    float tt = 0.f;
    sf::Vector2f n;

    switch (c.shape.type) {
        case CollisionShape::Box:
        case CollisionShape::Polygon: {
            std::vector<sf::Vector2f> verts = getWorldPolygon(c.shape, t);
            if (verts.size() < 3) break;
            if (pointInPolygon(origin, verts)) {          // origine dans la forme : touche à t = 0
                consider(0.f, -dirNorm, -1);
                break;
            }
            for (size_t i = 0; i < verts.size(); ++i) {
                if (raySegment(origin, dirNorm, verts[i], verts[(i + 1) % verts.size()], tt, n)) {
                    consider(tt, n, static_cast<int>(i));
                }
            }
            break;
        }
        case CollisionShape::Circle: {
            if (rayCircle(origin, dirNorm, t.transformPoint({0.f, 0.f}), c.shape.radius, tt, n)) consider(tt, n, -1);
            break;
        }
        case CollisionShape::Capsule: {
            const float r = c.shape.capsuleRadius;
            const float halfSeg = std::max(0.f, c.shape.capsuleHeight / 2.f - r);
            const sf::Vector2f capA = t.transformPoint({0.f, -halfSeg});
            const sf::Vector2f capB = t.transformPoint({0.f, halfSeg});

            sf::Vector2f cp = closestPointOnSegment(origin, capA, capB);
            sf::Vector2f diff = origin - cp;
            if (diff.x * diff.x + diff.y * diff.y <= r * r) {   // origine dans la capsule
                consider(0.f, -dirNorm, -1);
                break;
            }
            if (rayCircle(origin, dirNorm, capA, r, tt, n)) consider(tt, n, -1);
            if (rayCircle(origin, dirNorm, capB, r, tt, n)) consider(tt, n, -1);
            if (halfSeg > 0.f) {
                sf::Vector2f axis = capB - capA;
                float len = std::sqrt(axis.x * axis.x + axis.y * axis.y);
                if (len > 1e-6f) {
                    axis /= len;
                    sf::Vector2f side = {-axis.y * r, axis.x * r};
                    if (raySegment(origin, dirNorm, capA + side, capB + side, tt, n)) consider(tt, n, -1);
                    if (raySegment(origin, dirNorm, capA - side, capB - side, tt, n)) consider(tt, n, -1);
                }
            }
            break;
        }
        case CollisionShape::Line: {
            if (raySegment(origin, dirNorm, t.transformPoint(c.shape.start), t.transformPoint(c.shape.end), tt, n)) {
                consider(tt, n, -1);
            }
            break;
        }
        case CollisionShape::Point: {
            if (rayCircle(origin, dirNorm, t.transformPoint({0.f, 0.f}), 1.f, tt, n)) consider(tt, n, -1);
            break;
        }
    }

    if (!hit) return false;
    outT = bestT;
    outNormal = bestN;
    outEdge = bestEdge;
    return true;
}

// =========================================================
// RAYCAST
// =========================================================

RaycastHit CollisionSystem::raycast(const sf::Vector2f& origin, const sf::Vector2f& direction,
                                      float maxDistance, CollisionLayerMask layerMask) {
    RaycastHit closest;
    closest.distance = maxDistance;

    float len = std::sqrt(direction.x * direction.x + direction.y * direction.y);
    if (len <= 1e-6f) return closest;
    sf::Vector2f dirNorm = {direction.x / len, direction.y / len};

    for (auto& pair : m_colliders) {
        Collider* c = pair.second.get();
        if (!c->enabled || !hasLayer(c->layer, layerMask)) continue;

        // Rejet rapide sur le rectangle englobant, puis test exact sur la vraie forme.
        // Avant : seul le rectangle englobant était testé (cercles, capsules, lignes et boîtes
        // tournées "touchaient" leurs coins vides ; la ligne de vue de l'IA était fausse).
        float tb = 0.f;
        sf::Vector2f nb;
        if (!intersectRayAABB(origin, dirNorm, maxDistance, c->bounds, tb, nb)) continue;

        float t = 0.f;
        sf::Vector2f normal;
        int edge = -1;
        if (raycastCollider(*c, origin, dirNorm, maxDistance, t, normal, edge)) {
            if (!closest.hit || t < closest.distance) {
                closest.hit = true;
                closest.distance = t;
                closest.point = origin + dirNorm * t;
                closest.normal = normal;
                closest.tag = c->tag;
                closest.userData = c->userData;
                closest.hitEdgeIndex = edge;
            }
        }
    }

    return closest;
}

std::vector<RaycastHit> CollisionSystem::raycastAll(const sf::Vector2f& origin, const sf::Vector2f& direction,
                                                     float maxDistance, CollisionLayerMask layerMask) {
    std::vector<RaycastHit> hits;

    float len = std::sqrt(direction.x * direction.x + direction.y * direction.y);
    if (len <= 1e-6f) return hits;
    sf::Vector2f dirNorm = {direction.x / len, direction.y / len};

    for (auto& pair : m_colliders) {
        Collider* c = pair.second.get();
        if (!c->enabled || !hasLayer(c->layer, layerMask)) continue;

        float tb = 0.f;
        sf::Vector2f nb;
        if (!intersectRayAABB(origin, dirNorm, maxDistance, c->bounds, tb, nb)) continue;

        float t = 0.f;
        sf::Vector2f normal;
        int edge = -1;
        if (raycastCollider(*c, origin, dirNorm, maxDistance, t, normal, edge)) {
            RaycastHit hit;
            hit.hit = true;
            hit.distance = t;
            hit.point = origin + dirNorm * t;
            hit.normal = normal;
            hit.tag = c->tag;
            hit.userData = c->userData;
            hit.hitEdgeIndex = edge;
            hits.push_back(hit);
        }
    }

    std::sort(hits.begin(), hits.end(), [](const RaycastHit& a, const RaycastHit& b) {
        return a.distance < b.distance;
    });

    return hits;
}

// =========================================================
// RENDU DEBUG
// =========================================================

void CollisionSystem::renderDebug(sf::RenderWindow& window) {
    if (!m_debugEnabled) return;

    for (auto& pair : m_colliders) {
        Collider* c = pair.second.get();
        if (!c->enabled) continue;
        sf::Color color = c->isTrigger ? sf::Color::Blue : m_debugColor;

        if (c->shape.type == CollisionShape::Box) {
            if (std::abs(c->shape.rotation) > 1e-3f) {
                auto verts = getWorldPolygon(c->shape, getTransform(*c));
                sf::VertexArray poly(sf::PrimitiveType::LineStrip, verts.size() + 1);
                for (size_t i = 0; i < verts.size(); ++i) {
                    poly[i].position = verts[i];
                    poly[i].color = color;
                }
                poly[verts.size()].position = verts[0];
                poly[verts.size()].color = color;
                window.draw(poly);
            } else {
                sf::RectangleShape rect(c->bounds.size);
                rect.setPosition(c->bounds.position);
                rect.setFillColor(sf::Color::Transparent);
                rect.setOutlineColor(color);
                rect.setOutlineThickness(1.f);
                window.draw(rect);
            }
        } else if (c->shape.type == CollisionShape::Circle) {
            sf::CircleShape circle(c->shape.radius);
            circle.setPosition(c->bounds.position);
            circle.setFillColor(sf::Color::Transparent);
            circle.setOutlineColor(color);
            circle.setOutlineThickness(1.f);
            window.draw(circle);
        } else if (c->shape.type == CollisionShape::Capsule) {
            float r = c->shape.capsuleRadius;
            float h = c->shape.capsuleHeight;
            sf::RectangleShape rect({r * 2.f, h});
            rect.setPosition(c->bounds.position);
            rect.setFillColor(sf::Color::Transparent);
            rect.setOutlineColor(color);
            rect.setOutlineThickness(1.f);
            window.draw(rect);

            sf::CircleShape top(r);
            top.setPosition(c->bounds.position);
            top.setFillColor(sf::Color::Transparent);
            top.setOutlineColor(color);
            top.setOutlineThickness(1.f);
            window.draw(top);

            sf::CircleShape bottom(r);
            bottom.setPosition({c->bounds.position.x, c->bounds.position.y + std::max(0.f, h - r * 2.f)});
            bottom.setFillColor(sf::Color::Transparent);
            bottom.setOutlineColor(color);
            bottom.setOutlineThickness(1.f);
            window.draw(bottom);
        } else if (c->shape.type == CollisionShape::Polygon && c->shape.vertices.size() >= 2) {
            auto verts = getWorldPolygon(c->shape, getTransform(*c));
            sf::VertexArray poly(sf::PrimitiveType::LineStrip, verts.size() + 1);
            for (size_t i = 0; i < verts.size(); ++i) {
                poly[i].position = verts[i];
                poly[i].color = color;
            }
            poly[verts.size()].position = verts[0];
            poly[verts.size()].color = color;
            window.draw(poly);
        } else if (c->shape.type == CollisionShape::Line) {
            sf::Transform t = getTransform(*c);
            sf::Vertex line[] = {
                sf::Vertex{t.transformPoint(c->shape.start), color},
                sf::Vertex{t.transformPoint(c->shape.end), color}
            };
            window.draw(line, 2, sf::PrimitiveType::Lines);
        } else if (c->shape.type == CollisionShape::Point) {
            sf::CircleShape pt(2.f);
            pt.setOrigin({2.f, 2.f});
            pt.setPosition(c->shape.point);
            pt.setFillColor(color);
            window.draw(pt);
        }
    }
}

void CollisionSystem::printStats() const {
    std::cout << "\n=== COLLISION SYSTEM STATS ===" << std::endl;
    std::cout << "Total Colliders: " << m_colliders.size() << std::endl;
    std::cout << "Active Contacts: " << m_activeContacts.size() << std::endl;
    std::cout << "Quadtree: " << (m_useQuadtree ? "Enabled" : "Disabled") << std::endl;
    std::cout << "Debug: " << (m_debugEnabled ? "Enabled" : "Disabled") << std::endl;
    std::cout << "==============================" << std::endl;
}

} // namespace Physics
} // namespace win