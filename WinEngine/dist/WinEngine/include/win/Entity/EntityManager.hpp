// win/Entity/EntityManager.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <win/Entity/Entity.hpp>
#include <win/Physics/PhysicsBackend.hpp>
#include <unordered_map>
#include <memory>
#include <vector>
#include <string>
#include <algorithm>
#include <functional>
#include <queue>
#include <mutex>
#include <shared_mutex>
#include <map>
#include <set>
#include <nlohmann/json.hpp>
#include <SimpleIni.h>

namespace win {

class MapLoader;

namespace detail {
// Mutex RÉCURSIF avec l'interface attendue par std::shared_lock / std::unique_lock.
// Un std::shared_mutex n'est pas récursif : si update() tenait le verrou puis appelait
// getActiveCount() ou createEntity() (ex : une entité qui crée un projectile dans son
// update), le thread se bloquait lui-même (deadlock). Ici, le même thread peut reprendre
// le verrou autant de fois que nécessaire.
class RecursiveSharedMutex {
private:
    std::recursive_mutex m_mutex;

public:
    void lock() { m_mutex.lock(); }
    bool try_lock() { return m_mutex.try_lock(); }
    void unlock() { m_mutex.unlock(); }
    void lock_shared() { m_mutex.lock(); }
    bool try_lock_shared() { return m_mutex.try_lock(); }
    void unlock_shared() { m_mutex.unlock(); }
};
} // namespace detail

// =========================================================
// OPTIONS DE L'ENTITY MANAGER
// =========================================================
struct EntityManagerConfig {
    bool enableYSort = false;
    bool enableQuadtree = false;
    bool autoRemoveDead = true;
    bool autoRemoveInactive = false;
    bool threadSafe = false;
    size_t maxEntities = 10000;
    float updateRate = 0.f;  // 0 = chaque frame
};

// =========================================================
// ENTITY MANAGER AMÉLIORÉ
// =========================================================
class EntityManager {
private:
    // =========================================================
    // STOCKAGE
    // =========================================================
    std::unordered_map<std::string, std::unique_ptr<Entity>> m_entities;
    std::unordered_map<uint64_t, std::string> m_idToTag;
    std::vector<Entity*> m_sorted;
    std::vector<Entity*> m_toAdd;
    std::vector<uint64_t> m_toRemove;               // ids (et non tags) : un tag peut être réutilisé
    std::vector<std::unique_ptr<Entity>> m_zombies; // entités retirées/refusées, détruites après la boucle d'update
    std::vector<Entity*> m_updateList;              // copie de travail parcourue par update()

    // =========================================================
    // GROUPES
    // =========================================================
    std::unordered_map<std::string, std::vector<Entity*>> m_groups;
    std::unordered_map<std::string, std::vector<Entity*>> m_tagsIndex;

    // =========================================================
    // QUADTREE (optionnel)
    // =========================================================
    struct QuadTreeNode {
        sf::FloatRect bounds;
        std::vector<Entity*> entities;
        std::unique_ptr<QuadTreeNode> children[4];
        bool isLeaf = true;
        int maxDepth = 5;
        int maxObjects = 10;
    };
    std::unique_ptr<QuadTreeNode> m_quadtree;
    sf::FloatRect m_worldBounds;
    bool m_quadtreeDirty = true;
    std::vector<Entity*> m_quadtreeOutside;   // entités hors de m_worldBounds (absentes de l'arbre)
    static constexpr size_t kQuadtreeMinEntities = 32;   // en dessous, le balayage simple est plus rapide

    // =========================================================
    // ÉTAT
    // =========================================================
    EntityManagerConfig m_config;
    Physics::PhysicsBackend m_physicsBackend = Physics::PhysicsBackend::Legacy;
    Physics::WorldPhysics* m_worldPhysics = nullptr;
    Physics::CollisionSystem* m_collisionSystem = nullptr;
    using EntityContactPair = std::pair<uint64_t, uint64_t>;
    std::set<EntityContactPair> m_activeEntityContacts;
    std::map<EntityContactPair, size_t> m_worldContactCounts;
    std::recursive_mutex m_physicsStepMutex;
    bool m_physicsStepInProgress = false;
    bool m_sortDirty = true;
    bool m_updateInProgress = false;
    float m_updateTimer = 0.f;

    // =========================================================
    // FILE D'ATTENTE POUR CRÉATION/SUPPRESSION
    // =========================================================
    std::queue<std::function<void()>> m_pendingOperations;
    mutable detail::RecursiveSharedMutex m_mutex;
    std::mutex m_opsMutex;  // protège m_pendingOperations

    // =========================================================
    // CALLBACKS GLOBAUX
    // =========================================================
    std::function<void(Entity&)> m_onEntityAdded;
    std::function<void(Entity&)> m_onEntityRemoved;
    std::function<void(Entity&)> m_onEntityDestroyed;
    std::function<void(Entity&, Entity&)> m_onCollision;

    // =========================================================
    // STATISTIQUES
    // =========================================================
    struct Stats {
        size_t totalEntities = 0;
        size_t activeEntities = 0;
        size_t totalCollisions = 0;
        float updateTime = 0.f;
    } m_stats;

    // =========================================================
    // MÉTHODES INTERNES
    // =========================================================
    void processPendingAdditions();
    void processPendingRemovals();
    void processPendingOperations();
    void updateGroups();
    void updateTagsIndex();
    void rebuildQuadtree();
    void insertIntoQuadtree(QuadTreeNode* node, Entity* entity, int depth);
    void queryQuadtree(QuadTreeNode* node, const sf::FloatRect& bounds, std::vector<Entity*>& result);
    void clearQuadtree(QuadTreeNode* node);
    void sortEntitiesInternal();  // Renommé pour éviter conflit
    void updateSingleEntity(float dt, Entity* entity);
    std::string generateUniqueTag();
    void detachFromIndexes(Entity* entity);       // retire le pointeur de m_toAdd, m_sorted, groupes, tags
    void retire(std::unique_ptr<Entity> entity);  // détruit maintenant, ou après la boucle d'update
    void releaseZombies();
    void destroyNow(const std::string& tag);      // retrait immédiat (callbacks + index)
    static EntityContactPair makeContactPair(uint64_t a, uint64_t b);
    Entity* findWorldPhysicsEntity(const std::string& bodyTag) const;
    void dispatchContactTransition(Entity* a, Entity* b, bool began);
    void dispatchContactStay(Entity* a, Entity* b);
    void updateContactSet(const std::map<EntityContactPair, std::pair<Entity*, Entity*>>& current);
    void processWorldPhysicsContactEvents();
    void processCollisionSystemContacts();
    void processLegacyContacts();
    void endContactsForEntity(Entity* entity);
    void endAllContacts();

public:
    EntityManager();
    explicit EntityManager(const EntityManagerConfig& config);
    ~EntityManager();

    // =========================================================
    // CONFIGURATION
    // =========================================================
    void setConfig(const EntityManagerConfig& config);
    const EntityManagerConfig& getConfig() const { return m_config; }
    void setWorldBounds(const sf::FloatRect& bounds);
    void enableQuadtree(bool enable);
    void enableYSort(bool enable);
    bool isYSort() const { return m_config.enableYSort; }
    void setMaxEntities(size_t max) { m_config.maxEntities = max; }
    // The selected system must outlive this manager; switching backends unbinds all entities first.
    bool setPhysicsBackend(Physics::PhysicsBackend backend,
                           Physics::WorldPhysics* world = nullptr,
                           Physics::CollisionSystem* collisionSystem = nullptr);
    Physics::PhysicsBackend getPhysicsBackend() const { return m_physicsBackend; }
    bool configureMapLoader(MapLoader& mapLoader);

    // =========================================================
    // CRÉATION D'ENTITÉS
    // =========================================================
    template<typename T, typename... Args>
    T& createEntity(const std::string& tag, Args&&... args) {
        static_assert(std::is_base_of<Entity, T>::value, "T must derive from Entity");
        auto entity = std::make_unique<T>(std::forward<Args>(args)...);
        entity->setName(tag);
        T* raw = entity.get();
        // add() gère tout : limite maxEntities, tag déjà utilisé, ajout pendant update(), verrou.
        // L'objet reste toujours vivant après add() (dans la map, ou provisoirement refusé),
        // donc la référence renvoyée est valide.
        add(tag, std::move(entity));
        return *raw;
    }

    Entity& createEntity(const std::string& tag);
    Entity& createEntity(const std::string& tag, const sf::Vector2f& position);
    Entity& createPlayer(const std::string& tag = "player");
    Entity& createEnemy(const std::string& tag = "enemy");
    Entity& createNPC(const std::string& tag = "npc");
    Entity& createProjectile(const std::string& tag = "projectile");
    Entity& createItem(const std::string& tag = "item");

    // =========================================================
    // AJOUT / SUPPRESSION
    // =========================================================
    Entity& add(const std::string& tag, std::unique_ptr<Entity> entity);
    void remove(const std::string& tag);
    void remove(Entity* entity);
    void remove(uint64_t uniqueId);
    void removeAll();
    void clear();

    // =========================================================
    // ACCÈS
    // =========================================================
    Entity& get(const std::string& tag);
    Entity* getPtr(const std::string& tag);
    Entity* getById(uint64_t uniqueId);
    template<typename T>
    T& getAs(const std::string& tag) {
        return static_cast<T&>(get(tag));
    }

    bool exists(const std::string& tag) const;
    bool exists(uint64_t uniqueId) const;
    size_t getCount() const;
    size_t getActiveCount() const;
    bool isEmpty() const;

    std::vector<Entity*> getAll();
    std::vector<Entity*> getAllActive();
    std::vector<std::string> getAllTags() const;

    // =========================================================
    // RECHERCHE
    // =========================================================
    std::vector<Entity*> getByTag(const std::string& tag);
    std::vector<Entity*> getByTags(const std::vector<std::string>& tags, bool matchAll = true);
    std::vector<Entity*> getByType(EntityType type);
    std::vector<Entity*> getByName(const std::string& name);
    std::vector<Entity*> getInRadius(const sf::Vector2f& center, float radius);
    std::vector<Entity*> getInRect(const sf::FloatRect& rect);
    std::vector<Entity*> getInView(const sf::View& view);
    Entity* getNearest(const sf::Vector2f& point, const std::string& tag = "");
    Entity* getNearest(const sf::Vector2f& point, std::function<bool(Entity*)> filter);

    // =========================================================
    // GROUPES
    // =========================================================
    void addToGroup(const std::string& groupName, const std::string& entityTag);
    void addToGroup(const std::string& groupName, Entity* entity);
    void removeFromGroup(const std::string& groupName, const std::string& entityTag);
    void removeFromGroup(const std::string& groupName, Entity* entity);
    std::vector<Entity*> getGroup(const std::string& groupName);
    bool isInGroup(const std::string& groupName, Entity* entity) const;
    void clearGroup(const std::string& groupName);
    std::vector<std::string> getGroupNames() const;

    // =========================================================
    // TAGS MULTIPLES
    // =========================================================
    std::vector<Entity*> getByAnyTag(const std::vector<std::string>& tags);
    std::vector<Entity*> getByAllTags(const std::vector<std::string>& tags);
    void addTagToEntity(const std::string& entityTag, const std::string& tag);
    void removeTagFromEntity(const std::string& entityTag, const std::string& tag);

    // =========================================================
    // TRI
    // =========================================================
    void markSortDirty() { m_sortDirty = true; }
    void sortEntities();  // UNE SEULE DÉCLARATION
    void sortByDistance(const sf::Vector2f& point);
    void sortByHealth();
    void sortByLevel();
    void sortByCustom(std::function<bool(Entity*, Entity*)> comparator);

    // =========================================================
    // COLLISIONS
    // =========================================================
    void checkCollisions();
    std::vector<std::pair<Entity*, Entity*>> getCollisions();
    std::vector<Entity*> queryPoint(const sf::Vector2f& point);
    std::vector<Entity*> queryRect(const sf::FloatRect& rect);
    std::vector<Entity*> queryCircle(const sf::Vector2f& center, float radius);

    // =========================================================
    // RAYCAST
    // =========================================================
    struct RaycastHit {
        Entity* entity = nullptr;
        sf::Vector2f point;
        float distance = 0.f;
        bool hit = false;
    };
    RaycastHit raycast(const sf::Vector2f& origin, const sf::Vector2f& direction, float maxDistance = 10000.f);
    std::vector<RaycastHit> raycastAll(const sf::Vector2f& origin, const sf::Vector2f& direction, float maxDistance = 10000.f);

    // =========================================================
    // UPDATE / RENDER
    // =========================================================
    void update(float dt);
    // Call once after update(dt) in the owning scene; this never runs automatically.
    bool stepPhysics(float dt);
    void syncPhysics();
    void syncWorldPhysics();
    void syncCollisionSystem();
    void updateAsync(float dt);
    void render(sf::RenderWindow& window);
    void renderSorted(sf::RenderWindow& window);
    void renderDebug(sf::RenderWindow& window);
    void renderCollisions(sf::RenderWindow& window);

    // =========================================================
    // FILTRES
    // =========================================================
    std::vector<Entity*> filter(std::function<bool(Entity*)> predicate);
    void forEach(std::function<void(Entity&)> func);
    void forEachActive(std::function<void(Entity&)> func);
    void forEachInRadius(const sf::Vector2f& center, float radius, std::function<void(Entity&)> func);

    // =========================================================
    // NETTOYAGE
    // =========================================================
    void removeDeadEntities();
    void removeInactiveEntities();
    void removeOutOfBounds(const sf::FloatRect& bounds);
    void cleanup();

    // =========================================================
    // SAUVEGARDE / CHARGEMENT
    // =========================================================
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j);
    bool saveToFile(const std::string& filePath) const;
    bool loadFromFile(const std::string& filePath);
    void toIni(CSimpleIniA& ini, const std::string& section = "Entities") const;
    bool fromIni(CSimpleIniA& ini, const std::string& section = "Entities");

    // =========================================================
    // CALLBACKS
    // =========================================================
    void setOnEntityAdded(std::function<void(Entity&)> callback) { m_onEntityAdded = callback; }
    void setOnEntityRemoved(std::function<void(Entity&)> callback) { m_onEntityRemoved = callback; }
    void setOnEntityDestroyed(std::function<void(Entity&)> callback) { m_onEntityDestroyed = callback; }
    void setOnCollision(std::function<void(Entity&, Entity&)> callback) { m_onCollision = callback; }

    // =========================================================
    // STATISTIQUES
    // =========================================================
    const Stats& getStats() const { return m_stats; }
    void printStats() const;
    void resetStats();

    // =========================================================
    // UTILITAIRES
    // =========================================================
    void waitForPending();
    void clearPending();
    void setThreadSafe(bool enable) { m_config.threadSafe = enable; }
};

} // namespace win
