// win/Entity/EntityManager.cpp
#include <win/Entity/EntityManager.hpp>
#include <win/Graphics/MapLoader.hpp>
#include <win/Utils/Logger.hpp>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <random>
#include <chrono>
#include <thread>

namespace win {

// =========================================================
// CONSTRUCTEUR / DESTRUCTEUR
// =========================================================

EntityManager::EntityManager() {
    WIN_LOG_INFO("EntityManager created");
    m_worldBounds = sf::FloatRect({-10000, -10000}, {20000, 20000});
}

EntityManager::EntityManager(const EntityManagerConfig& config) : m_config(config) {
    WIN_LOG_INFO("EntityManager created with custom config");
    m_worldBounds = sf::FloatRect({-10000, -10000}, {20000, 20000});
    if (config.enableQuadtree) {
        enableQuadtree(true);
    }
}

EntityManager::~EntityManager() {
    clear();
    if (m_worldPhysics) m_worldPhysics->releaseStepOwnership(this);
    if (m_collisionSystem) m_collisionSystem->releaseStepOwnership(this);
    WIN_LOG_INFO("EntityManager destroyed");
}

// =========================================================
// CONFIGURATION
// =========================================================

void EntityManager::setConfig(const EntityManagerConfig& config) {
    m_config = config;
    if (config.enableQuadtree && !m_quadtree) {
        enableQuadtree(true);
    }
    WIN_LOG_INFO("EntityManager config updated");
}

bool EntityManager::setPhysicsBackend(Physics::PhysicsBackend backend,
                                      Physics::WorldPhysics* world,
                                      Physics::CollisionSystem* collisionSystem) {
    if (backend == Physics::PhysicsBackend::Auto) return false;
    if (backend == Physics::PhysicsBackend::WorldPhysics && !world) return false;
    if (backend == Physics::PhysicsBackend::CollisionSystem && !collisionSystem) return false;

    std::lock_guard<std::recursive_mutex> physicsLock(m_physicsStepMutex);
    std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex, std::defer_lock);
    if (m_config.threadSafe) lock.lock();
    if (m_physicsStepInProgress) return false;

    if (backend == m_physicsBackend &&
        (backend != Physics::PhysicsBackend::WorldPhysics || world == m_worldPhysics) &&
        (backend != Physics::PhysicsBackend::CollisionSystem ||
         collisionSystem == m_collisionSystem)) {
        return true;
    }

    const Physics::PhysicsBackend previousBackend = m_physicsBackend;
    Physics::WorldPhysics* previousWorld = m_worldPhysics;
    Physics::CollisionSystem* previousCollisionSystem = m_collisionSystem;
    if (backend == Physics::PhysicsBackend::WorldPhysics &&
        !world->claimStepOwnership(this)) {
        WIN_LOG_ERROR("WorldPhysics is already owned by another EntityManager");
        return false;
    }
    if (backend == Physics::PhysicsBackend::CollisionSystem &&
        !collisionSystem->claimStepOwnership(this)) {
        WIN_LOG_ERROR("CollisionSystem is already owned by another EntityManager");
        return false;
    }

    struct BackendSwitchScope {
        bool& flag;
        explicit BackendSwitchScope(bool& value) : flag(value) { flag = true; }
        ~BackendSwitchScope() { flag = false; }
    } switchScope(m_physicsStepInProgress);

    endAllContacts();
    processPendingRemovals();

    const auto unbindEntities = [this]() {
        for (auto& pair : m_entities) {
            if (pair.second->isWorldPhysicsBound()) pair.second->unbindWorldPhysics();
            if (pair.second->isCollisionSystemBound()) pair.second->unbindCollisionSystem();
        }
    };
    const auto bindEntities = [this]() {
        for (auto& pair : m_entities) {
            bool bound = true;
            if (m_physicsBackend == Physics::PhysicsBackend::WorldPhysics) {
                bound = pair.second->bindWorldPhysics(*m_worldPhysics);
            } else if (m_physicsBackend == Physics::PhysicsBackend::CollisionSystem) {
                bound = pair.second->bindCollisionSystem(*m_collisionSystem);
            }
            if (!bound) return false;
        }
        return true;
    };

    unbindEntities();
    m_physicsBackend = backend;
    m_worldPhysics = backend == Physics::PhysicsBackend::WorldPhysics ? world : nullptr;
    m_collisionSystem =
        backend == Physics::PhysicsBackend::CollisionSystem ? collisionSystem : nullptr;
    if (bindEntities()) {
        if (previousWorld && previousWorld != m_worldPhysics) {
            previousWorld->releaseStepOwnership(this);
        }
        if (previousCollisionSystem && previousCollisionSystem != m_collisionSystem) {
            previousCollisionSystem->releaseStepOwnership(this);
        }
        processPendingAdditions();
        return true;
    }

    unbindEntities();
    m_physicsBackend = previousBackend;
    m_worldPhysics = previousWorld;
    m_collisionSystem = previousCollisionSystem;
    if (!bindEntities()) {
        WIN_LOG_ERROR("EntityManager could not restore its previous physics backend");
        unbindEntities();
        m_physicsBackend = Physics::PhysicsBackend::Legacy;
        m_worldPhysics = nullptr;
        m_collisionSystem = nullptr;
        if (previousWorld) previousWorld->releaseStepOwnership(this);
        if (previousCollisionSystem) previousCollisionSystem->releaseStepOwnership(this);
        if (world) world->releaseStepOwnership(this);
        if (collisionSystem) collisionSystem->releaseStepOwnership(this);
        return false;
    }
    if (world && world != previousWorld) world->releaseStepOwnership(this);
    if (collisionSystem && collisionSystem != previousCollisionSystem) {
        collisionSystem->releaseStepOwnership(this);
    }
    processPendingAdditions();
    return false;
}

bool EntityManager::configureMapLoader(MapLoader& mapLoader) {
    std::lock_guard<std::recursive_mutex> physicsLock(m_physicsStepMutex);
    if (m_physicsBackend == Physics::PhysicsBackend::WorldPhysics) {
        return mapLoader.setPhysicsBackend(m_physicsBackend, m_worldPhysics, nullptr);
    }
    if (m_physicsBackend == Physics::PhysicsBackend::CollisionSystem) {
        return mapLoader.setPhysicsBackend(m_physicsBackend, nullptr, m_collisionSystem);
    }
    return mapLoader.setPhysicsBackend(Physics::PhysicsBackend::Legacy);
}

void EntityManager::setWorldBounds(const sf::FloatRect& bounds) {
    m_worldBounds = bounds;
    m_quadtreeDirty = true;
}

void EntityManager::enableQuadtree(bool enable) {
    if (enable && !m_quadtree) {
        m_quadtree = std::make_unique<QuadTreeNode>();
        m_quadtree->bounds = m_worldBounds;
        m_quadtreeDirty = true;
        WIN_LOG_INFO("Quadtree enabled");
    } else if (!enable && m_quadtree) {
        m_quadtree.reset();
        WIN_LOG_INFO("Quadtree disabled");
    }
    m_config.enableQuadtree = enable;
}

void EntityManager::enableYSort(bool enable) {
    m_config.enableYSort = enable;
    m_sortDirty = true;
}

// =========================================================
// GÉNÉRATION DE TAG UNIQUE
// =========================================================

std::string EntityManager::generateUniqueTag() {
    static int counter = 0;
    return "entity_" + std::to_string(++counter) + "_" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()
    );
}

// =========================================================
// CRÉATION D'ENTITÉS
// =========================================================

Entity& EntityManager::createEntity(const std::string& tag) {
    return createEntity<Entity>(tag);
}

Entity& EntityManager::createEntity(const std::string& tag, const sf::Vector2f& position) {
    auto& entity = createEntity<Entity>(tag);
    entity.setPosition(position);
    return entity;
}

Entity& EntityManager::createPlayer(const std::string& tag) {
    auto& entity = createEntity(tag);
    entity.setType(EntityType::Player);
    entity.addHealthComponent(100.f);
    entity.addManaComponent(100.f);
    entity.addCombatComponent();
    entity.addMovementComponent();
    entity.addPhysicsComponent();
    entity.addCollisionComponent();
    return entity;
}

Entity& EntityManager::createEnemy(const std::string& tag) {
    auto& entity = createEntity(tag);
    entity.setType(EntityType::Enemy);
    entity.addHealthComponent(50.f);
    entity.addCombatComponent();
    entity.addMovementComponent();
    entity.addPhysicsComponent();
    entity.addCollisionComponent();
    return entity;
}

Entity& EntityManager::createNPC(const std::string& tag) {
    auto& entity = createEntity(tag);
    entity.setType(EntityType::NPC);
    entity.addHealthComponent(50.f);
    entity.addMovementComponent();
    entity.addCollisionComponent();
    return entity;
}

Entity& EntityManager::createProjectile(const std::string& tag) {
    auto& entity = createEntity(tag);
    entity.setType(EntityType::Projectile);
    entity.addTimerComponent();
    entity.getTimer()->lifeTimer = 3.f;
    entity.addCollisionComponent();
    entity.setTrigger(true);
    return entity;
}

Entity& EntityManager::createItem(const std::string& tag) {
    auto& entity = createEntity(tag);
    entity.setType(EntityType::Item);
    entity.addTimerComponent();
    entity.getTimer()->lifeTimer = 10.f;
    entity.addCollisionComponent();
    entity.setTrigger(true);
    return entity;
}

// =========================================================
// AJOUT / SUPPRESSION
// =========================================================

// Détruit (ou met de côté si update() est en cours) une entité qui vient de quitter la map.
void EntityManager::retire(std::unique_ptr<Entity> entity) {
    if (!entity) return;
    if (m_updateInProgress) {
        // update() parcourt une liste de pointeurs : l'objet doit survivre jusqu'à la fin de la boucle.
        m_zombies.push_back(std::move(entity));
    }
    // sinon : le unique_ptr est détruit ici
}

void EntityManager::releaseZombies() {
    m_zombies.clear();
}

// Retire un pointeur de TOUS les index qui stockent des Entity* bruts.
// Sans cela, getGroup() / renderSorted() / processPendingAdditions() lisaient des entités détruites.
void EntityManager::detachFromIndexes(Entity* entity) {
    m_toAdd.erase(std::remove(m_toAdd.begin(), m_toAdd.end(), entity), m_toAdd.end());
    m_sorted.erase(std::remove(m_sorted.begin(), m_sorted.end(), entity), m_sorted.end());
    for (auto& g : m_groups) {
        g.second.erase(std::remove(g.second.begin(), g.second.end(), entity), g.second.end());
    }
    for (auto& g : m_tagsIndex) {
        g.second.erase(std::remove(g.second.begin(), g.second.end(), entity), g.second.end());
    }
}

// Retrait IMMÉDIAT d'une entité (callbacks + index). L'entité est sortie de la map AVANT les
// callbacks : un callback qui rappelle remove() ne peut donc pas la détruire deux fois.
void EntityManager::destroyNow(const std::string& tag) {
    auto it = m_entities.find(tag);
    if (it == m_entities.end()) return;

    std::unique_ptr<Entity> owned = std::move(it->second);
    Entity* entity = owned.get();
    m_entities.erase(it);
    m_idToTag.erase(entity->getUniqueId());
    detachFromIndexes(entity);
    m_sortDirty = true;
    m_quadtreeDirty = true;

    endContactsForEntity(entity);
    if (m_onEntityRemoved) m_onEntityRemoved(*entity);
    if (m_onEntityDestroyed) m_onEntityDestroyed(*entity);
    entity->onExit();

    retire(std::move(owned));
}

Entity& EntityManager::add(const std::string& tag, std::unique_ptr<Entity> entity) {
    std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex, std::defer_lock);
    if (m_config.threadSafe) lock.lock();

    entity->setTag(tag);
    if (entity->getName().empty()) {
        entity->setName(tag);
    }
    Entity& ref = *entity;

    const bool replacing = m_entities.find(tag) != m_entities.end();

    if (!replacing && m_entities.size() >= m_config.maxEntities) {
        WIN_LOG_WARNING("Max entities reached, cannot add: " + tag);
        // L'entité est refusée mais la référence renvoyée doit rester valide (avant : référence
        // vers un objet déjà détruit). On la garde de côté, hors de la map : elle n'est ni
        // mise à jour ni dessinée, et elle est détruite à la fin du prochain update().
        m_zombies.push_back(std::move(entity));
        return ref;
    }

    if (replacing) {
        // Avant : l'ancienne entité était détruite en silence (sans onExit, index périmés).
        WIN_LOG_WARNING("Entity tag already used, replacing the previous entity: " + tag);
        destroyNow(tag);
    }

    m_entities[tag] = std::move(entity);   // aucune itération sur m_entities n'est en cours (update() utilise une copie)
    m_idToTag[ref.getUniqueId()] = tag;
    m_sortDirty = true;
    m_quadtreeDirty = true;
    if (m_physicsBackend == Physics::PhysicsBackend::WorldPhysics &&
        !ref.bindWorldPhysics(*m_worldPhysics)) {
        WIN_LOG_ERROR("Entity could not bind to the selected WorldPhysics backend: " + tag);
    } else if (m_physicsBackend == Physics::PhysicsBackend::CollisionSystem &&
               !ref.bindCollisionSystem(*m_collisionSystem)) {
        WIN_LOG_ERROR("Entity collision shape could not bind to the selected CollisionSystem backend: " + tag);
    }

    if (m_updateInProgress) {
        m_toAdd.push_back(&ref);           // callback onEntityAdded différé au prochain update()
    } else if (m_onEntityAdded) {
        m_onEntityAdded(ref);
    }
    return ref;
}

void EntityManager::remove(const std::string& tag) {
    std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex, std::defer_lock);
    if (m_config.threadSafe) lock.lock();

    auto it = m_entities.find(tag);
    if (it == m_entities.end()) return;

    if (m_updateInProgress) {
        // On mémorise l'ID (un tag peut être réutilisé par une autre entité entre-temps).
        const uint64_t id = it->second->getUniqueId();
        if (std::find(m_toRemove.begin(), m_toRemove.end(), id) == m_toRemove.end()) {
            m_toRemove.push_back(id);
        }
        return;
    }
    destroyNow(tag);
}

void EntityManager::remove(Entity* entity) {
    if (entity) {
        // Par ID et non par tag : si l'entité a été remplacée, son tag appartient à une autre entité.
        remove(entity->getUniqueId());
    }
}

void EntityManager::remove(uint64_t uniqueId) {
    std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex, std::defer_lock);
    if (m_config.threadSafe) lock.lock();

    auto it = m_idToTag.find(uniqueId);
    if (it != m_idToTag.end()) {
        const std::string tag = it->second;   // copie : destroyNow() efface cette entrée
        remove(tag);
    }
}

void EntityManager::removeAll() {
    std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex, std::defer_lock);
    if (m_config.threadSafe) lock.lock();

    if (m_updateInProgress) {
        // On ne peut pas vider la map pendant que update() fait tourner des entités : on diffère.
        for (auto& pair : m_entities) {
            const uint64_t id = pair.second->getUniqueId();
            if (std::find(m_toRemove.begin(), m_toRemove.end(), id) == m_toRemove.end()) {
                m_toRemove.push_back(id);
            }
        }
        return;
    }

    // On sort la map avant d'appeler les callbacks : ils voient un manager vide et ne peuvent
    // pas modifier la collection que l'on est en train de parcourir.
    endAllContacts();
    auto doomed = std::move(m_entities);
    m_entities.clear();
    m_idToTag.clear();
    m_sorted.clear();
    m_groups.clear();
    m_tagsIndex.clear();
    m_toAdd.clear();
    m_toRemove.clear();
    m_sortDirty = true;
    m_quadtreeDirty = true;

    for (auto& pair : doomed) {
        if (m_onEntityDestroyed) m_onEntityDestroyed(*pair.second);
        pair.second->onExit();
    }
    doomed.clear();
    releaseZombies();
}

void EntityManager::clear() {
    removeAll();
}

// =========================================================
// ACCÈS
// =========================================================

Entity& EntityManager::get(const std::string& tag) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        return *m_entities.at(tag);
    } else {
        return *m_entities.at(tag);
    }
}

Entity* EntityManager::getPtr(const std::string& tag) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        auto it = m_entities.find(tag);
        return it != m_entities.end() ? it->second.get() : nullptr;
    } else {
        auto it = m_entities.find(tag);
        return it != m_entities.end() ? it->second.get() : nullptr;
    }
}

Entity* EntityManager::getById(uint64_t uniqueId) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        auto it = m_idToTag.find(uniqueId);
        if (it != m_idToTag.end()) {
            auto eit = m_entities.find(it->second);
            if (eit != m_entities.end()) {
                return eit->second.get();
            }
        }
    } else {
        auto it = m_idToTag.find(uniqueId);
        if (it != m_idToTag.end()) {
            auto eit = m_entities.find(it->second);
            if (eit != m_entities.end()) {
                return eit->second.get();
            }
        }
    }
    return nullptr;
}

bool EntityManager::exists(const std::string& tag) const {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        return m_entities.find(tag) != m_entities.end();
    } else {
        return m_entities.find(tag) != m_entities.end();
    }
}

bool EntityManager::exists(uint64_t uniqueId) const {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        return m_idToTag.find(uniqueId) != m_idToTag.end();
    } else {
        return m_idToTag.find(uniqueId) != m_idToTag.end();
    }
}

size_t EntityManager::getCount() const {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        return m_entities.size();
    } else {
        return m_entities.size();
    }
}

size_t EntityManager::getActiveCount() const {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        size_t count = 0;
        for (const auto& pair : m_entities) {
            if (pair.second->isActive()) count++;
        }
        return count;
    } else {
        size_t count = 0;
        for (const auto& pair : m_entities) {
            if (pair.second->isActive()) count++;
        }
        return count;
    }
}

bool EntityManager::isEmpty() const {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        return m_entities.empty();
    } else {
        return m_entities.empty();
    }
}

std::vector<Entity*> EntityManager::getAll() {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<Entity*> result;
        result.reserve(m_entities.size());
        for (auto& pair : m_entities) {
            result.push_back(pair.second.get());
        }
        return result;
    } else {
        std::vector<Entity*> result;
        result.reserve(m_entities.size());
        for (auto& pair : m_entities) {
            result.push_back(pair.second.get());
        }
        return result;
    }
}

std::vector<Entity*> EntityManager::getAllActive() {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<Entity*> result;
        result.reserve(m_entities.size());
        for (auto& pair : m_entities) {
            if (pair.second->isActive()) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    } else {
        std::vector<Entity*> result;
        result.reserve(m_entities.size());
        for (auto& pair : m_entities) {
            if (pair.second->isActive()) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    }
}

std::vector<std::string> EntityManager::getAllTags() const {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<std::string> tags;
        tags.reserve(m_entities.size());
        for (const auto& pair : m_entities) {
            tags.push_back(pair.first);
        }
        return tags;
    } else {
        std::vector<std::string> tags;
        tags.reserve(m_entities.size());
        for (const auto& pair : m_entities) {
            tags.push_back(pair.first);
        }
        return tags;
    }
}

// =========================================================
// RECHERCHE
// =========================================================

std::vector<Entity*> EntityManager::getByTag(const std::string& tag) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            if (pair.second->getTag() == tag || pair.second->hasTag(tag)) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    } else {
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            if (pair.second->getTag() == tag || pair.second->hasTag(tag)) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    }
}

std::vector<Entity*> EntityManager::getByTags(const std::vector<std::string>& tags, bool matchAll) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            if (matchAll) {
                bool hasAll = true;
                for (const auto& tag : tags) {
                    if (e->getTag() != tag && !e->hasTag(tag)) {
                        hasAll = false;
                        break;
                    }
                }
                if (hasAll) result.push_back(e);
            } else {
                for (const auto& tag : tags) {
                    if (e->getTag() == tag || e->hasTag(tag)) {
                        result.push_back(e);
                        break;
                    }
                }
            }
        }
        return result;
    } else {
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            if (matchAll) {
                bool hasAll = true;
                for (const auto& tag : tags) {
                    if (e->getTag() != tag && !e->hasTag(tag)) {
                        hasAll = false;
                        break;
                    }
                }
                if (hasAll) result.push_back(e);
            } else {
                for (const auto& tag : tags) {
                    if (e->getTag() == tag || e->hasTag(tag)) {
                        result.push_back(e);
                        break;
                    }
                }
            }
        }
        return result;
    }
}

std::vector<Entity*> EntityManager::getByType(EntityType type) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            if (pair.second->getType() == type) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    } else {
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            if (pair.second->getType() == type) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    }
}

std::vector<Entity*> EntityManager::getByName(const std::string& name) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            if (pair.second->getName() == name) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    } else {
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            if (pair.second->getName() == name) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    }
}

std::vector<Entity*> EntityManager::getInRadius(const sf::Vector2f& center, float radius) {
    float radiusSq = radius * radius;
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            float dx = e->getPosition().x - center.x;
            float dy = e->getPosition().y - center.y;
            if (dx*dx + dy*dy <= radiusSq) {
                result.push_back(e);
            }
        }
        return result;
    } else {
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            float dx = e->getPosition().x - center.x;
            float dy = e->getPosition().y - center.y;
            if (dx*dx + dy*dy <= radiusSq) {
                result.push_back(e);
            }
        }
        return result;
    }
}

std::vector<Entity*> EntityManager::getInRect(const sf::FloatRect& rect) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            if (rect.contains(e->getPosition())) {
                result.push_back(e);
            }
        }
        return result;
    } else {
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            if (rect.contains(e->getPosition())) {
                result.push_back(e);
            }
        }
        return result;
    }
}

std::vector<Entity*> EntityManager::getInView(const sf::View& view) {
    sf::Vector2f center = view.getCenter();
    sf::Vector2f size = view.getSize();
    sf::FloatRect viewRect(
        {center.x - size.x / 2.f, center.y - size.y / 2.f},
        {size.x, size.y}
    );
    return getInRect(viewRect);
}

Entity* EntityManager::getNearest(const sf::Vector2f& point, const std::string& tag) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        Entity* nearest = nullptr;
        float minDist = std::numeric_limits<float>::max();

        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            if (!tag.empty() && e->getTag() != tag && !e->hasTag(tag)) continue;

            float dx = e->getPosition().x - point.x;
            float dy = e->getPosition().y - point.y;
            float dist = dx*dx + dy*dy;
            if (dist < minDist) {
                minDist = dist;
                nearest = e;
            }
        }
        return nearest;
    } else {
        Entity* nearest = nullptr;
        float minDist = std::numeric_limits<float>::max();

        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            if (!tag.empty() && e->getTag() != tag && !e->hasTag(tag)) continue;

            float dx = e->getPosition().x - point.x;
            float dy = e->getPosition().y - point.y;
            float dist = dx*dx + dy*dy;
            if (dist < minDist) {
                minDist = dist;
                nearest = e;
            }
        }
        return nearest;
    }
}

Entity* EntityManager::getNearest(const sf::Vector2f& point, std::function<bool(Entity*)> filter) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        Entity* nearest = nullptr;
        float minDist = std::numeric_limits<float>::max();

        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            if (filter && !filter(e)) continue;

            float dx = e->getPosition().x - point.x;
            float dy = e->getPosition().y - point.y;
            float dist = dx*dx + dy*dy;
            if (dist < minDist) {
                minDist = dist;
                nearest = e;
            }
        }
        return nearest;
    } else {
        Entity* nearest = nullptr;
        float minDist = std::numeric_limits<float>::max();

        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            if (filter && !filter(e)) continue;

            float dx = e->getPosition().x - point.x;
            float dy = e->getPosition().y - point.y;
            float dist = dx*dx + dy*dy;
            if (dist < minDist) {
                minDist = dist;
                nearest = e;
            }
        }
        return nearest;
    }
}

// =========================================================
// GROUPES
// =========================================================

void EntityManager::addToGroup(const std::string& groupName, const std::string& entityTag) {
    if (exists(entityTag)) {
        addToGroup(groupName, &get(entityTag));
    }
}

void EntityManager::addToGroup(const std::string& groupName, Entity* entity) {
    if (entity) {
        if (m_config.threadSafe) {
            std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex);
            auto& group = m_groups[groupName];
            if (std::find(group.begin(), group.end(), entity) == group.end()) {
                group.push_back(entity);
            }
        } else {
            auto& group = m_groups[groupName];
            if (std::find(group.begin(), group.end(), entity) == group.end()) {
                group.push_back(entity);
            }
        }
    }
}

void EntityManager::removeFromGroup(const std::string& groupName, const std::string& entityTag) {
    if (exists(entityTag)) {
        removeFromGroup(groupName, &get(entityTag));
    }
}

void EntityManager::removeFromGroup(const std::string& groupName, Entity* entity) {
    if (entity) {
        if (m_config.threadSafe) {
            std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex);
            auto it = m_groups.find(groupName);
            if (it != m_groups.end()) {
                auto& group = it->second;
                group.erase(std::remove(group.begin(), group.end(), entity), group.end());
            }
        } else {
            auto it = m_groups.find(groupName);
            if (it != m_groups.end()) {
                auto& group = it->second;
                group.erase(std::remove(group.begin(), group.end(), entity), group.end());
            }
        }
    }
}

std::vector<Entity*> EntityManager::getGroup(const std::string& groupName) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        auto it = m_groups.find(groupName);
        if (it != m_groups.end()) {
            return it->second;
        }
        return {};
    } else {
        auto it = m_groups.find(groupName);
        if (it != m_groups.end()) {
            return it->second;
        }
        return {};
    }
}

bool EntityManager::isInGroup(const std::string& groupName, Entity* entity) const {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        auto it = m_groups.find(groupName);
        if (it != m_groups.end()) {
            return std::find(it->second.begin(), it->second.end(), entity) != it->second.end();
        }
        return false;
    } else {
        auto it = m_groups.find(groupName);
        if (it != m_groups.end()) {
            return std::find(it->second.begin(), it->second.end(), entity) != it->second.end();
        }
        return false;
    }
}

void EntityManager::clearGroup(const std::string& groupName) {
    if (m_config.threadSafe) {
        std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        m_groups.erase(groupName);
    } else {
        m_groups.erase(groupName);
    }
}

std::vector<std::string> EntityManager::getGroupNames() const {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<std::string> names;
        for (const auto& pair : m_groups) {
            names.push_back(pair.first);
        }
        return names;
    } else {
        std::vector<std::string> names;
        for (const auto& pair : m_groups) {
            names.push_back(pair.first);
        }
        return names;
    }
}

// =========================================================
// TAGS MULTIPLES
// =========================================================

std::vector<Entity*> EntityManager::getByAnyTag(const std::vector<std::string>& tags) {
    return getByTags(tags, false);
}

std::vector<Entity*> EntityManager::getByAllTags(const std::vector<std::string>& tags) {
    return getByTags(tags, true);
}

void EntityManager::addTagToEntity(const std::string& entityTag, const std::string& tag) {
    if (exists(entityTag)) {
        get(entityTag).addTag(tag);
    }
}

void EntityManager::removeTagFromEntity(const std::string& entityTag, const std::string& tag) {
    if (exists(entityTag)) {
        get(entityTag).removeTag(tag);
    }
}

// =========================================================
// TRI
// =========================================================

void EntityManager::sortEntities() {
    if (m_config.threadSafe) {
        std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex);

        m_sorted.clear();
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive()) {
                m_sorted.push_back(pair.second.get());
            }
        }

        if (m_config.enableYSort) {
            std::sort(m_sorted.begin(), m_sorted.end(),
                [](const Entity* a, const Entity* b) {
                    if (a->getZOrder() != b->getZOrder()) {
                        return a->getZOrder() < b->getZOrder();
                    }
                    return a->getPosition().y < b->getPosition().y;
                });
        } else {
            std::sort(m_sorted.begin(), m_sorted.end(),
                [](const Entity* a, const Entity* b) {
                    return a->getZOrder() < b->getZOrder();
                });
        }
        m_sortDirty = false;
    } else {
        m_sorted.clear();
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive()) {
                m_sorted.push_back(pair.second.get());
            }
        }

        if (m_config.enableYSort) {
            std::sort(m_sorted.begin(), m_sorted.end(),
                [](const Entity* a, const Entity* b) {
                    if (a->getZOrder() != b->getZOrder()) {
                        return a->getZOrder() < b->getZOrder();
                    }
                    return a->getPosition().y < b->getPosition().y;
                });
        } else {
            std::sort(m_sorted.begin(), m_sorted.end(),
                [](const Entity* a, const Entity* b) {
                    return a->getZOrder() < b->getZOrder();
                });
        }
        m_sortDirty = false;
    }
}

void EntityManager::sortByDistance(const sf::Vector2f& point) {
    if (m_config.threadSafe) {
        std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex);

        m_sorted.clear();
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive()) {
                m_sorted.push_back(pair.second.get());
            }
        }

        std::sort(m_sorted.begin(), m_sorted.end(),
            [&point](const Entity* a, const Entity* b) {
                float da = std::hypot(a->getPosition().x - point.x, a->getPosition().y - point.y);
                float db = std::hypot(b->getPosition().x - point.x, b->getPosition().y - point.y);
                return da < db;
            });
        m_sortDirty = false;
    } else {
        m_sorted.clear();
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive()) {
                m_sorted.push_back(pair.second.get());
            }
        }

        std::sort(m_sorted.begin(), m_sorted.end(),
            [&point](const Entity* a, const Entity* b) {
                float da = std::hypot(a->getPosition().x - point.x, a->getPosition().y - point.y);
                float db = std::hypot(b->getPosition().x - point.x, b->getPosition().y - point.y);
                return da < db;
            });
        m_sortDirty = false;
    }
}

void EntityManager::sortByHealth() {
    if (m_config.threadSafe) {
        std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex);

        m_sorted.clear();
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive()) {
                m_sorted.push_back(pair.second.get());
            }
        }

        std::sort(m_sorted.begin(), m_sorted.end(),
            [](const Entity* a, const Entity* b) {
                return a->getHealth() < b->getHealth();
            });
        m_sortDirty = false;
    } else {
        m_sorted.clear();
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive()) {
                m_sorted.push_back(pair.second.get());
            }
        }

        std::sort(m_sorted.begin(), m_sorted.end(),
            [](const Entity* a, const Entity* b) {
                return a->getHealth() < b->getHealth();
            });
        m_sortDirty = false;
    }
}

void EntityManager::sortByLevel() {
    if (m_config.threadSafe) {
        std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex);

        m_sorted.clear();
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive()) {
                m_sorted.push_back(pair.second.get());
            }
        }

        std::sort(m_sorted.begin(), m_sorted.end(),
            [](const Entity* a, const Entity* b) {
                return a->getLevel() < b->getLevel();
            });
        m_sortDirty = false;
    } else {
        m_sorted.clear();
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive()) {
                m_sorted.push_back(pair.second.get());
            }
        }

        std::sort(m_sorted.begin(), m_sorted.end(),
            [](const Entity* a, const Entity* b) {
                return a->getLevel() < b->getLevel();
            });
        m_sortDirty = false;
    }
}

void EntityManager::sortByCustom(std::function<bool(Entity*, Entity*)> comparator) {
    if (m_config.threadSafe) {
        std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex);

        m_sorted.clear();
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive()) {
                m_sorted.push_back(pair.second.get());
            }
        }

        std::sort(m_sorted.begin(), m_sorted.end(), comparator);
        m_sortDirty = false;
    } else {
        m_sorted.clear();
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive()) {
                m_sorted.push_back(pair.second.get());
            }
        }

        std::sort(m_sorted.begin(), m_sorted.end(), comparator);
        m_sortDirty = false;
    }
}

// =========================================================
// COLLISIONS
// =========================================================

EntityManager::EntityContactPair EntityManager::makeContactPair(uint64_t a, uint64_t b) {
    return a < b ? EntityContactPair{a, b} : EntityContactPair{b, a};
}

Entity* EntityManager::findWorldPhysicsEntity(const std::string& bodyTag) const {
    for (const auto& pair : m_entities) {
        Entity* entity = pair.second.get();
        if (entity->isWorldPhysicsBound() &&
            entity->getWorldPhysicsBodyTag() == bodyTag) {
            return entity;
        }
    }
    return nullptr;
}

void EntityManager::dispatchContactTransition(Entity* a, Entity* b, bool began) {
    if (!a || !b || a == b) return;
    struct UpdateScope {
        bool& flag;
        bool previous;
        explicit UpdateScope(bool& value) : flag(value), previous(value) { flag = true; }
        ~UpdateScope() { flag = previous; }
    } scope(m_updateInProgress);
    if (began) {
        a->notifyCollisionEnter(*b);
        b->notifyCollisionEnter(*a);
    } else {
        a->notifyCollisionExit(*b);
        b->notifyCollisionExit(*a);
    }
}

void EntityManager::dispatchContactStay(Entity* a, Entity* b) {
    if (!a || !b || a == b) return;
    struct UpdateScope {
        bool& flag;
        bool previous;
        explicit UpdateScope(bool& value) : flag(value), previous(value) { flag = true; }
        ~UpdateScope() { flag = previous; }
    } scope(m_updateInProgress);
    a->onCollision(*b);
    if (std::find(m_toRemove.begin(), m_toRemove.end(), a->getUniqueId()) != m_toRemove.end() ||
        std::find(m_toRemove.begin(), m_toRemove.end(), b->getUniqueId()) != m_toRemove.end()) {
        return;
    }
    b->onCollision(*a);
    if (std::find(m_toRemove.begin(), m_toRemove.end(), a->getUniqueId()) != m_toRemove.end() ||
        std::find(m_toRemove.begin(), m_toRemove.end(), b->getUniqueId()) != m_toRemove.end()) {
        return;
    }
    if (m_onCollision) m_onCollision(*a, *b);
}

void EntityManager::updateContactSet(
    const std::map<EntityContactPair, std::pair<Entity*, Entity*>>& current) {
    const auto findEntity = [this](uint64_t id) -> Entity* {
        const auto tag = m_idToTag.find(id);
        if (tag == m_idToTag.end()) return nullptr;
        const auto entity = m_entities.find(tag->second);
        return entity == m_entities.end() ? nullptr : entity->second.get();
    };

    std::set<EntityContactPair> next;
    for (const auto& contact : current) next.insert(contact.first);
    const std::set<EntityContactPair> previous = m_activeEntityContacts;
    m_activeEntityContacts = next;
    m_stats.totalCollisions = next.size();

    for (const EntityContactPair& pair : previous) {
        if (next.find(pair) == next.end()) {
            dispatchContactTransition(findEntity(pair.first), findEntity(pair.second), false);
        }
    }
    for (const auto& contact : current) {
        if (previous.find(contact.first) == previous.end()) {
            dispatchContactTransition(contact.second.first, contact.second.second, true);
        }
    }
    for (const auto& contact : current) {
        dispatchContactStay(contact.second.first, contact.second.second);
    }
}

void EntityManager::processWorldPhysicsContactEvents() {
    if (!m_worldPhysics) return;

    for (const Physics::Box2DContactEvent& event : m_worldPhysics->getContactEventsThisStep()) {
        Entity* a = findWorldPhysicsEntity(event.contact.tagA);
        Entity* b = findWorldPhysicsEntity(event.contact.tagB);
        if (!a || !b || a == b) continue;

        const EntityContactPair pair = makeContactPair(a->getUniqueId(), b->getUniqueId());
        if (event.began) {
            if (!a->isActive() || !b->isActive()) continue;
            size_t& count = m_worldContactCounts[pair];
            ++count;
            if (count == 1) {
                m_activeEntityContacts.insert(pair);
                dispatchContactTransition(a, b, true);
            }
        } else {
            auto count = m_worldContactCounts.find(pair);
            if (count == m_worldContactCounts.end()) continue;
            if (count->second > 0) --count->second;
            if (count->second == 0) {
                m_worldContactCounts.erase(count);
                m_activeEntityContacts.erase(pair);
                dispatchContactTransition(a, b, false);
            }
        }
    }

    m_stats.totalCollisions = m_activeEntityContacts.size();
    for (const EntityContactPair& pair : m_activeEntityContacts) {
        Entity* first = nullptr;
        Entity* second = nullptr;
        const auto firstTag = m_idToTag.find(pair.first);
        const auto secondTag = m_idToTag.find(pair.second);
        if (firstTag != m_idToTag.end()) {
            const auto it = m_entities.find(firstTag->second);
            if (it != m_entities.end()) first = it->second.get();
        }
        if (secondTag != m_idToTag.end()) {
            const auto it = m_entities.find(secondTag->second);
            if (it != m_entities.end()) second = it->second.get();
        }
        dispatchContactStay(first, second);
    }
}

void EntityManager::processCollisionSystemContacts() {
    if (!m_collisionSystem) return;
    std::map<EntityContactPair, std::pair<Entity*, Entity*>> current;
    for (const Physics::Contact& contact : m_collisionSystem->getContactsThisFrame()) {
        Entity* first = nullptr;
        Entity* second = nullptr;
        for (auto& pair : m_entities) {
            Entity* candidate = pair.second.get();
            if (candidate == contact.userDataA &&
                candidate->isActive() && candidate->isCollisionSystemBound() &&
                candidate->getCollisionSystemColliderTag() == contact.tagA) {
                first = candidate;
            }
            if (candidate == contact.userDataB &&
                candidate->isActive() && candidate->isCollisionSystemBound() &&
                candidate->getCollisionSystemColliderTag() == contact.tagB) {
                second = candidate;
            }
        }
        if (!first || !second || first == second) continue;
        const EntityContactPair key = makeContactPair(first->getUniqueId(), second->getUniqueId());
        if (first->getUniqueId() > second->getUniqueId()) std::swap(first, second);
        current[key] = {first, second};
    }
    m_worldContactCounts.clear();
    updateContactSet(current);
}

void EntityManager::processLegacyContacts() {
    std::map<EntityContactPair, std::pair<Entity*, Entity*>> current;
    const std::vector<Entity*> entities = getAllActive();
    for (size_t i = 0; i < entities.size(); ++i) {
        for (size_t j = i + 1; j < entities.size(); ++j) {
            Entity* first = entities[i];
            Entity* second = entities[j];
            if (first->isPhysicsBound() || second->isPhysicsBound() ||
                !first->checkCollision(*second)) {
                continue;
            }
            const EntityContactPair key = makeContactPair(first->getUniqueId(), second->getUniqueId());
            if (first->getUniqueId() > second->getUniqueId()) std::swap(first, second);
            current[key] = {first, second};
        }
    }
    m_worldContactCounts.clear();
    updateContactSet(current);
}

void EntityManager::endContactsForEntity(Entity* entity) {
    if (!entity) return;
    const uint64_t id = entity->getUniqueId();
    std::vector<EntityContactPair> ended;
    for (const EntityContactPair& pair : m_activeEntityContacts) {
        if (pair.first == id || pair.second == id) ended.push_back(pair);
    }
    for (const EntityContactPair& pair : ended) {
        m_activeEntityContacts.erase(pair);
        m_worldContactCounts.erase(pair);
        const uint64_t otherId = pair.first == id ? pair.second : pair.first;
        Entity* other = nullptr;
        const auto otherTag = m_idToTag.find(otherId);
        if (otherTag != m_idToTag.end()) {
            const auto it = m_entities.find(otherTag->second);
            if (it != m_entities.end()) other = it->second.get();
        }
        dispatchContactTransition(entity, other, false);
    }
    m_stats.totalCollisions = m_activeEntityContacts.size();
}

void EntityManager::endAllContacts() {
    const std::set<EntityContactPair> ended = m_activeEntityContacts;
    m_activeEntityContacts.clear();
    m_worldContactCounts.clear();
    m_stats.totalCollisions = 0;
    for (const EntityContactPair& pair : ended) {
        Entity* first = nullptr;
        Entity* second = nullptr;
        const auto firstTag = m_idToTag.find(pair.first);
        const auto secondTag = m_idToTag.find(pair.second);
        if (firstTag != m_idToTag.end()) {
            const auto it = m_entities.find(firstTag->second);
            if (it != m_entities.end()) first = it->second.get();
        }
        if (secondTag != m_idToTag.end()) {
            const auto it = m_entities.find(secondTag->second);
            if (it != m_entities.end()) second = it->second.get();
        }
        dispatchContactTransition(first, second, false);
    }
}

void EntityManager::checkCollisions() {
    if (m_physicsBackend != Physics::PhysicsBackend::Legacy) {
        return;
    }
    processLegacyContacts();
}

std::vector<std::pair<Entity*, Entity*>> EntityManager::getCollisions() {
    if (m_physicsBackend == Physics::PhysicsBackend::CollisionSystem) {
        std::vector<Entity*> entities = getAllActive();
        std::vector<std::pair<Entity*, Entity*>> collisions;
        for (const Physics::Contact& contact : m_collisionSystem->getContactsThisFrame()) {
            Entity* first = nullptr;
            Entity* second = nullptr;
            for (Entity* entity : entities) {
                if (entity == contact.userDataA &&
                    entity->getCollisionSystemColliderTag() == contact.tagA) {
                    first = entity;
                }
                if (entity == contact.userDataB &&
                    entity->getCollisionSystemColliderTag() == contact.tagB) {
                    second = entity;
                }
            }
            if (first && second) collisions.push_back({first, second});
        }
        return collisions;
    }
    if (m_physicsBackend != Physics::PhysicsBackend::Legacy) return {};

    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);

        std::vector<std::pair<Entity*, Entity*>> collisions;
        std::vector<Entity*> entities = getAllActive();

        for (size_t i = 0; i < entities.size(); i++) {
            for (size_t j = i + 1; j < entities.size(); j++) {
                if (entities[i]->isPhysicsBound() ||
                    entities[j]->isPhysicsBound()) continue;
                if (entities[i]->checkCollision(*entities[j])) {
                    collisions.push_back({entities[i], entities[j]});
                }
            }
        }
        return collisions;
    } else {
        std::vector<std::pair<Entity*, Entity*>> collisions;
        std::vector<Entity*> entities = getAllActive();

        for (size_t i = 0; i < entities.size(); i++) {
            for (size_t j = i + 1; j < entities.size(); j++) {
                if (entities[i]->isPhysicsBound() ||
                    entities[j]->isPhysicsBound()) continue;
                if (entities[i]->checkCollision(*entities[j])) {
                    collisions.push_back({entities[i], entities[j]});
                }
            }
        }
        return collisions;
    }
}

std::vector<Entity*> EntityManager::queryPoint(const sf::Vector2f& point) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            if (pair.second->getCollisionBounds().contains(point)) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    } else {
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            if (pair.second->getCollisionBounds().contains(point)) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    }
}

std::vector<Entity*> EntityManager::queryRect(const sf::FloatRect& rect) {
    std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex, std::defer_lock);
    if (m_config.threadSafe) lock.lock();

    std::vector<Entity*> result;

    // Chemin rapide : quadtree (option enableQuadtree). Avant, l'arbre n'était jamais reconstruit
    // ni interrogé : l'option ne faisait rien. L'arbre est reconstruit au plus une fois par
    // frame (lazy) ; le test final sur les bornes ACTUELLES retire les faux positifs.
    if (m_config.enableQuadtree && m_quadtree && m_entities.size() > kQuadtreeMinEntities) {
        if (m_quadtreeDirty) rebuildQuadtree();

        queryQuadtree(m_quadtree.get(), rect, result);
        result.insert(result.end(), m_quadtreeOutside.begin(), m_quadtreeOutside.end());

        std::sort(result.begin(), result.end());
        result.erase(std::unique(result.begin(), result.end()), result.end());
        result.erase(std::remove_if(result.begin(), result.end(), [&](Entity* e) {
            return !rect.findIntersection(e->getCollisionBounds()).has_value();
        }), result.end());
        return result;
    }

    for (auto& pair : m_entities) {
        if (rect.findIntersection(pair.second->getCollisionBounds()).has_value()) {
            result.push_back(pair.second.get());
        }
    }
    return result;
}

std::vector<Entity*> EntityManager::queryCircle(const sf::Vector2f& center, float radius) {
    sf::FloatRect rect({center.x - radius, center.y - radius}, {radius * 2, radius * 2});
    return queryRect(rect);
}

// =========================================================
// RAYCAST
// =========================================================

EntityManager::RaycastHit EntityManager::raycast(const sf::Vector2f& origin, const sf::Vector2f& direction, float maxDistance) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);

        RaycastHit closest;
        closest.distance = maxDistance;

        sf::Vector2f dirNorm = direction;
        float len = std::sqrt(dirNorm.x * dirNorm.x + dirNorm.y * dirNorm.y);
        if (len > 0) dirNorm = {dirNorm.x / len, dirNorm.y / len};

        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            sf::FloatRect bounds = e->getCollisionBounds();

            sf::Vector2f invDir = {1.f / dirNorm.x, 1.f / dirNorm.y};
            float tx1 = (bounds.position.x - origin.x) * invDir.x;
            float tx2 = (bounds.position.x + bounds.size.x - origin.x) * invDir.x;
            float ty1 = (bounds.position.y - origin.y) * invDir.y;
            float ty2 = (bounds.position.y + bounds.size.y - origin.y) * invDir.y;

            float tmin = std::max(std::min(tx1, tx2), std::min(ty1, ty2));
            float tmax = std::min(std::max(tx1, tx2), std::max(ty1, ty2));

            if (tmax >= 0 && tmin <= tmax && tmin <= maxDistance && tmin >= 0) {
                if (tmin < closest.distance) {
                    closest.hit = true;
                    closest.distance = tmin;
                    closest.entity = e;
                    closest.point = origin + dirNorm * tmin;
                }
            }
        }
        return closest;
    } else {
        RaycastHit closest;
        closest.distance = maxDistance;

        sf::Vector2f dirNorm = direction;
        float len = std::sqrt(dirNorm.x * dirNorm.x + dirNorm.y * dirNorm.y);
        if (len > 0) dirNorm = {dirNorm.x / len, dirNorm.y / len};

        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            sf::FloatRect bounds = e->getCollisionBounds();

            sf::Vector2f invDir = {1.f / dirNorm.x, 1.f / dirNorm.y};
            float tx1 = (bounds.position.x - origin.x) * invDir.x;
            float tx2 = (bounds.position.x + bounds.size.x - origin.x) * invDir.x;
            float ty1 = (bounds.position.y - origin.y) * invDir.y;
            float ty2 = (bounds.position.y + bounds.size.y - origin.y) * invDir.y;

            float tmin = std::max(std::min(tx1, tx2), std::min(ty1, ty2));
            float tmax = std::min(std::max(tx1, tx2), std::max(ty1, ty2));

            if (tmax >= 0 && tmin <= tmax && tmin <= maxDistance && tmin >= 0) {
                if (tmin < closest.distance) {
                    closest.hit = true;
                    closest.distance = tmin;
                    closest.entity = e;
                    closest.point = origin + dirNorm * tmin;
                }
            }
        }
        return closest;
    }
}

std::vector<EntityManager::RaycastHit> EntityManager::raycastAll(const sf::Vector2f& origin, const sf::Vector2f& direction, float maxDistance) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);

        std::vector<RaycastHit> hits;
        sf::Vector2f dirNorm = direction;
        float len = std::sqrt(dirNorm.x * dirNorm.x + dirNorm.y * dirNorm.y);
        if (len > 0) dirNorm = {dirNorm.x / len, dirNorm.y / len};

        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            sf::FloatRect bounds = e->getCollisionBounds();

            sf::Vector2f invDir = {1.f / dirNorm.x, 1.f / dirNorm.y};
            float tx1 = (bounds.position.x - origin.x) * invDir.x;
            float tx2 = (bounds.position.x + bounds.size.x - origin.x) * invDir.x;
            float ty1 = (bounds.position.y - origin.y) * invDir.y;
            float ty2 = (bounds.position.y + bounds.size.y - origin.y) * invDir.y;

            float tmin = std::max(std::min(tx1, tx2), std::min(ty1, ty2));
            float tmax = std::min(std::max(tx1, tx2), std::max(ty1, ty2));

            if (tmax >= 0 && tmin <= tmax && tmin <= maxDistance && tmin >= 0) {
                RaycastHit hit;
                hit.hit = true;
                hit.distance = tmin;
                hit.entity = e;
                hit.point = origin + dirNorm * tmin;
                hits.push_back(hit);
            }
        }

        std::sort(hits.begin(), hits.end(),
            [](const RaycastHit& a, const RaycastHit& b) {
                return a.distance < b.distance;
            });
        return hits;
    } else {
        std::vector<RaycastHit> hits;
        sf::Vector2f dirNorm = direction;
        float len = std::sqrt(dirNorm.x * dirNorm.x + dirNorm.y * dirNorm.y);
        if (len > 0) dirNorm = {dirNorm.x / len, dirNorm.y / len};

        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            sf::FloatRect bounds = e->getCollisionBounds();

            sf::Vector2f invDir = {1.f / dirNorm.x, 1.f / dirNorm.y};
            float tx1 = (bounds.position.x - origin.x) * invDir.x;
            float tx2 = (bounds.position.x + bounds.size.x - origin.x) * invDir.x;
            float ty1 = (bounds.position.y - origin.y) * invDir.y;
            float ty2 = (bounds.position.y + bounds.size.y - origin.y) * invDir.y;

            float tmin = std::max(std::min(tx1, tx2), std::min(ty1, ty2));
            float tmax = std::min(std::max(tx1, tx2), std::max(ty1, ty2));

            if (tmax >= 0 && tmin <= tmax && tmin <= maxDistance && tmin >= 0) {
                RaycastHit hit;
                hit.hit = true;
                hit.distance = tmin;
                hit.entity = e;
                hit.point = origin + dirNorm * tmin;
                hits.push_back(hit);
            }
        }

        std::sort(hits.begin(), hits.end(),
            [](const RaycastHit& a, const RaycastHit& b) {
                return a.distance < b.distance;
            });
        return hits;
    }
}

// =========================================================
// UPDATE / RENDER
// =========================================================

void EntityManager::processPendingAdditions() {
    // On dépile un par un : un callback peut détruire une entité encore en attente.
    while (!m_toAdd.empty()) {
        Entity* entity = m_toAdd.front();
        m_toAdd.erase(m_toAdd.begin());
        if (m_onEntityAdded) m_onEntityAdded(*entity);
    }
}

void EntityManager::processPendingRemovals() {
    if (m_toRemove.empty()) return;

    std::vector<uint64_t> ids;
    ids.swap(m_toRemove);
    for (uint64_t id : ids) {
        auto it = m_idToTag.find(id);
        if (it != m_idToTag.end()) {
            const std::string tag = it->second;   // copie : destroyNow() efface cette entrée
            destroyNow(tag);
        }
    }
    m_sortDirty = true;
    m_quadtreeDirty = true;
}

void EntityManager::processPendingOperations() {
    for (;;) {
        std::function<void()> op;
        {
            std::lock_guard<std::mutex> guard(m_opsMutex);
            if (m_pendingOperations.empty()) return;
            op = std::move(m_pendingOperations.front());
            m_pendingOperations.pop();
        }
        op();   // exécutée hors verrou : elle peut elle-même rappeler le manager
    }
}

void EntityManager::update(float dt) {
    std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex, std::defer_lock);
    if (m_config.threadSafe) lock.lock();

    // Cadence limitée : on accumule AVANT de toucher à l'état interne.
    // (Avant : m_updateInProgress passait à true puis on sortait sans le remettre à false,
    //  donc tous les ajouts/retraits faits entre deux updates étaient faussement différés.)
    if (m_config.updateRate > 0.f) {
        m_updateTimer += dt;
        if (m_updateTimer < m_config.updateRate) {
            return;
        }

        dt = m_updateTimer;
        m_updateTimer = 0.f;
    }

    auto startTime = std::chrono::steady_clock::now();

    m_quadtreeDirty = true;   // les requêtes faites pendant la frame voient les positions du début de frame
    processPendingAdditions();

    {
        // Remet toujours le drapeau à false, même si une entité lève une exception.
        struct UpdateScope {
            bool& flag;
            explicit UpdateScope(bool& f) : flag(f) { flag = true; }
            ~UpdateScope() { flag = false; }
        } scope(m_updateInProgress);

        // On parcourt une COPIE des pointeurs : une entité qui crée un projectile dans son update()
        // insère dans m_entities (unordered_map). Une insertion peut provoquer un rehash et
        // invalider les itérateurs d'une boucle directe sur la map (comportement indéfini).
        // Les entités créées pendant cet update sont mises à jour dès le suivant.
        m_updateList.clear();
        m_updateList.reserve(m_entities.size());
        for (auto& pair : m_entities) {
            m_updateList.push_back(pair.second.get());
        }
        for (Entity* entity : m_updateList) {
            if (entity && entity->isActive()) {
                entity->update(dt);
            }
        }
        m_updateList.clear();
    }

    // La boucle est terminée : on peut détruire pour de bon.
    releaseZombies();
    processPendingRemovals();

    if (m_config.autoRemoveDead) {
        removeDeadEntities();
    }
    if (m_config.autoRemoveInactive) {
        removeInactiveEntities();
    }
    m_quadtreeDirty = true;   // les entités ont bougé pendant cette frame

    auto endTime = std::chrono::steady_clock::now();
    m_stats.updateTime = std::chrono::duration<float>(endTime - startTime).count();
    m_stats.totalEntities = m_entities.size();
    m_stats.activeEntities = getActiveCount();
}

void EntityManager::syncWorldPhysics() {
    const std::vector<Entity*> entities = getAll();
    for (Entity* entity : entities) {
        if (entity && entity->isWorldPhysicsBound()) {
            entity->syncWorldPhysics();
        }
    }
}

bool EntityManager::stepPhysics(float dt) {
    std::lock_guard<std::recursive_mutex> physicsLock(m_physicsStepMutex);
    if (!std::isfinite(dt) || dt < 0.f) return false;
    if (dt == 0.f) return false;

    std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex, std::defer_lock);
    if (m_config.threadSafe) lock.lock();
    if (m_physicsStepInProgress) {
        WIN_LOG_WARNING("EntityManager physics step rejected because a step is already in progress");
        return false;
    }

    bool stepped = false;
    const bool wasUpdating = m_updateInProgress;
    struct StepScope {
        bool& stepping;
        bool& updating;
        bool previousUpdating;
        StepScope(bool& stepFlag, bool& updateFlag)
            : stepping(stepFlag), updating(updateFlag), previousUpdating(updateFlag) {
            stepping = true;
            updating = true;
        }
        ~StepScope() {
            stepping = false;
            updating = previousUpdating;
        }
    } scope(m_physicsStepInProgress, m_updateInProgress);

    if (m_physicsBackend == Physics::PhysicsBackend::WorldPhysics && m_worldPhysics) {
        stepped = m_worldPhysics->stepOwned(dt, 4, this);
        if (stepped) {
            syncWorldPhysics();
            processWorldPhysicsContactEvents();
        }
    } else if (m_physicsBackend == Physics::PhysicsBackend::CollisionSystem &&
               m_collisionSystem) {
        stepped = m_collisionSystem->updateOwned(dt, this);
        if (stepped) {
            syncCollisionSystem();
            processCollisionSystemContacts();
        }
    }

    if (stepped && !wasUpdating) {
        scope.updating = false;
        releaseZombies();
        processPendingRemovals();
        processPendingAdditions();
    }
    return stepped;
}

void EntityManager::syncPhysics() {
    if (m_physicsBackend == Physics::PhysicsBackend::WorldPhysics) {
        syncWorldPhysics();
    } else if (m_physicsBackend == Physics::PhysicsBackend::CollisionSystem) {
        syncCollisionSystem();
    }
}

void EntityManager::syncCollisionSystem() {
    const std::vector<Entity*> entities = getAll();
    for (Entity* entity : entities) {
        if (entity && entity->isCollisionSystemBound()) {
            entity->syncCollisionSystem();
        }
    }
}

void EntityManager::updateAsync(float dt) {
    if (m_config.threadSafe) {
        {
            std::lock_guard<std::mutex> guard(m_opsMutex);
            m_pendingOperations.push([this, dt]() {
                update(dt);
            });
        }
        // Avant : l'opération était empilée mais processPendingOperations() n'était appelée
        // nulle part, donc update() ne s'exécutait jamais.
        processPendingOperations();
    } else {
        update(dt);
    }
}

void EntityManager::render(sf::RenderWindow& window) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive() && pair.second->isVisible()) {
                pair.second->render(window);
            }
        }
    } else {
        for (auto& pair : m_entities) {
            if (pair.second && pair.second->isActive() && pair.second->isVisible()) {
                pair.second->render(window);
            }
        }
    }
}

void EntityManager::renderSorted(sf::RenderWindow& window) {
    if (m_sortDirty) {
        sortEntities();
    }

    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        for (Entity* entity : m_sorted) {
            if (entity && entity->isActive() && entity->isVisible()) {
                entity->render(window);
            }
        }
    } else {
        for (Entity* entity : m_sorted) {
            if (entity && entity->isActive() && entity->isVisible()) {
                entity->render(window);
            }
        }
    }
}

void EntityManager::renderDebug(sf::RenderWindow& window) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            if (!e->isActive()) continue;

            sf::FloatRect bounds = e->getCollisionBounds();
            if (bounds.size.x > 0 && bounds.size.y > 0) {
                sf::RectangleShape rect(bounds.size);
                rect.setPosition(bounds.position);
                rect.setFillColor(sf::Color::Transparent);
                rect.setOutlineColor(sf::Color::Green);
                rect.setOutlineThickness(1.f);
                window.draw(rect);
            } else if (e->getCollisionRadius() > 0) {
                sf::CircleShape circle(e->getCollisionRadius());
                circle.setOrigin({e->getCollisionRadius(), e->getCollisionRadius()});
                circle.setPosition(e->getCollisionCenter());
                circle.setFillColor(sf::Color::Transparent);
                circle.setOutlineColor(sf::Color::Green);
                circle.setOutlineThickness(1.f);
                window.draw(circle);
            }
        }
    } else {
        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            if (!e->isActive()) continue;

            sf::FloatRect bounds = e->getCollisionBounds();
            if (bounds.size.x > 0 && bounds.size.y > 0) {
                sf::RectangleShape rect(bounds.size);
                rect.setPosition(bounds.position);
                rect.setFillColor(sf::Color::Transparent);
                rect.setOutlineColor(sf::Color::Green);
                rect.setOutlineThickness(1.f);
                window.draw(rect);
            } else if (e->getCollisionRadius() > 0) {
                sf::CircleShape circle(e->getCollisionRadius());
                circle.setOrigin({e->getCollisionRadius(), e->getCollisionRadius()});
                circle.setPosition(e->getCollisionCenter());
                circle.setFillColor(sf::Color::Transparent);
                circle.setOutlineColor(sf::Color::Green);
                circle.setOutlineThickness(1.f);
                window.draw(circle);
            }
        }
    }
}

void EntityManager::renderCollisions(sf::RenderWindow& window) {
    renderDebug(window);
}

// =========================================================
// FILTRES
// =========================================================

std::vector<Entity*> EntityManager::filter(std::function<bool(Entity*)> predicate) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            if (predicate(pair.second.get())) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    } else {
        std::vector<Entity*> result;
        for (auto& pair : m_entities) {
            if (predicate(pair.second.get())) {
                result.push_back(pair.second.get());
            }
        }
        return result;
    }
}

void EntityManager::forEach(std::function<void(Entity&)> func) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        for (auto& pair : m_entities) {
            func(*pair.second);
        }
    } else {
        for (auto& pair : m_entities) {
            func(*pair.second);
        }
    }
}

void EntityManager::forEachActive(std::function<void(Entity&)> func) {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        for (auto& pair : m_entities) {
            if (pair.second->isActive()) {
                func(*pair.second);
            }
        }
    } else {
        for (auto& pair : m_entities) {
            if (pair.second->isActive()) {
                func(*pair.second);
            }
        }
    }
}

void EntityManager::forEachInRadius(const sf::Vector2f& center, float radius, std::function<void(Entity&)> func) {
    float radiusSq = radius * radius;
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            float dx = e->getPosition().x - center.x;
            float dy = e->getPosition().y - center.y;
            if (dx*dx + dy*dy <= radiusSq) {
                func(*e);
            }
        }
    } else {
        for (auto& pair : m_entities) {
            Entity* e = pair.second.get();
            float dx = e->getPosition().x - center.x;
            float dy = e->getPosition().y - center.y;
            if (dx*dx + dy*dy <= radiusSq) {
                func(*e);
            }
        }
    }
}

// =========================================================
// NETTOYAGE
// =========================================================

void EntityManager::removeDeadEntities() {
    if (m_config.threadSafe) {
        std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<std::string> toRemove;
        for (auto& pair : m_entities) {
            if (pair.second->isDead()) {
                toRemove.push_back(pair.first);
            }
        }
        for (const auto& tag : toRemove) {
            remove(tag);
        }
    } else {
        std::vector<std::string> toRemove;
        for (auto& pair : m_entities) {
            if (pair.second->isDead()) {
                toRemove.push_back(pair.first);
            }
        }
        for (const auto& tag : toRemove) {
            remove(tag);
        }
    }
}

void EntityManager::removeInactiveEntities() {
    if (m_config.threadSafe) {
        std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<std::string> toRemove;
        for (auto& pair : m_entities) {
            if (!pair.second->isActive()) {
                toRemove.push_back(pair.first);
            }
        }
        for (const auto& tag : toRemove) {
            remove(tag);
        }
    } else {
        std::vector<std::string> toRemove;
        for (auto& pair : m_entities) {
            if (!pair.second->isActive()) {
                toRemove.push_back(pair.first);
            }
        }
        for (const auto& tag : toRemove) {
            remove(tag);
        }
    }
}

void EntityManager::removeOutOfBounds(const sf::FloatRect& bounds) {
    if (m_config.threadSafe) {
        std::unique_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        std::vector<std::string> toRemove;
        for (auto& pair : m_entities) {
            if (!bounds.contains(pair.second->getPosition())) {
                toRemove.push_back(pair.first);
            }
        }
        for (const auto& tag : toRemove) {
            remove(tag);
        }
    } else {
        std::vector<std::string> toRemove;
        for (auto& pair : m_entities) {
            if (!bounds.contains(pair.second->getPosition())) {
                toRemove.push_back(pair.first);
            }
        }
        for (const auto& tag : toRemove) {
            remove(tag);
        }
    }
}

void EntityManager::cleanup() {
    removeDeadEntities();
    removeInactiveEntities();
}

// =========================================================
// SAUVEGARDE / CHARGEMENT
// =========================================================

nlohmann::json EntityManager::toJson() const {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        nlohmann::json j;
        j["config"]["enableYSort"] = m_config.enableYSort;
        j["config"]["autoRemoveDead"] = m_config.autoRemoveDead;
        j["config"]["autoRemoveInactive"] = m_config.autoRemoveInactive;

        for (const auto& pair : m_entities) {
            j["entities"][pair.first] = pair.second->toJson();
        }
        return j;
    } else {
        nlohmann::json j;
        j["config"]["enableYSort"] = m_config.enableYSort;
        j["config"]["autoRemoveDead"] = m_config.autoRemoveDead;
        j["config"]["autoRemoveInactive"] = m_config.autoRemoveInactive;

        for (const auto& pair : m_entities) {
            j["entities"][pair.first] = pair.second->toJson();
        }
        return j;
    }
}

bool EntityManager::fromJson(const nlohmann::json& j) {
    try {
        clear();

        if (j.contains("config")) {
            m_config.enableYSort = j["config"].value("enableYSort", false);
            m_config.autoRemoveDead = j["config"].value("autoRemoveDead", true);
            m_config.autoRemoveInactive = j["config"].value("autoRemoveInactive", false);
        }

        if (j.contains("entities")) {
            for (auto& [tag, entityJson] : j["entities"].items()) {
                auto entity = std::make_unique<Entity>();
                if (entity->fromJson(entityJson)) {
                    entity->setTag(tag);
                    add(tag, std::move(entity));
                }
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool EntityManager::saveToFile(const std::string& filePath) const {
    try {
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        return true;
    } catch (...) {
        return false;
    }
}

bool EntityManager::loadFromFile(const std::string& filePath) {
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        return fromJson(j);
    } catch (...) {
        return false;
    }
}

void EntityManager::toIni(CSimpleIniA& ini, const std::string& section) const {
    if (m_config.threadSafe) {
        std::shared_lock<detail::RecursiveSharedMutex> lock(m_mutex);
        ini.SetBoolValue(section.c_str(), "enableYSort", m_config.enableYSort);
        ini.SetBoolValue(section.c_str(), "autoRemoveDead", m_config.autoRemoveDead);
        ini.SetBoolValue(section.c_str(), "autoRemoveInactive", m_config.autoRemoveInactive);

        int idx = 0;
        for (const auto& pair : m_entities) {
            std::string entitySection = section + "_entity_" + std::to_string(idx);
            ini.SetValue(entitySection.c_str(), "tag", pair.first.c_str());
            pair.second->toIni(ini, entitySection);
            idx++;
        }
    } else {
        ini.SetBoolValue(section.c_str(), "enableYSort", m_config.enableYSort);
        ini.SetBoolValue(section.c_str(), "autoRemoveDead", m_config.autoRemoveDead);
        ini.SetBoolValue(section.c_str(), "autoRemoveInactive", m_config.autoRemoveInactive);

        int idx = 0;
        for (const auto& pair : m_entities) {
            std::string entitySection = section + "_entity_" + std::to_string(idx);
            ini.SetValue(entitySection.c_str(), "tag", pair.first.c_str());
            pair.second->toIni(ini, entitySection);
            idx++;
        }
    }
}

bool EntityManager::fromIni(CSimpleIniA& ini, const std::string& section) {
    try {
        clear();

        m_config.enableYSort = ini.GetBoolValue(section.c_str(), "enableYSort", false);
        m_config.autoRemoveDead = ini.GetBoolValue(section.c_str(), "autoRemoveDead", true);
        m_config.autoRemoveInactive = ini.GetBoolValue(section.c_str(), "autoRemoveInactive", false);

        int idx = 0;
        while (true) {
            std::string entitySection = section + "_entity_" + std::to_string(idx);
            const char* tag = ini.GetValue(entitySection.c_str(), "tag", nullptr);
            if (!tag) break;

            auto entity = std::make_unique<Entity>();
            if (entity->fromIni(ini, entitySection)) {
                entity->setTag(tag);
                add(tag, std::move(entity));
            }
            idx++;
        }
        return true;
    } catch (...) {
        return false;
    }
}

// =========================================================
// STATISTIQUES
// =========================================================

void EntityManager::printStats() const {
    WIN_LOG_INFO("=== EntityManager Stats ===");
    WIN_LOG_INFO("Total Entities: " + std::to_string(m_stats.totalEntities));
    WIN_LOG_INFO("Active Entities: " + std::to_string(m_stats.activeEntities));
    WIN_LOG_INFO("Total Collisions: " + std::to_string(m_stats.totalCollisions));
    WIN_LOG_INFO("Update Time: " + std::to_string(m_stats.updateTime * 1000.f) + " ms");
    WIN_LOG_INFO("YSort: " + std::string(m_config.enableYSort ? "Enabled" : "Disabled"));
    WIN_LOG_INFO("Quadtree: " + std::string(m_config.enableQuadtree ? "Enabled" : "Disabled"));
    WIN_LOG_INFO("Groups: " + std::to_string(m_groups.size()));
    WIN_LOG_INFO("===========================");
}

void EntityManager::resetStats() {
    m_stats = Stats{};
}

// =========================================================
// UTILITAIRES
// =========================================================

void EntityManager::waitForPending() {
    if (m_config.threadSafe) {
        for (;;) {
            {
                std::lock_guard<std::mutex> guard(m_opsMutex);
                if (m_pendingOperations.empty()) break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

void EntityManager::clearPending() {
    if (m_config.threadSafe) {
        std::lock_guard<std::mutex> guard(m_opsMutex);
        std::queue<std::function<void()>> empty;
        std::swap(m_pendingOperations, empty);
    }
}

// =========================================================
// QUADTREE (OPTIONNEL)
// =========================================================

void EntityManager::rebuildQuadtree() {
    if (!m_config.enableQuadtree || !m_quadtree) return;

    clearQuadtree(m_quadtree.get());
    m_quadtree->bounds = m_worldBounds;
    m_quadtree->isLeaf = true;
    m_quadtree->entities.clear();
    m_quadtreeOutside.clear();

    // Toutes les entités sont insérées (actives ou non) pour que queryRect() rende le même
    // résultat avec ou sans quadtree. Une entité qui n'est pas ENTIÈREMENT dans le monde (dehors,
    // ou à cheval sur sa limite) va dans m_quadtreeOutside, toujours consultée : sa partie
    // extérieure n'est couverte par aucune feuille de l'arbre.
    const sf::Vector2f wMin = m_worldBounds.position;
    const sf::Vector2f wMax = m_worldBounds.position + m_worldBounds.size;
    for (auto& pair : m_entities) {
        Entity* e = pair.second.get();
        const sf::FloatRect b = e->getCollisionBounds();
        const bool inside = b.position.x >= wMin.x && b.position.y >= wMin.y &&
                            b.position.x + b.size.x <= wMax.x && b.position.y + b.size.y <= wMax.y;
        if (inside) {
            insertIntoQuadtree(m_quadtree.get(), e, 0);
        } else {
            m_quadtreeOutside.push_back(e);
        }
    }
    m_quadtreeDirty = false;
}

// Collecte les entités des feuilles qui touchent la zone. Une entité à cheval sur plusieurs
// feuilles peut apparaître plusieurs fois : l'appelant déduplique.
void EntityManager::queryQuadtree(QuadTreeNode* node, const sf::FloatRect& bounds, std::vector<Entity*>& result) {
    if (!node || !node->bounds.findIntersection(bounds).has_value()) return;
    if (node->isLeaf) {
        result.insert(result.end(), node->entities.begin(), node->entities.end());
        return;
    }
    for (int i = 0; i < 4; i++) {
        if (node->children[i]) queryQuadtree(node->children[i].get(), bounds, result);
    }
}

void EntityManager::clearQuadtree(QuadTreeNode* node) {
    if (!node) return;
    node->entities.clear();
    for (int i = 0; i < 4; i++) {
        if (node->children[i]) {
            clearQuadtree(node->children[i].get());
            node->children[i].reset();
        }
    }
    node->isLeaf = true;
}

void EntityManager::insertIntoQuadtree(QuadTreeNode* node, Entity* entity, int depth) {
    if (!node) return;

    if (node->isLeaf) {
        node->entities.push_back(entity);
        if ((int)node->entities.size() > node->maxObjects && depth < node->maxDepth) {
            float halfW = node->bounds.size.x / 2.f;
            float halfH = node->bounds.size.y / 2.f;
            float x = node->bounds.position.x;
            float y = node->bounds.position.y;

            node->children[0] = std::make_unique<QuadTreeNode>();
            node->children[0]->bounds = sf::FloatRect({x, y}, {halfW, halfH});
            node->children[0]->maxDepth = node->maxDepth;
            node->children[0]->maxObjects = node->maxObjects;

            node->children[1] = std::make_unique<QuadTreeNode>();
            node->children[1]->bounds = sf::FloatRect({x + halfW, y}, {halfW, halfH});
            node->children[1]->maxDepth = node->maxDepth;
            node->children[1]->maxObjects = node->maxObjects;

            node->children[2] = std::make_unique<QuadTreeNode>();
            node->children[2]->bounds = sf::FloatRect({x, y + halfH}, {halfW, halfH});
            node->children[2]->maxDepth = node->maxDepth;
            node->children[2]->maxObjects = node->maxObjects;

            node->children[3] = std::make_unique<QuadTreeNode>();
            node->children[3]->bounds = sf::FloatRect({x + halfW, y + halfH}, {halfW, halfH});
            node->children[3]->maxDepth = node->maxDepth;
            node->children[3]->maxObjects = node->maxObjects;

            node->isLeaf = false;

            for (Entity* e : node->entities) {
                for (int i = 0; i < 4; i++) {
                    if (node->children[i]->bounds.findIntersection(e->getCollisionBounds()).has_value()) {
                        insertIntoQuadtree(node->children[i].get(), e, depth + 1);
                    }
                }
            }
            node->entities.clear();
        }
    } else {
        for (int i = 0; i < 4; i++) {
            if (node->children[i] && node->children[i]->bounds.findIntersection(entity->getCollisionBounds()).has_value()) {
                insertIntoQuadtree(node->children[i].get(), entity, depth + 1);
            }
        }
    }
}

} // namespace win
