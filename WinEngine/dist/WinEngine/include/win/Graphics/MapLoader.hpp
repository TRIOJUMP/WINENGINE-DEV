// MapLoader.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <tmxlite/Map.hpp>
#include <tmxlite/TileLayer.hpp>
#include <tmxlite/ObjectGroup.hpp>
#include <win/Physics/PhysicsBackend.hpp>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <memory>
#include <utility>

namespace win {

// Forward declarations
class ResourceManager;
namespace Physics {
    class CollisionSystem;
    class WorldPhysics;
    enum class BodyType;
}

// =========================================================
// TYPES DE COLLISION
// =========================================================
enum class CollisionShape {
    None,
    Box,
    Circle,
    Polygon
};

// =========================================================
// DONNÉES DE COLLISION
// =========================================================
struct CollisionData {
    CollisionShape shape = CollisionShape::None;
    sf::FloatRect bounds;
    sf::Vector2f center;
    float radius = 0.f;
    std::vector<sf::Vector2f> points;
    std::string tag;
    bool isTrigger = false;
    bool enabled = true;
    float density = 1.f;
    float friction = 0.3f;
    float restitution = 0.f;
};

// =========================================================
// STRUCTURE MAP OBJECT AMÉLIORÉE
// =========================================================
struct MapObject {
    std::string name;
    std::string type;
    sf::FloatRect bounds;
    sf::Vector2f position;
    sf::Vector2f size;
    float rotation = 0.f;
    bool visible = true;
    std::unordered_map<std::string, std::string> properties;
    CollisionData collision;

    // Helper
    bool hasProperty(const std::string& key) const {
        return properties.find(key) != properties.end();
    }

    std::string getProperty(const std::string& key, const std::string& defaultValue = "") const {
        auto it = properties.find(key);
        return it != properties.end() ? it->second : defaultValue;
    }

    int getIntProperty(const std::string& key, int defaultValue = 0) const {
        auto it = properties.find(key);
        if (it != properties.end()) {
            try {
                return std::stoi(it->second);
            } catch (...) {
                return defaultValue;
            }
        }
        return defaultValue;
    }

    float getFloatProperty(const std::string& key, float defaultValue = 0.f) const {
        auto it = properties.find(key);
        if (it != properties.end()) {
            try {
                return std::stof(it->second);
            } catch (...) {
                return defaultValue;
            }
        }
        return defaultValue;
    }

    bool getBoolProperty(const std::string& key, bool defaultValue = false) const {
        auto it = properties.find(key);
        if (it != properties.end()) {
            std::string val = it->second;
            return (val == "true" || val == "1" || val == "yes");
        }
        return defaultValue;
    }
};

struct TiledRuntimeObjects {
    static constexpr const char* LayerName = "WinEngine Runtime Objects";
    static constexpr const char* EntityType = "winengine.entity";
    static constexpr const char* EntityMarkerProperty = "winengineRuntimeEntity";
    static constexpr const char* EntityTypeProperty = "entityType";
};

std::string tmxPropertyToString(const tmx::Property& property);
MapObject makeRuntimeEntityMapObject(const std::string& name,
                                     const std::string& entityType,
                                     const sf::Vector2f& localPosition);
bool isRuntimeEntityMapObject(const MapObject& object);

// =========================================================
// CONFIGURATION DU MAP LOADER
// =========================================================
struct MapLoaderConfig {
    Physics::PhysicsBackend collisionBackend = Physics::PhysicsBackend::Auto;
    // Legacy Auto-selection flags. Set collisionBackend for explicit exclusive selection.
    bool autoGenerateCollisions = true;
    bool autoGenerateWorldPhysics = false;
    bool debugCollisions = false;
    sf::Color debugColor = sf::Color(0, 255, 0, 128);
    std::string collisionLayerName = "collision";
    std::string solidTilesProperty = "solid";
    int collisionTileValue = 1;
};

// =========================================================
// MAP LOADER AMÉLIORÉ
// =========================================================
class MapLoader {
private:
    struct LayerBatch {
        int tilesetIndex = -1;
        sf::VertexArray vertices{sf::PrimitiveType::Triangles};
    };

    // Données de la map
    tmx::Map m_map;
    std::vector<sf::Texture> m_tilesets;
    std::vector<bool> m_tilesetLoaded;
    std::vector<sf::VertexArray> m_layers;
    std::vector<std::vector<LayerBatch>> m_layerBatches;
    std::vector<MapObject> m_objects;
    std::vector<CollisionData> m_collisions;
    std::string m_currentFile;

    // Transformations
    sf::Vector2f m_position = {0.f, 0.f};
    sf::Vector2f m_scale = {1.f, 1.f};
    float m_rotation = 0.f;
    sf::Shader* m_shader = nullptr;

    // Gestion des couches
    std::vector<bool> m_layerVisible;
    std::vector<std::string> m_layerNames;
    std::unordered_map<std::string, int> m_layerIndexMap;

    // Collisions
    MapLoaderConfig m_config;
    win::Physics::CollisionSystem* m_collisionSystem = nullptr;
    win::Physics::WorldPhysics* m_worldPhysics = nullptr;
    Physics::PhysicsBackend m_registeredBackend = Physics::PhysicsBackend::Legacy;
    win::Physics::CollisionSystem* m_registeredCollisionSystem = nullptr;
    win::Physics::WorldPhysics* m_registeredWorldPhysics = nullptr;
    bool m_backendConfigWarningIssued = false;
    std::vector<std::string> m_collisionTags;
    std::string m_tagPrefix;   // distingue les colliders de plusieurs cartes chargées ensemble
    std::unordered_map<std::string, std::vector<std::function<void(const MapObject&)>>> m_typeHandlers;

    std::string colliderTagFor(const std::string& tag, size_t index) const {
        return m_tagPrefix + (tag.empty() ? std::string("col") : tag) + "_" + std::to_string(index);
    }

    // Enregistre une collision de carte dans Box2D (statique). Les zones "trigger" deviennent des
    // capteurs (elles ne bloquent pas). Renvoie true si quelque chose a été créé.
    bool registerInWorldPhysics(const std::string& tag, const CollisionData& col);
    bool registerInCollisionSystem(const std::string& tag, const CollisionData& col);
    Physics::PhysicsBackend configuredCollisionBackend();
    void dispatchObjects();

    // Callbacks
    std::function<void(const MapObject&)> m_onObjectLoaded;
    std::function<void(const CollisionData&)> m_onCollisionGenerated;

    // Cache des textures depuis ResourceManager
    win::ResourceManager* m_resourceManager = nullptr;
    std::unordered_map<std::string, sf::Texture> m_cachedTextures;

    // Méthodes privées
    void buildLayers();
    void parseProperties(const std::vector<tmx::Property>& props,
                         std::unordered_map<std::string, std::string>& out);
    void generateCollisionsFromTiles();
    void generateCollisionsFromObjects();
    void generateCollisionFromTile(int x, int y, int tileId, const sf::FloatRect& tileBounds);
    void addCollision(const CollisionData& collision);
    bool isTileSolid(int tileId) const;
    sf::Texture* getTexture(const std::string& path);

public:
    MapLoader() = default;
    ~MapLoader();

    // =========================================================
    // CHARGEMENT
    // =========================================================
    bool load(const std::string& filePath);
    bool loadFromManager(const std::string& name, win::ResourceManager& manager);
    bool reload();
    // Replaces the reserved runtime-object layer in the loaded TMX document.
    // Point and rectangle objects are supported; output must remain beside the source map.
    bool saveRuntimeObjects(const std::vector<MapObject>& objects,
                            const std::string& outputPath = {},
                            std::string* error = nullptr) const;
    void setMap(const std::string& filePath);
    void unload();
    const std::string& getCurrentFile() const { return m_currentFile; }

    // =========================================================
    // RESSOURCE MANAGER
    // =========================================================
    void setResourceManager(win::ResourceManager& manager) { m_resourceManager = &manager; }
    void cacheTexture(const std::string& key, const sf::Texture& texture);

    // =========================================================
    // CONFIGURATION
    // =========================================================
    void setConfig(const MapLoaderConfig& config);
    MapLoaderConfig& getConfig() { return m_config; }

    void setCollisionSystem(win::Physics::CollisionSystem* system);
    void setWorldPhysics(win::Physics::WorldPhysics* physics);
    bool setPhysicsBackend(Physics::PhysicsBackend backend,
                           win::Physics::WorldPhysics* world = nullptr,
                           win::Physics::CollisionSystem* collisionSystem = nullptr);
    win::Physics::CollisionSystem* getCollisionSystem() const { return m_collisionSystem; }
    win::Physics::WorldPhysics* getWorldPhysics() const { return m_worldPhysics; }

    // OBLIGATOIRE si plusieurs MapLoader partagent le même système de collision :
    // sans préfixe, deux cartes créent des colliders de même nom et la seconde efface la première.
    void setColliderTagPrefix(const std::string& prefix);
    const std::string& getColliderTagPrefix() const { return m_tagPrefix; }

    // =========================================================
    // TRANSFORMATIONS
    // =========================================================
    void setPosition(float x, float y);
    void setPosition(const sf::Vector2f& pos);
    void setScale(float x, float y);
    void setScale(const sf::Vector2f& scale);
    void setRotation(float angle);
    sf::Vector2f getPosition() const { return m_position; }
    sf::Vector2f getScale() const { return m_scale; }
    float getRotation() const { return m_rotation; }
    // The transform matches rendering: rotate, scale, then translate.
    sf::Vector2f toWorld(const sf::Vector2f& local) const;
    sf::Vector2f toLocal(const sf::Vector2f& world) const;
    CollisionData toWorldCollision(const CollisionData& local) const;
    MapObject toWorldObject(const MapObject& local) const;

    // =========================================================
    // SHADER
    // =========================================================
    void setShader(sf::Shader* shader);
    void clearShader();

    // =========================================================
    // INFORMATIONS
    // =========================================================
    sf::Vector2f getMapSize() const;
    sf::Vector2u getTileSize() const;
    sf::Vector2u getTileCount() const;
    int getLayerCount() const;
    bool isLoaded() const;
    sf::Vector2f worldToTile(const sf::Vector2f& worldPos) const;
    sf::Vector2f tileToWorld(int tileX, int tileY) const;
    int getTileIdAt(int x, int y, int layer = 0) const;

    // =========================================================
    // GESTION DES COUCHES
    // =========================================================
    void setLayerVisible(int index, bool visible);
    void setLayerVisible(const std::string& name, bool visible);
    bool isLayerVisible(int index) const;
    int getLayerIndex(const std::string& name) const;
    const std::vector<std::string>& getLayerNames() const;

    // =========================================================
    // OBJETS
    // =========================================================
    const std::vector<MapObject>& getObjects() const;
    std::vector<MapObject> getObjectsByType(const std::string& type) const;
    std::vector<MapObject> getObjectsByName(const std::string& name) const;
    std::vector<MapObject> getObjectsByProperty(const std::string& key, const std::string& value) const;
    void onObjectType(const std::string& type, std::function<void(const MapObject&)> handler) {
        m_typeHandlers[type].push_back(std::move(handler));
    }
    void clearObjectTypeHandlers() { m_typeHandlers.clear(); }

    // =========================================================
    // COLLISIONS
    // =========================================================
    const std::vector<CollisionData>& getCollisions() const { return m_collisions; }
    void generateCollisions();
    void clearCollisions();
    // Ajoute une collision (coordonnées locales à la carte), retirée avec la carte.
    void addCustomCollision(const CollisionData& collision) { addCollision(collision); }
    void applyCollisionsToSystem();
    void removeCollisionsFromSystem();
    void updateCollisionsPosition();
    void setDebugCollisions(bool enabled) { m_config.debugCollisions = enabled; }

    // =========================================================
    // RENDU
    // =========================================================
    void render(sf::RenderWindow& window);
    void renderLayer(sf::RenderWindow& window, int index);
    void renderLayer(sf::RenderWindow& window, const std::string& name);
    void renderCollisions(sf::RenderWindow& window);
    void renderDebug(sf::RenderWindow& window);

    // =========================================================
    // CALLBACKS
    // =========================================================
    void onObjectLoaded(std::function<void(const MapObject&)> callback) { m_onObjectLoaded = callback; }
    void onCollisionGenerated(std::function<void(const CollisionData&)> callback) { m_onCollisionGenerated = callback; }
};

} // namespace win