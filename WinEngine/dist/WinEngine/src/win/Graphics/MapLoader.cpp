// win/Graphics/MapLoader.cpp
#include "win/Graphics/MapLoader.hpp"
#include "win/Resources/ResourceManager.hpp"
#include "win/Physics/CollisionSystem.hpp"
#include "win/Physics/WorldPhysics.hpp"
#include <iostream>
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <atomic>
#include <pugixml.hpp>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace win {

namespace {

std::atomic<uint64_t> g_tmxSaveTempCounter{0};

std::string tmxNumber(float value) {
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::setprecision(std::numeric_limits<float>::max_digits10) << value;
    return stream.str();
}

void findTmxIds(pugi::xml_node parent, int& maxLayerId, int& maxObjectId) {
    for (pugi::xml_node node = parent.first_child(); node; node = node.next_sibling()) {
        const std::string name = node.name();
        if (name == "layer" || name == "objectgroup" || name == "imagelayer" || name == "group") {
            maxLayerId = std::max(maxLayerId, node.attribute("id").as_int(-1));
        } else if (name == "object") {
            maxObjectId = std::max(maxObjectId, node.attribute("id").as_int(-1));
        }
        findTmxIds(node, maxLayerId, maxObjectId);
    }
}

bool replaceTmxFile(const std::filesystem::path& source,
                    const std::filesystem::path& destination,
                    std::string& error) {
#ifdef _WIN32
    if (MoveFileExW(source.c_str(), destination.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return true;
    }
    error = "Unable to replace destination TMX file (Windows error " +
            std::to_string(GetLastError()) + ")";
    return false;
#else
    std::error_code ec;
    std::filesystem::rename(source, destination, ec);
    if (!ec) return true;
    error = "Unable to replace destination TMX file: " + ec.message();
    return false;
#endif
}

std::string propertyToString(const tmx::Property& prop) {
    switch (prop.getType()) {
        case tmx::Property::Type::Boolean:
            return prop.getBoolValue() ? "true" : "false";
        case tmx::Property::Type::Int:
        case tmx::Property::Type::Object:
            return std::to_string(prop.getIntValue());
        case tmx::Property::Type::Float:
            return std::to_string(prop.getFloatValue());
        case tmx::Property::Type::String:
            return prop.getStringValue();
        case tmx::Property::Type::File:
            return prop.getFileValue();
        case tmx::Property::Type::Colour: {
            const auto& c = prop.getColourValue();
            return std::to_string(static_cast<int>(c.r)) + "," +
                   std::to_string(static_cast<int>(c.g)) + "," +
                   std::to_string(static_cast<int>(c.b)) + "," +
                   std::to_string(static_cast<int>(c.a));
        }
        default:
            return "";
    }
}

bool hasPolygonArea(const std::vector<sf::Vector2f>& points);

bool toPhysicsShapeData(const CollisionData& source, Physics::CollisionShapeData& shape) {
    switch (source.shape) {
        case CollisionShape::Box:
            shape.type = Physics::CollisionShape::Box;
            shape.size = source.bounds.size;
            shape.offset = source.bounds.position + source.bounds.size * 0.5f;
            return shape.size.x > 0.f && shape.size.y > 0.f;
        case CollisionShape::Circle:
            shape.type = Physics::CollisionShape::Circle;
            shape.radius = source.radius;
            shape.offset = source.center;
            return shape.radius > 0.f;
        case CollisionShape::Polygon: {
            if (source.points.size() < 3) return false;
            float minX = source.points.front().x;
            float maxX = minX;
            float minY = source.points.front().y;
            float maxY = minY;
            for (const auto& point : source.points) {
                minX = std::min(minX, point.x);
                maxX = std::max(maxX, point.x);
                minY = std::min(minY, point.y);
                maxY = std::max(maxY, point.y);
            }
            shape.type = Physics::CollisionShape::Polygon;
            shape.offset = {(minX + maxX) * 0.5f, (minY + maxY) * 0.5f};
            shape.vertices.reserve(source.points.size());
            for (const auto& point : source.points) {
                shape.vertices.push_back(point - shape.offset);
            }
            return hasPolygonArea(shape.vertices);
        }
        case CollisionShape::None:
            return false;
    }
    return false;
}

bool hasPolygonArea(const std::vector<sf::Vector2f>& points) {
    if (points.size() < 3) return false;
    float area = 0.f;
    for (size_t i = 0; i < points.size(); ++i) {
        const auto& a = points[i];
        const auto& b = points[(i + 1) % points.size()];
        area += a.x * b.y - b.x * a.y;
    }
    return std::abs(area) > 1e-6f;
}

bool isConvexPolygon(const std::vector<sf::Vector2f>& points) {
    if (!hasPolygonArea(points)) return false;
    float sign = 0.f;
    for (size_t i = 0; i < points.size(); ++i) {
        const auto& a = points[i];
        const auto& b = points[(i + 1) % points.size()];
        const auto& c = points[(i + 2) % points.size()];
        const float cross = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
        if (std::abs(cross) < 1e-6f) continue;
        if (sign == 0.f) sign = cross;
        else if ((cross > 0.f) != (sign > 0.f)) return false;
    }
    return sign != 0.f;
}

void rotationSinCos(float degrees, float& sine, float& cosine) {
    float angle = std::fmod(degrees, 360.f);
    if (angle < 0.f) angle += 360.f;
    if (angle == 0.f) { sine = 0.f; cosine = 1.f; }
    else if (angle == 90.f) { sine = 1.f; cosine = 0.f; }
    else if (angle == 180.f) { sine = 0.f; cosine = -1.f; }
    else if (angle == 270.f) { sine = -1.f; cosine = 0.f; }
    else {
        const float radians = angle * 3.14159265358979323846f / 180.f;
        sine = std::sin(radians);
        cosine = std::cos(radians);
    }
}

sf::Vector2f rotatePoint(const sf::Vector2f& point, float angleDegrees) {
    float sine = 0.f;
    float cosine = 1.f;
    rotationSinCos(angleDegrees, sine, cosine);
    return {point.x * cosine - point.y * sine, point.x * sine + point.y * cosine};
}

bool isQuarterTurn(float degrees) {
    return std::fmod(degrees, 90.f) == 0.f;
}

sf::FloatRect boundsOf(const std::vector<sf::Vector2f>& points) {
    if (points.empty()) return {};
    sf::Vector2f minimum = points.front();
    sf::Vector2f maximum = points.front();
    for (const auto& point : points) {
        minimum.x = std::min(minimum.x, point.x);
        minimum.y = std::min(minimum.y, point.y);
        maximum.x = std::max(maximum.x, point.x);
        maximum.y = std::max(maximum.y, point.y);
    }
    return {minimum, maximum - minimum};
}

std::vector<sf::Vector2f> cornersOf(const sf::FloatRect& rect) {
    return {rect.position, {rect.position.x + rect.size.x, rect.position.y},
            rect.position + rect.size, {rect.position.x, rect.position.y + rect.size.y}};
}

} // namespace

std::string tmxPropertyToString(const tmx::Property& property) {
    return propertyToString(property);
}

MapObject makeRuntimeEntityMapObject(const std::string& name,
                                     const std::string& entityType,
                                     const sf::Vector2f& localPosition) {
    MapObject object;
    object.name = name;
    object.type = TiledRuntimeObjects::EntityType;
    object.position = localPosition;
    object.bounds = sf::FloatRect(localPosition, {});
    object.properties[TiledRuntimeObjects::EntityTypeProperty] = entityType;
    object.properties[TiledRuntimeObjects::EntityMarkerProperty] = "true";
    return object;
}

bool isRuntimeEntityMapObject(const MapObject& object) {
    return object.type == TiledRuntimeObjects::EntityType &&
           object.getBoolProperty(TiledRuntimeObjects::EntityMarkerProperty, false);
}

sf::Vector2f MapLoader::toWorld(const sf::Vector2f& local) const {
    const sf::Vector2f rotated = rotatePoint(local, m_rotation);
    return {m_position.x + rotated.x * m_scale.x,
            m_position.y + rotated.y * m_scale.y};
}

sf::Vector2f MapLoader::toLocal(const sf::Vector2f& world) const {
    if (m_scale.x == 0.f || m_scale.y == 0.f) return {0.f, 0.f};
    const sf::Vector2f scaled{(world.x - m_position.x) / m_scale.x,
                              (world.y - m_position.y) / m_scale.y};
    return rotatePoint(scaled, -m_rotation);
}

CollisionData MapLoader::toWorldCollision(const CollisionData& local) const {
    CollisionData world = local;
    if (local.shape == CollisionShape::Box) {
        std::vector<sf::Vector2f> points = cornersOf(local.bounds);
        for (auto& point : points) point = toWorld(point);
        world.bounds = boundsOf(points);
        world.center = world.bounds.position + world.bounds.size * 0.5f;
        if (!isQuarterTurn(m_rotation)) {
            world.shape = CollisionShape::Polygon;
            world.points = std::move(points);
        }
    } else if (local.shape == CollisionShape::Circle) {
        world.center = toWorld(local.center);
        if (std::abs(std::abs(m_scale.x) - std::abs(m_scale.y)) <= 1e-3f) {
            world.radius = local.radius * std::abs(m_scale.x);
            world.bounds = {world.center - sf::Vector2f(world.radius, world.radius),
                            {world.radius * 2.f, world.radius * 2.f}};
        } else {
            world.shape = CollisionShape::Polygon;
            world.points.clear();
            constexpr size_t ellipseSegments = 8;
            world.points.reserve(ellipseSegments);
            for (size_t i = 0; i < ellipseSegments; ++i) {
                const float angle = static_cast<float>(i) *
                    (2.f * 3.14159265358979323846f / static_cast<float>(ellipseSegments));
                const sf::Vector2f point{
                    local.center.x + std::cos(angle) * local.radius,
                    local.center.y + std::sin(angle) * local.radius
                };
                world.points.push_back(toWorld(point));
            }
            world.bounds = boundsOf(world.points);
            world.center = world.bounds.position + world.bounds.size * 0.5f;
        }
    } else if (local.shape == CollisionShape::Polygon) {
        for (auto& point : world.points) point = toWorld(point);
        world.bounds = boundsOf(world.points);
        world.center = world.bounds.position + world.bounds.size * 0.5f;
    }
    return world;
}

MapObject MapLoader::toWorldObject(const MapObject& local) const {
    MapObject world = local;
    std::vector<sf::Vector2f> points = cornersOf(local.bounds);
    for (auto& point : points) point = toWorld(point);
    world.bounds = boundsOf(points);
    world.position = world.bounds.position;
    world.size = world.bounds.size;
    world.rotation = local.rotation + m_rotation;
    if (local.collision.shape != CollisionShape::None) {
        world.collision = toWorldCollision(local.collision);
    }
    return world;
}

void MapLoader::dispatchObjects() {
    if (m_typeHandlers.empty()) return;
    const std::vector<MapObject> objects = m_objects;
    const auto handlers = m_typeHandlers;
    for (const auto& object : objects) {
        const MapObject world = toWorldObject(object);
        for (const std::string& key : {object.type, std::string("*")}) {
            const auto found = handlers.find(key);
            if (found == handlers.end() || (key == "*" && object.type == "*")) continue;
            for (const auto& handler : found->second) handler(world);
        }
    }
}

// =========================================================
// CONSTRUCTEUR / DESTRUCTEUR
// =========================================================
MapLoader::~MapLoader() {
    removeCollisionsFromSystem();
}

void MapLoader::setConfig(const MapLoaderConfig& config) {
    m_config = config;
    m_backendConfigWarningIssued = false;
    applyCollisionsToSystem();
}

void MapLoader::setCollisionSystem(Physics::CollisionSystem* system) {
    m_collisionSystem = system;
    applyCollisionsToSystem();
}

void MapLoader::setWorldPhysics(Physics::WorldPhysics* physics) {
    m_worldPhysics = physics;
    applyCollisionsToSystem();
}

bool MapLoader::setPhysicsBackend(Physics::PhysicsBackend backend,
                                  Physics::WorldPhysics* world,
                                  Physics::CollisionSystem* collisionSystem) {
    if (backend == Physics::PhysicsBackend::Auto ||
        (backend == Physics::PhysicsBackend::WorldPhysics && !world) ||
        (backend == Physics::PhysicsBackend::CollisionSystem && !collisionSystem)) {
        return false;
    }

    m_config.collisionBackend = backend;
    m_worldPhysics = backend == Physics::PhysicsBackend::WorldPhysics ? world : nullptr;
    m_collisionSystem =
        backend == Physics::PhysicsBackend::CollisionSystem ? collisionSystem : nullptr;
    m_backendConfigWarningIssued = false;
    applyCollisionsToSystem();
    return true;
}

// =========================================================
// PARSE PROPERTIES
// =========================================================
void MapLoader::parseProperties(const std::vector<tmx::Property>& props,
                                 std::unordered_map<std::string, std::string>& out) {
    for (const auto& prop : props) {
        out[prop.getName()] = propertyToString(prop);
    }
}

// =========================================================
// TEXTURE CACHE
// =========================================================
sf::Texture* MapLoader::getTexture(const std::string& path) {
    if (path.empty()) return nullptr;

    if (m_resourceManager) {
        std::string key = std::filesystem::path(path).stem().string();
        if (m_resourceManager->hasTexture(key)) {
            return &m_resourceManager->getTexture(key);
        }
    }

    auto it = m_cachedTextures.find(path);
    if (it != m_cachedTextures.end()) {
        return &it->second;
    }

    sf::Texture tex;
    if (tex.loadFromFile(path)) {
        m_cachedTextures[path] = std::move(tex);
        return &m_cachedTextures[path];
    }

    if (!m_currentFile.empty()) {
        std::filesystem::path fallbackPath = std::filesystem::path(m_currentFile).parent_path() / path;
        std::string fallbackStr = fallbackPath.lexically_normal().string();
        auto itFallback = m_cachedTextures.find(fallbackStr);
        if (itFallback != m_cachedTextures.end()) {
            return &itFallback->second;
        }
        if (tex.loadFromFile(fallbackStr)) {
            m_cachedTextures[path] = std::move(tex);
            return &m_cachedTextures[path];
        }
    }

    return nullptr;
}

void MapLoader::cacheTexture(const std::string& key, const sf::Texture& texture) {
    m_cachedTextures[key] = texture;
}

// =========================================================
// BUILD LAYERS
// =========================================================
void MapLoader::buildLayers() {
    m_layers.clear();
    m_layerBatches.clear();
    m_objects.clear();
    m_layerVisible.clear();
    m_layerNames.clear();
    m_layerIndexMap.clear();
    m_tilesets.clear();
    m_tilesetLoaded.clear();

    const auto& mapTilesets = m_map.getTilesets();
    m_tilesets.resize(mapTilesets.size());
    m_tilesetLoaded.assign(mapTilesets.size(), false);

    bool anyTilesetLoaded = false;
    for (size_t ts = 0; ts < mapTilesets.size(); ++ts) {
        sf::Texture* tex = getTexture(mapTilesets[ts].getImagePath());
        if (tex) {
            m_tilesets[ts] = *tex;
            m_tilesets[ts].setSmooth(false);
            m_tilesetLoaded[ts] = true;
            anyTilesetLoaded = true;
        } else if (!mapTilesets[ts].getImagePath().empty()) {
            std::cerr << "[MapLoader] Erreur: Impossible de charger "
                      << mapTilesets[ts].getImagePath() << std::endl;
        }
    }

    int tileW = static_cast<int>(m_map.getTileSize().x);
    int tileH = static_cast<int>(m_map.getTileSize().y);
    int mapW = static_cast<int>(m_map.getTileCount().x);
    int mapH = static_cast<int>(m_map.getTileCount().y);

    // Parcourir toutes les couches (index aligné 1:1 avec m_map.getLayers())
    for (size_t li = 0; li < m_map.getLayers().size(); li++) {
        const auto& layer = m_map.getLayers()[li];
        std::string layerName = layer->getName();

        m_layerNames.push_back(layerName);
        m_layerVisible.push_back(layer->getVisible());
        m_layerIndexMap[layerName] = static_cast<int>(li);

        std::vector<LayerBatch> batches;
        sf::VertexArray combinedVa(sf::PrimitiveType::Triangles);

        // Couche de tuiles
        if (layer->getType() == tmx::Layer::Type::Tile && anyTilesetLoaded) {
            const auto& tileLayer = layer->getLayerAs<tmx::TileLayer>();
            const auto& tiles = tileLayer.getTiles();

            for (int y = 0; y < mapH; y++) {
                for (int x = 0; x < mapW; x++) {
                    size_t index = static_cast<size_t>(y * mapW + x);
                    if (index >= tiles.size()) continue;

                    uint32_t globalTileId = tiles[index].ID;
                    if (globalTileId == 0) continue;

                    // Trouver le tileset correspondant
                    int tilesetIdx = -1;
                    int localId = 0;
                    for (size_t ts = 0; ts < mapTilesets.size(); ts++) {
                        const auto& tileset = mapTilesets[ts];
                        if (globalTileId >= tileset.getFirstGID() &&
                            globalTileId < tileset.getFirstGID() + tileset.getTileCount()) {
                            tilesetIdx = static_cast<int>(ts);
                            localId = static_cast<int>(globalTileId - tileset.getFirstGID());
                            break;
                        }
                    }
                    if (tilesetIdx < 0 || !m_tilesetLoaded[tilesetIdx]) continue;

                    const auto& tileset = mapTilesets[tilesetIdx];
                    int columns = static_cast<int>(tileset.getColumnCount());
                    if (columns <= 0) continue;

                    int tu = localId % columns;
                    int tv = localId / columns;

                    float texX = static_cast<float>(tu * tileset.getTileSize().x);
                    float texY = static_cast<float>(tv * tileset.getTileSize().y);
                    float texW = static_cast<float>(tileset.getTileSize().x);
                    float texH = static_cast<float>(tileset.getTileSize().y);

                    float posX = static_cast<float>(x * tileW);
                    float posY = static_cast<float>(y * tileH);

                    sf::Vector2f uv0(texX, texY);
                    sf::Vector2f uv1(texX + texW, texY);
                    sf::Vector2f uv2(texX + texW, texY + texH);
                    sf::Vector2f uv3(texX, texY + texH);

                    std::uint8_t flags = tiles[index].flipFlags;
                    if (flags & tmx::TileLayer::FlipFlag::Diagonal) {
                        std::swap(uv1, uv3);
                    }
                    if (flags & tmx::TileLayer::FlipFlag::Horizontal) {
                        std::swap(uv0, uv1);
                        std::swap(uv3, uv2);
                    }
                    if (flags & tmx::TileLayer::FlipFlag::Vertical) {
                        std::swap(uv0, uv3);
                        std::swap(uv1, uv2);
                    }

                    sf::Vertex v0, v1, v2, v3;
                    v0.position = {posX, posY};
                    v1.position = {posX + static_cast<float>(tileW), posY};
                    v2.position = {posX + static_cast<float>(tileW), posY + static_cast<float>(tileH)};
                    v3.position = {posX, posY + static_cast<float>(tileH)};

                    v0.texCoords = uv0;
                    v1.texCoords = uv1;
                    v2.texCoords = uv2;
                    v3.texCoords = uv3;

                    // Trouver ou créer le batch pour ce tileset
                    sf::VertexArray* targetVa = nullptr;
                    for (auto& batch : batches) {
                        if (batch.tilesetIndex == tilesetIdx) {
                            targetVa = &batch.vertices;
                            break;
                        }
                    }
                    if (!targetVa) {
                        batches.push_back(LayerBatch{tilesetIdx, sf::VertexArray(sf::PrimitiveType::Triangles)});
                        targetVa = &batches.back().vertices;
                    }

                    targetVa->append(v0); targetVa->append(v1); targetVa->append(v2);
                    targetVa->append(v0); targetVa->append(v2); targetVa->append(v3);

                    combinedVa.append(v0); combinedVa.append(v1); combinedVa.append(v2);
                    combinedVa.append(v0); combinedVa.append(v2); combinedVa.append(v3);
                }
            }
        }
        // Couche d'objets
        else if (layer->getType() == tmx::Layer::Type::Object) {
            const auto& objLayer = layer->getLayerAs<tmx::ObjectGroup>();
            for (const auto& obj : objLayer.getObjects()) {
                MapObject mo;
                mo.name = obj.getName();
                mo.type = obj.getType();
                mo.position = {obj.getPosition().x, obj.getPosition().y};
                mo.size = {obj.getAABB().width, obj.getAABB().height};
                mo.rotation = obj.getRotation();
                mo.visible = obj.visible();
                mo.bounds = sf::FloatRect(mo.position, mo.size);
                parseProperties(obj.getProperties(), mo.properties);

                if (mo.hasProperty("collision") || mo.type == "collision") {
                    const auto shape = obj.getShape();
                    const auto rotateObjectPoint = [&mo](const sf::Vector2f& point) {
                        return mo.position + rotatePoint(point - mo.position, mo.rotation);
                    };
                    if (shape == tmx::Object::Shape::Ellipse) {
                        mo.collision.bounds = mo.bounds;
                        if (std::abs(mo.size.x - mo.size.y) < 1e-3f) {
                            mo.collision.shape = CollisionShape::Circle;
                            mo.collision.radius = mo.size.x * 0.5f;
                            mo.collision.center = rotateObjectPoint(mo.position + mo.size * 0.5f);
                        } else {
                            mo.collision.shape = CollisionShape::Polygon;
                            constexpr size_t ellipseSegments = 8;
                            mo.collision.points.reserve(ellipseSegments);
                            const sf::Vector2f center = mo.position + mo.size * 0.5f;
                            for (size_t i = 0; i < ellipseSegments; ++i) {
                                const float angle = static_cast<float>(i) *
                                    (2.f * 3.14159265358979323846f / static_cast<float>(ellipseSegments));
                                const sf::Vector2f point{
                                    center.x + std::cos(angle) * mo.size.x * 0.5f,
                                    center.y + std::sin(angle) * mo.size.y * 0.5f
                                };
                                mo.collision.points.push_back(rotateObjectPoint(point));
                            }
                        }
                    } else if (shape == tmx::Object::Shape::Polygon && !obj.getPoints().empty()) {
                        mo.collision.shape = CollisionShape::Polygon;
                        mo.collision.bounds = mo.bounds;
                        mo.collision.points.reserve(obj.getPoints().size());
                        for (const auto& pt : obj.getPoints()) {
                            mo.collision.points.push_back(
                                rotateObjectPoint({mo.position.x + pt.x, mo.position.y + pt.y}));
                        }
                    } else if (std::abs(mo.rotation) > 1e-3f) {
                        mo.collision.shape = CollisionShape::Polygon;
                        mo.collision.bounds = mo.bounds;
                        const sf::Vector2f topLeft = mo.position;
                        const sf::Vector2f bottomRight = mo.position + mo.size;
                        mo.collision.points = {
                            rotateObjectPoint(topLeft),
                            rotateObjectPoint({bottomRight.x, topLeft.y}),
                            rotateObjectPoint(bottomRight),
                            rotateObjectPoint({topLeft.x, bottomRight.y})
                        };
                    } else {
                        mo.collision.shape = CollisionShape::Box;
                        mo.collision.bounds = mo.bounds;
                    }

                    mo.collision.tag = mo.getProperty("collisionTag", mo.name.empty() ? mo.type : mo.name);
                    mo.collision.isTrigger = mo.getBoolProperty("isTrigger", mo.getBoolProperty("trigger", false));
                    mo.collision.density = mo.getFloatProperty("density", 1.f);
                    mo.collision.friction = mo.getFloatProperty("friction", 0.3f);
                    mo.collision.restitution = mo.getFloatProperty("restitution", 0.f);
                }

                m_objects.push_back(mo);

                if (m_onObjectLoaded) m_onObjectLoaded(mo);
            }
        }

        // Toujours garder m_layers, m_layerBatches, m_layerNames et m_layerVisible synchronisés
        m_layers.push_back(std::move(combinedVa));
        m_layerBatches.push_back(std::move(batches));
    }
}

// =========================================================
// COLLISION DÉTECTION SUR TILES
// =========================================================
bool MapLoader::isTileSolid(int tileId) const {
    for (const auto& tileset : m_map.getTilesets()) {
        uint32_t firstGID = tileset.getFirstGID();
        uint32_t tileCount = tileset.getTileCount();

        if (tileId >= static_cast<int>(firstGID) &&
            tileId < static_cast<int>(firstGID + tileCount)) {

            uint32_t localId = static_cast<uint32_t>(tileId) - firstGID;

            for (const auto& tile : tileset.getTiles()) {
                if (tile.ID == localId) {
                    for (const auto& prop : tile.properties) {
                        if (prop.getName() == m_config.solidTilesProperty) {
                            std::string val = propertyToString(prop);
                            if (val == "true" || val == "1" || val == "yes") {
                                return true;
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

void MapLoader::generateCollisionFromTile(int x, int y, int tileId, const sf::FloatRect& tileBounds) {
    if (!isTileSolid(tileId)) return;

    CollisionData collision;
    collision.shape = CollisionShape::Box;
    collision.bounds = tileBounds;
    collision.tag = "tile_" + std::to_string(x) + "_" + std::to_string(y);
    collision.enabled = true;

    addCollision(collision);
}

void MapLoader::generateCollisionsFromTiles() {
    if (m_map.getLayers().empty()) return;

    int tileW = static_cast<int>(m_map.getTileSize().x);
    int tileH = static_cast<int>(m_map.getTileSize().y);
    int mapW = static_cast<int>(m_map.getTileCount().x);
    int mapH = static_cast<int>(m_map.getTileCount().y);

    for (const auto& layer : m_map.getLayers()) {
        if (layer->getType() != tmx::Layer::Type::Tile) continue;
        if (layer->getName() != m_config.collisionLayerName) continue;

        const auto& tileLayer = layer->getLayerAs<tmx::TileLayer>();
        const auto& tiles = tileLayer.getTiles();

        for (int y = 0; y < mapH; y++) {
            for (int x = 0; x < mapW; x++) {
                size_t index = static_cast<size_t>(y * mapW + x);
                if (index >= tiles.size()) continue;

                uint32_t tileId = tiles[index].ID;
                if (tileId == 0) continue;

                sf::FloatRect tileBounds(
                    {static_cast<float>(x * tileW), static_cast<float>(y * tileH)},
                    {static_cast<float>(tileW), static_cast<float>(tileH)}
                );

                generateCollisionFromTile(x, y, static_cast<int>(tileId), tileBounds);
            }
        }
    }
}

void MapLoader::generateCollisionsFromObjects() {
    for (const auto& obj : m_objects) {
        if (obj.hasProperty("collision") || obj.type == "collision") {
            CollisionData collision = obj.collision;
            if (collision.shape == CollisionShape::None) {
                collision.shape = CollisionShape::Box;
                collision.bounds = obj.bounds;
            }
            collision.tag = obj.getProperty("collisionTag", obj.name.empty() ? obj.type : obj.name);
            collision.isTrigger = obj.getBoolProperty("isTrigger", obj.getBoolProperty("trigger", false));
            collision.density = obj.getFloatProperty("density", 1.f);
            collision.friction = obj.getFloatProperty("friction", 0.3f);
            collision.restitution = obj.getFloatProperty("restitution", 0.f);

            addCollision(collision);
        }
    }
}

// =========================================================
// AJOUT D'UNE COLLISION
// =========================================================
void MapLoader::addCollision(const CollisionData& collision) {
    m_collisions.push_back(collision);

    if (m_onCollisionGenerated) m_onCollisionGenerated(collision);

    std::string colliderTag = colliderTagFor(collision.tag, m_collisions.size() - 1);
    Physics::PhysicsBackend backend = configuredCollisionBackend();
    if (m_registeredBackend != Physics::PhysicsBackend::Legacy) {
        if (backend != m_registeredBackend) {
            std::cerr << "[MapLoader] Backend de collision modifie pendant l'enregistrement; "
                         "la collision n'a pas ete enregistree." << std::endl;
            return;
        }
        backend = m_registeredBackend;
    }

    const bool registered =
        backend == Physics::PhysicsBackend::CollisionSystem
            ? registerInCollisionSystem(colliderTag, collision)
            : backend == Physics::PhysicsBackend::WorldPhysics
                  ? registerInWorldPhysics(colliderTag, collision)
                  : false;
    if (registered) {
        m_registeredBackend = backend;
        if (backend == Physics::PhysicsBackend::CollisionSystem) {
            if (!m_registeredCollisionSystem) m_registeredCollisionSystem = m_collisionSystem;
        } else {
            if (!m_registeredWorldPhysics) m_registeredWorldPhysics = m_worldPhysics;
        }
        m_collisionTags.push_back(colliderTag);
    }
}

Physics::PhysicsBackend MapLoader::configuredCollisionBackend() {
    if (m_config.collisionBackend != Physics::PhysicsBackend::Auto) {
        return m_config.collisionBackend;
    }
    if (m_config.autoGenerateCollisions && m_config.autoGenerateWorldPhysics) {
        if (!m_backendConfigWarningIssued) {
            std::cerr << "[MapLoader] Les deux backends sont demandes; WorldPhysics est selectionne "
                         "et autoGenerateCollisions est ignore."
                      << std::endl;
            m_backendConfigWarningIssued = true;
        }
        return Physics::PhysicsBackend::WorldPhysics;
    }
    if (m_config.autoGenerateCollisions) return Physics::PhysicsBackend::CollisionSystem;
    if (m_config.autoGenerateWorldPhysics) return Physics::PhysicsBackend::WorldPhysics;
    return Physics::PhysicsBackend::Legacy;
}

bool MapLoader::registerInCollisionSystem(const std::string& tag, const CollisionData& collision) {
    auto* system = m_registeredBackend == Physics::PhysicsBackend::CollisionSystem && m_registeredCollisionSystem
                       ? m_registeredCollisionSystem
                       : m_collisionSystem;
    if (!system || !collision.enabled) return false;

    const CollisionData worldCollision = toWorldCollision(collision);
    Physics::CollisionShapeData shape;
    if (!toPhysicsShapeData(worldCollision, shape)) return false;
    const sf::Vector2f center = shape.offset;
    const auto bodyType = collision.isTrigger ? Physics::BodyType::Trigger : Physics::BodyType::Static;
    Physics::Collider* collider = nullptr;

    if (shape.type == Physics::CollisionShape::Box) {
        collider = system->addBox(tag, shape.size, center, bodyType);
    } else if (shape.type == Physics::CollisionShape::Circle) {
        collider = system->addCircle(tag, shape.radius, center, bodyType);
    } else if (shape.type == Physics::CollisionShape::Polygon &&
               isConvexPolygon(shape.vertices)) {
        collider = system->addPolygon(tag, shape.vertices, center, bodyType);
    }

    if (!collider) return false;
    system->updateCollider(tag, center, 0.f);
    collider->isTrigger = collision.isTrigger;
    collider->enabled = collision.enabled;
    collider->density = collision.density;
    collider->friction = collision.friction;
    collider->restitution = collision.restitution;
    collider->userData = nullptr;
    return true;
}

bool MapLoader::registerInWorldPhysics(const std::string& tag, const CollisionData& collision) {
    auto* world = m_registeredBackend == Physics::PhysicsBackend::WorldPhysics && m_registeredWorldPhysics
                      ? m_registeredWorldPhysics
                      : m_worldPhysics;
    if (!world || !collision.enabled) return false;

    const CollisionData worldCollision = toWorldCollision(collision);
    Physics::CollisionShapeData geometry;
    if (!toPhysicsShapeData(worldCollision, geometry)) return false;
    if (world->exists(tag)) world->destroyBody(tag);

    Physics::BodyConfig body;
    body.type = Physics::Box2DBodyType::Static;
    body.position = geometry.offset;
    body.angle = 0.f;
    body.isEnabled = collision.enabled;

    Physics::ShapeConfig shape;
    shape.density = collision.density;
    shape.friction = collision.friction;
    shape.restitution = collision.restitution;
    shape.isSensor = collision.isTrigger;

    if (geometry.type == Physics::CollisionShape::Box) {
        shape.type = Physics::Box2DShapeType::Box;
        shape.size = geometry.size;
    } else if (geometry.type == Physics::CollisionShape::Circle) {
        shape.type = Physics::Box2DShapeType::Circle;
        shape.radius = geometry.radius;
    } else if (geometry.type == Physics::CollisionShape::Polygon) {
        shape.vertices = geometry.vertices;
    } else {
        return false;
    }

    world->createBody(tag, body);
    if (geometry.type == Physics::CollisionShape::Box) {
        world->addBox(tag, shape);
    } else if (geometry.type == Physics::CollisionShape::Circle) {
        world->addCircle(tag, shape);
    } else {
        auto& vertices = shape.vertices;
        if (vertices.size() <= 8 && isConvexPolygon(vertices)) {
            shape.type = Physics::Box2DShapeType::Polygon;
            world->addPolygon(tag, shape);
        } else {
            shape.type = Physics::Box2DShapeType::Edge;
            for (size_t i = 0; i < vertices.size(); ++i) {
                shape.start = vertices[i];
                shape.end = vertices[(i + 1) % vertices.size()];
                world->addEdge(tag, shape);
            }
        }
    }
    return world->getShapeCount(tag) > 0;
}

void MapLoader::setColliderTagPrefix(const std::string& prefix) {
    if (prefix == m_tagPrefix) return;
    const bool registered = !m_collisionTags.empty();
    removeCollisionsFromSystem();          // avec les anciens noms
    m_tagPrefix = prefix;
    if (registered) applyCollisionsToSystem();
}

void MapLoader::generateCollisions() {
    clearCollisions();
    generateCollisionsFromTiles();
    generateCollisionsFromObjects();
}

void MapLoader::clearCollisions() {
    removeCollisionsFromSystem();
    m_collisions.clear();
}

void MapLoader::removeCollisionsFromSystem() {
    if (m_registeredBackend == Physics::PhysicsBackend::CollisionSystem && m_registeredCollisionSystem) {
        for (const auto& tag : m_collisionTags) {
            m_registeredCollisionSystem->removeCollider(tag);
        }
    }

    if (m_registeredBackend == Physics::PhysicsBackend::WorldPhysics && m_registeredWorldPhysics) {
        for (const auto& tag : m_collisionTags) {
            if (m_registeredWorldPhysics->exists(tag)) {
                m_registeredWorldPhysics->destroyBody(tag);
            }
        }
    }

    m_collisionTags.clear();
    m_registeredBackend = Physics::PhysicsBackend::Legacy;
    m_registeredCollisionSystem = nullptr;
    m_registeredWorldPhysics = nullptr;
}

// =========================================================
// APPLIQUER COLLISIONS AU SYSTÈME
// =========================================================
void MapLoader::applyCollisionsToSystem() {
    const Physics::PhysicsBackend backend = configuredCollisionBackend();
    if (backend == Physics::PhysicsBackend::CollisionSystem && !m_collisionSystem) {
        std::cerr << "[MapLoader] CollisionSystem is not configured; existing registrations kept."
                  << std::endl;
        return;
    }
    if (backend == Physics::PhysicsBackend::WorldPhysics && !m_worldPhysics) {
        std::cerr << "[MapLoader] WorldPhysics is not configured; existing registrations kept."
                  << std::endl;
        return;
    }
    removeCollisionsFromSystem();
    if (backend == Physics::PhysicsBackend::Legacy) return;

    for (size_t i = 0; i < m_collisions.size(); ++i) {
        const auto& col = m_collisions[i];
        if (col.shape == CollisionShape::None) continue;

        std::string tag = colliderTagFor(col.tag, i);
        const bool registered = backend == Physics::PhysicsBackend::CollisionSystem
                                    ? registerInCollisionSystem(tag, col)
                                    : registerInWorldPhysics(tag, col);
        if (registered) {
            m_registeredBackend = backend;
            if (backend == Physics::PhysicsBackend::CollisionSystem) {
                if (!m_registeredCollisionSystem) m_registeredCollisionSystem = m_collisionSystem;
            } else if (!m_registeredWorldPhysics) {
                m_registeredWorldPhysics = m_worldPhysics;
            }
            m_collisionTags.push_back(tag);
        }
    }
}

// =========================================================
// METTRE À JOUR POSITIONS DES COLLISIONS
// =========================================================
void MapLoader::updateCollisionsPosition() {
    if (m_registeredBackend == Physics::PhysicsBackend::Legacy) return;

    for (size_t i = 0; i < m_collisions.size(); ++i) {
        const auto& col = m_collisions[i];

        // Le tag est recalculé depuis l'index, comme à la création. Avant, on utilisait
        // m_collisionTags[i] : cette liste ne contient que les collisions ENREGISTRÉES, donc dès
        // qu'une collision était ignorée, tous les suivantes étaient déplacées sur le mauvais collider.
        const std::string tag = colliderTagFor(col.tag, i);

        Physics::CollisionShapeData shape;
        const CollisionData worldCollision = toWorldCollision(col);
        if (!toPhysicsShapeData(worldCollision, shape)) continue;
        const sf::Vector2f center = shape.offset;

        if (m_registeredBackend == Physics::PhysicsBackend::WorldPhysics) {
            if (m_registeredWorldPhysics && m_registeredWorldPhysics->exists(tag)) {
                m_registeredWorldPhysics->setTransform(tag, center.x, center.y, 0.f);
            }
            continue;
        }

        Physics::Collider* collider = m_registeredCollisionSystem
                                          ? m_registeredCollisionSystem->getCollider(tag)
                                          : nullptr;
        if (!collider) continue;
        collider->shape.type = shape.type;
        if (shape.type == Physics::CollisionShape::Box) {
            collider->shape.size = shape.size;
        } else if (shape.type == Physics::CollisionShape::Circle) {
            collider->shape.radius = shape.radius;
        } else if (shape.type == Physics::CollisionShape::Polygon) {
            collider->shape.vertices = shape.vertices;
        }
        m_registeredCollisionSystem->updateCollider(tag, center, 0.f);
    }
}

// =========================================================
// CHARGEMENT
// =========================================================
bool MapLoader::load(const std::string& filePath) {
    removeCollisionsFromSystem();

    m_currentFile = filePath;
    m_tilesets.clear();
    m_tilesetLoaded.clear();
    m_layers.clear();
    m_layerBatches.clear();
    m_objects.clear();
    m_collisions.clear();
    m_layerVisible.clear();
    m_layerNames.clear();
    m_layerIndexMap.clear();

    if (!m_map.load(filePath)) {
        std::cerr << "[MapLoader] Impossible de charger: " << filePath << std::endl;
        return false;
    }

    buildLayers();

    if (m_config.autoGenerateCollisions || m_config.autoGenerateWorldPhysics) {
        generateCollisions();
    }

    std::cout << "[MapLoader] Map chargée: " << filePath << std::endl;
    std::cout << "  - Tilesets: " << m_tilesets.size() << std::endl;
    std::cout << "  - Layers: " << m_layers.size() << std::endl;
    std::cout << "  - Objects: " << m_objects.size() << std::endl;
    std::cout << "  - Collisions: " << m_collisions.size() << std::endl;
    dispatchObjects();

    return true;
}

bool MapLoader::loadFromManager(const std::string& name, win::ResourceManager& manager) {
    m_resourceManager = &manager;
    return load(name + ".tmx");
}

bool MapLoader::reload() {
    if (m_currentFile.empty()) return false;
    return load(m_currentFile);
}

bool MapLoader::saveRuntimeObjects(const std::vector<MapObject>& objects,
                                  const std::string& outputPath,
                                  std::string* error) const {
    const auto fail = [error](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    if (error) error->clear();
    if (m_currentFile.empty()) return fail("No TMX map is loaded");

    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path source = fs::absolute(fs::path(m_currentFile), ec).lexically_normal();
    if (ec) return fail("Unable to resolve source TMX path: " + ec.message());
    const fs::path destination = fs::absolute(
        fs::path(outputPath.empty() ? m_currentFile : outputPath), ec).lexically_normal();
    if (ec) return fail("Unable to resolve destination TMX path: " + ec.message());
    if (source.parent_path() != destination.parent_path()) {
        return fail("TMX save output must be in the source map directory to preserve relative assets");
    }
    if (!fs::is_directory(destination.parent_path(), ec) || ec) {
        return fail("TMX save destination directory does not exist");
    }

    pugi::xml_document document;
    const std::string sourceName = source.u8string();
    const pugi::xml_parse_result parsed = document.load_file(sourceName.c_str());
    if (!parsed) return fail("Unable to parse source TMX: " + std::string(parsed.description()));
    pugi::xml_node map = document.child("map");
    if (!map) return fail("Source XML does not contain a Tiled map root");

    constexpr const char* runtimeLayerName = TiledRuntimeObjects::LayerName;
    for (pugi::xml_node layer = map.child("objectgroup"); layer;) {
        pugi::xml_node next = layer.next_sibling("objectgroup");
        if (std::string(layer.attribute("name").as_string()) == runtimeLayerName) {
            map.remove_child(layer);
        }
        layer = next;
    }

    int maxLayerId = 0;
    int maxObjectId = 0;
    findTmxIds(map, maxLayerId, maxObjectId);
    if (maxLayerId == std::numeric_limits<int>::max() ||
        maxObjectId == std::numeric_limits<int>::max()) {
        return fail("TMX layer or object IDs are exhausted");
    }
    const int nextLayerId = std::max(maxLayerId + 1,
                                     map.attribute("nextlayerid").as_int(1));
    const int nextObjectId = std::max(maxObjectId + 1,
                                      map.attribute("nextobjectid").as_int(1));
    if (nextLayerId <= 0 || nextLayerId == std::numeric_limits<int>::max() ||
        objects.size() > static_cast<std::size_t>(
            std::numeric_limits<int>::max() - nextObjectId)) {
        return fail("TMX layer or object IDs are exhausted");
    }

    for (const MapObject& object : objects) {
        if (!std::isfinite(object.position.x) || !std::isfinite(object.position.y) ||
            !std::isfinite(object.size.x) || !std::isfinite(object.size.y) ||
            !std::isfinite(object.rotation) || object.size.x < 0.f || object.size.y < 0.f ||
            ((object.size.x == 0.f) != (object.size.y == 0.f)) ||
            object.collision.shape != CollisionShape::None) {
            return fail("Runtime TMX objects must be finite points or rectangles without separate collision geometry");
        }
    }

    pugi::xml_node layer = map.append_child("objectgroup");
    layer.append_attribute("id") = nextLayerId;
    layer.append_attribute("name") = runtimeLayerName;
    layer.append_attribute("visible") = 1;
    layer.append_attribute("opacity") = 1;
    layer.append_attribute("offsetx") = 0;
    layer.append_attribute("offsety") = 0;
    layer.append_attribute("draworder") = "topdown";

    int objectId = nextObjectId;
    for (const MapObject& object : objects) {
        pugi::xml_node node = layer.append_child("object");
        node.append_attribute("id") = objectId++;
        if (!object.name.empty()) node.append_attribute("name") = object.name.c_str();
        if (!object.type.empty()) node.append_attribute("type") = object.type.c_str();
        node.append_attribute("x") = tmxNumber(object.position.x).c_str();
        node.append_attribute("y") = tmxNumber(object.position.y).c_str();
        if (object.size.x > 0.f) {
            node.append_attribute("width") = tmxNumber(object.size.x).c_str();
            node.append_attribute("height") = tmxNumber(object.size.y).c_str();
        } else {
            node.append_child("point");
        }
        if (object.rotation != 0.f)
            node.append_attribute("rotation") = tmxNumber(object.rotation).c_str();
        if (!object.visible) node.append_attribute("visible") = 0;

        if (!object.properties.empty()) {
            pugi::xml_node properties = node.append_child("properties");
            std::vector<std::pair<std::string, std::string>> sortedProperties(
                object.properties.begin(), object.properties.end());
            std::sort(sortedProperties.begin(), sortedProperties.end());
            for (const auto& entry : sortedProperties) {
                pugi::xml_node property = properties.append_child("property");
                property.append_attribute("name") = entry.first.c_str();
                property.append_attribute("type") = "string";
                property.append_child(pugi::node_pcdata).set_value(entry.second.c_str());
            }
        }
    }
    pugi::xml_attribute nextLayerAttribute = map.attribute("nextlayerid");
    if (!nextLayerAttribute) nextLayerAttribute = map.append_attribute("nextlayerid");
    pugi::xml_attribute nextObjectAttribute = map.attribute("nextobjectid");
    if (!nextObjectAttribute) nextObjectAttribute = map.append_attribute("nextobjectid");
    nextLayerAttribute = nextLayerId + 1;
    nextObjectAttribute = nextObjectId + static_cast<int>(objects.size());

    fs::path temporary;
    do {
        temporary = destination;
        temporary += ".winengine-tmp-" +
                     std::to_string(g_tmxSaveTempCounter.fetch_add(1, std::memory_order_relaxed));
    } while (fs::exists(temporary, ec) && !ec);
    if (ec) return fail("Unable to check temporary TMX path: " + ec.message());

    const std::string temporaryName = temporary.u8string();
    if (!document.save_file(temporaryName.c_str(), "\t", pugi::format_default,
                            pugi::encoding_utf8)) {
        fs::remove(temporary, ec);
        return fail("Unable to write temporary TMX file");
    }
    std::string replaceError;
    if (!replaceTmxFile(temporary, destination, replaceError)) {
        fs::remove(temporary, ec);
        return fail(replaceError);
    }
    return true;
}

void MapLoader::setMap(const std::string& filePath) {
    load(filePath);
}

void MapLoader::unload() {
    removeCollisionsFromSystem();
    m_tilesets.clear();
    m_tilesetLoaded.clear();
    m_layers.clear();
    m_layerBatches.clear();
    m_objects.clear();
    m_collisions.clear();
    m_layerVisible.clear();
    m_layerNames.clear();
    m_layerIndexMap.clear();
    m_cachedTextures.clear();
    m_currentFile.clear();
}

// =========================================================
// TRANSFORMATIONS
// =========================================================
void MapLoader::setPosition(float x, float y) {
    m_position = {x, y};
    updateCollisionsPosition();
}
void MapLoader::setPosition(const sf::Vector2f& pos) {
    m_position = pos;
    updateCollisionsPosition();
}
void MapLoader::setScale(float x, float y) {
    m_scale = {x, y};
    if (!m_collisionTags.empty()) applyCollisionsToSystem();
    else updateCollisionsPosition();
}
void MapLoader::setScale(const sf::Vector2f& scale) {
    m_scale = scale;
    if (!m_collisionTags.empty()) applyCollisionsToSystem();
    else updateCollisionsPosition();
}
void MapLoader::setRotation(float angle) {
    if (angle == m_rotation) return;
    m_rotation = angle;
    if (!m_collisionTags.empty()) applyCollisionsToSystem();
    else updateCollisionsPosition();
}

// =========================================================
// SHADER
// =========================================================
void MapLoader::setShader(sf::Shader* shader) { m_shader = shader; }
void MapLoader::clearShader() { m_shader = nullptr; }

// =========================================================
// INFORMATIONS
// =========================================================
sf::Vector2f MapLoader::getMapSize() const {
    const sf::FloatRect localBounds(
        {0.f, 0.f},
        {static_cast<float>(m_map.getTileCount().x * m_map.getTileSize().x),
         static_cast<float>(m_map.getTileCount().y * m_map.getTileSize().y)});
    auto corners = cornersOf(localBounds);
    for (auto& point : corners) point = toWorld(point);
    return boundsOf(corners).size;
}

sf::Vector2u MapLoader::getTileSize() const {
    return {m_map.getTileSize().x, m_map.getTileSize().y};
}

sf::Vector2u MapLoader::getTileCount() const {
    return {m_map.getTileCount().x, m_map.getTileCount().y};
}

int MapLoader::getLayerCount() const {
    return static_cast<int>(m_layers.size());
}

bool MapLoader::isLoaded() const {
    return !m_layers.empty();
}

sf::Vector2f MapLoader::worldToTile(const sf::Vector2f& worldPos) const {
    float tileW = static_cast<float>(m_map.getTileSize().x);
    float tileH = static_cast<float>(m_map.getTileSize().y);
    if (tileW <= 0.f || tileH <= 0.f || m_scale.x == 0.f || m_scale.y == 0.f) {
        return {0.f, 0.f};
    }

    const sf::Vector2f local = toLocal(worldPos);
    return {
        local.x / tileW,
        local.y / tileH
    };
}

sf::Vector2f MapLoader::tileToWorld(int tileX, int tileY) const {
    return toWorld({static_cast<float>(tileX) * m_map.getTileSize().x,
                    static_cast<float>(tileY) * m_map.getTileSize().y});
}

int MapLoader::getTileIdAt(int x, int y, int layer) const {
    int mapW = static_cast<int>(m_map.getTileCount().x);
    int mapH = static_cast<int>(m_map.getTileCount().y);
    if (x < 0 || y < 0 || x >= mapW || y >= mapH) return 0;
    if (layer < 0 || layer >= static_cast<int>(m_map.getLayers().size())) return 0;

    const auto& l = m_map.getLayers()[layer];
    if (l->getType() != tmx::Layer::Type::Tile) return 0;

    const auto& tileLayer = l->getLayerAs<tmx::TileLayer>();
    size_t index = static_cast<size_t>(y * mapW + x);
    if (index >= tileLayer.getTiles().size()) return 0;

    return static_cast<int>(tileLayer.getTiles()[index].ID);
}

// =========================================================
// GESTION DES COUCHES
// =========================================================
void MapLoader::setLayerVisible(int index, bool visible) {
    if (index >= 0 && index < static_cast<int>(m_layerVisible.size())) {
        m_layerVisible[index] = visible;
    }
}

void MapLoader::setLayerVisible(const std::string& name, bool visible) {
    int idx = getLayerIndex(name);
    if (idx >= 0) setLayerVisible(idx, visible);
}

bool MapLoader::isLayerVisible(int index) const {
    if (index >= 0 && index < static_cast<int>(m_layerVisible.size())) {
        return m_layerVisible[index];
    }
    return false;
}

int MapLoader::getLayerIndex(const std::string& name) const {
    auto it = m_layerIndexMap.find(name);
    return it != m_layerIndexMap.end() ? it->second : -1;
}

const std::vector<std::string>& MapLoader::getLayerNames() const {
    return m_layerNames;
}

// =========================================================
// OBJETS
// =========================================================
const std::vector<MapObject>& MapLoader::getObjects() const {
    return m_objects;
}

std::vector<MapObject> MapLoader::getObjectsByType(const std::string& type) const {
    std::vector<MapObject> result;
    for (const auto& obj : m_objects) {
        if (obj.type == type) result.push_back(obj);
    }
    return result;
}

std::vector<MapObject> MapLoader::getObjectsByName(const std::string& name) const {
    std::vector<MapObject> result;
    for (const auto& obj : m_objects) {
        if (obj.name == name) result.push_back(obj);
    }
    return result;
}

std::vector<MapObject> MapLoader::getObjectsByProperty(const std::string& key, const std::string& value) const {
    std::vector<MapObject> result;
    for (const auto& obj : m_objects) {
        auto it = obj.properties.find(key);
        if (it != obj.properties.end() && it->second == value) {
            result.push_back(obj);
        }
    }
    return result;
}

// =========================================================
// RENDU
// =========================================================
void MapLoader::render(sf::RenderWindow& window) {
    if (!isLoaded()) return;

    sf::RenderStates states;
    if (m_shader) states.shader = m_shader;
    states.transform = sf::Transform::Identity;
    states.transform.translate(m_position);
    states.transform.scale(m_scale);
    states.transform.rotate(sf::degrees(m_rotation));

    for (size_t i = 0; i < m_layerBatches.size(); i++) {
        if (i >= m_layerVisible.size() || !m_layerVisible[i]) continue;

        for (const auto& batch : m_layerBatches[i]) {
            if (batch.vertices.getVertexCount() == 0) continue;
            if (batch.tilesetIndex >= 0 &&
                batch.tilesetIndex < static_cast<int>(m_tilesets.size()) &&
                m_tilesetLoaded[batch.tilesetIndex]) {
                states.texture = &m_tilesets[batch.tilesetIndex];
            } else {
                states.texture = nullptr;
            }
            window.draw(batch.vertices, states);
        }
    }
}

void MapLoader::renderLayer(sf::RenderWindow& window, int index) {
    if (!isLoaded()) return;
    if (index < 0 || index >= static_cast<int>(m_layerBatches.size())) return;
    if (index >= static_cast<int>(m_layerVisible.size()) || !m_layerVisible[index]) return;

    sf::RenderStates states;
    if (m_shader) states.shader = m_shader;
    states.transform = sf::Transform::Identity;
    states.transform.translate(m_position);
    states.transform.scale(m_scale);
    states.transform.rotate(sf::degrees(m_rotation));

    for (const auto& batch : m_layerBatches[index]) {
        if (batch.vertices.getVertexCount() == 0) continue;
        if (batch.tilesetIndex >= 0 &&
            batch.tilesetIndex < static_cast<int>(m_tilesets.size()) &&
            m_tilesetLoaded[batch.tilesetIndex]) {
            states.texture = &m_tilesets[batch.tilesetIndex];
        } else {
            states.texture = nullptr;
        }
        window.draw(batch.vertices, states);
    }
}

void MapLoader::renderLayer(sf::RenderWindow& window, const std::string& name) {
    renderLayer(window, getLayerIndex(name));
}

void MapLoader::renderCollisions(sf::RenderWindow& window) {
    sf::RenderStates states;
    states.transform = sf::Transform::Identity;
    states.transform.translate(m_position);
    states.transform.scale(m_scale);
    states.transform.rotate(sf::degrees(m_rotation));

    for (const auto& collision : m_collisions) {
        if (collision.shape == CollisionShape::Box) {
            sf::RectangleShape rect(collision.bounds.size);
            rect.setPosition(collision.bounds.position);
            rect.setFillColor(sf::Color::Transparent);
            rect.setOutlineColor(m_config.debugColor);
            rect.setOutlineThickness(1.f);
            window.draw(rect, states);
        } else if (collision.shape == CollisionShape::Circle) {
            sf::CircleShape circle(collision.radius);
            circle.setOrigin({collision.radius, collision.radius});
            circle.setPosition(collision.center);
            circle.setFillColor(sf::Color::Transparent);
            circle.setOutlineColor(m_config.debugColor);
            circle.setOutlineThickness(1.f);
            window.draw(circle, states);
        } else if (collision.shape == CollisionShape::Polygon && collision.points.size() >= 2) {
            sf::VertexArray poly(sf::PrimitiveType::LineStrip, collision.points.size() + 1);
            for (size_t i = 0; i < collision.points.size(); ++i) {
                poly[i].position = collision.points[i];
                poly[i].color = m_config.debugColor;
            }
            poly[collision.points.size()].position = collision.points[0];
            poly[collision.points.size()].color = m_config.debugColor;
            window.draw(poly, states);
        }
    }
}

void MapLoader::renderDebug(sf::RenderWindow& window) {
    render(window);
    if (m_config.debugCollisions) {
        renderCollisions(window);
    }
}

} // namespace win