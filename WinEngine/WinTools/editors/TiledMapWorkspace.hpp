#pragma once

#include <win/Gameplay/Dungeon.hpp>
#include <win/Graphics/MapLoader.hpp>

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

namespace win::tools {

class TiledMapViewport {
public:
    void configure(const sf::FloatRect& screenBounds, sf::Vector2f mapSize) noexcept {
        m_screenBounds = screenBounds;
        m_mapSize = mapSize;
        const float widthScale = mapSize.x > 0.f
            ? screenBounds.size.x / mapSize.x : 1.f;
        const float heightScale = mapSize.y > 0.f
            ? screenBounds.size.y / mapSize.y : 1.f;
        m_fitScale = std::max(0.001f, std::min(widthScale, heightScale));
    }

    // La vue est mémorisée par son centre en coordonnées MONDE (et non par un décalage en pixels) :
    // elle reste en place quand la fenêtre change de taille.
    sf::Vector2f screenToWorld(sf::Vector2f screen) const noexcept {
        const float scale = combinedScale();
        const sf::Vector2f middle = screenCenter();
        return {m_center.x + (screen.x - middle.x) / scale,
                m_center.y + (screen.y - middle.y) / scale};
    }

    sf::Vector2f worldToScreen(sf::Vector2f world) const noexcept {
        const float scale = combinedScale();
        const sf::Vector2f middle = screenCenter();
        return {middle.x + (world.x - m_center.x) * scale,
                middle.y + (world.y - m_center.y) * scale};
    }

    bool contains(sf::Vector2f screen) const noexcept {
        return screen.x >= m_screenBounds.position.x &&
               screen.y >= m_screenBounds.position.y &&
               screen.x < m_screenBounds.position.x + m_screenBounds.size.x &&
               screen.y < m_screenBounds.position.y + m_screenBounds.size.y;
    }

    void panBy(sf::Vector2f screenDelta) noexcept {
        if (std::isfinite(screenDelta.x) && std::isfinite(screenDelta.y)) {
            const float scale = combinedScale();
            m_center.x -= screenDelta.x / scale;
            m_center.y -= screenDelta.y / scale;
        }
    }

    void zoomAt(sf::Vector2f screen, float factor) noexcept {
        if (!contains(screen) || !std::isfinite(factor) || factor <= 0.f) {
            return;
        }
        const sf::Vector2f anchor = screenToWorld(screen);
        m_zoom = std::clamp(m_zoom * factor, 0.05f, 16.f);
        const float scale = combinedScale();
        const sf::Vector2f middle = screenCenter();
        m_center = {anchor.x - (screen.x - middle.x) / scale,
                    anchor.y - (screen.y - middle.y) / scale};
    }

    // Vue sur l'origine (0,0) au zoom initial.
    void reset() noexcept {
        m_center = {};
        m_zoom = 1.f;
    }

    // Carte entière, centrée.
    void fitToMap() noexcept {
        m_zoom = 1.f;
        m_center = {m_mapSize.x * 0.5f, m_mapSize.y * 0.5f};
    }

    void centerOn(sf::Vector2f world) noexcept { m_center = world; }

    sf::Vector2f getViewSize() const noexcept {
        const float scale = combinedScale();
        return {m_screenBounds.size.x / scale, m_screenBounds.size.y / scale};
    }

    sf::Vector2f getViewCenter() const noexcept { return m_center; }
    float getScale() const noexcept { return combinedScale(); }
    float getZoom() const noexcept { return m_zoom; }
    // Décalage écran de l'origine par rapport au milieu du viewport.
    sf::Vector2f getPan() const noexcept {
        const float scale = combinedScale();
        return {-m_center.x * scale, -m_center.y * scale};
    }

private:
    sf::FloatRect m_screenBounds{{0.f, 0.f}, {1.f, 1.f}};
    sf::Vector2f m_mapSize{1.f, 1.f};
    sf::Vector2f m_center{0.f, 0.f};
    float m_fitScale = 1.f;
    float m_zoom = 1.f;

    sf::Vector2f screenCenter() const noexcept {
        return {m_screenBounds.position.x + m_screenBounds.size.x * 0.5f,
                m_screenBounds.position.y + m_screenBounds.size.y * 0.5f};
    }

    float combinedScale() const noexcept {
        return std::max(0.001f, m_fitScale * m_zoom);
    }
};

class TiledMapWorkspace {
public:
    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool reload(std::string* error = nullptr);
    bool addEntity(const std::string& name, const std::string& entityType,
                   const sf::Vector2f& localPosition, std::string* error = nullptr);
    bool addEntityWithAsset(const std::string& name, const std::string& entityType,
                            const std::string& assetRef,
                            const sf::Vector2f& localPosition,
                            std::string* error = nullptr);
    bool removeEntity(std::size_t index);
    bool setEntityPosition(std::size_t index, const sf::Vector2f& localPosition);
    bool setEntityName(std::size_t index, const std::string& name);
    bool setEntityType(std::size_t index, const std::string& entityType);
    bool save(std::string* error = nullptr) const;

    bool isLoaded() const { return !m_path.empty() && m_map.isLoaded(); }
    const std::filesystem::path& getPath() const { return m_path; }
    MapLoader& getMap() { return m_map; }
    const MapLoader& getMap() const { return m_map; }
    const std::vector<MapObject>& getRuntimeEntities() const { return m_runtimeEntities; }

private:
    MapLoader m_map;
    std::filesystem::path m_path;
    std::vector<MapObject> m_runtimeEntities;
};

// Assemblage de salles Tiled avec win::Dungeon (sans fenêtre : testable).
class RoomAssembly {
private:
    std::vector<Dungeon::RoomTemplate> m_templates;
    Dungeon::Layout m_layout;
    Dungeon::RoomMaps m_rooms;

    void clearResult();
    bool hasPartner(std::size_t index) const;

public:
    struct Settings {
        unsigned seed = 1;
        int roomCount = 8;
        int startTemplate = 0;
        bool closeOpenDoors = true;
        bool allowRotation = false;   // en plus des réglages écrits dans les cartes
        bool checkDoorWidths = true;
        bool balanceTemplates = true;   // répartit les salles entre les modèles
    };

    bool addTemplate(const std::filesystem::path& path, std::string* error = nullptr);
    void removeTemplate(std::size_t index);
    void clearTemplates();
    bool generate(std::string* error = nullptr);

    // Édition manuelle des salles (placer, déplacer, tourner, supprimer, recalculer portes).
    int addManualRoom(std::size_t templateIndex, sf::Vector2f position, std::string* error = nullptr);
    int duplicateRoom(std::size_t roomIndex, std::string* error = nullptr);
    int moveRoomLayer(std::size_t roomIndex, int delta);
    int placeAllTemplatesSideBySide(float gap = 32.f, std::string* error = nullptr);
    void removeRoom(std::size_t roomIndex);
    void clearRooms();
    void moveRoom(std::size_t roomIndex, sf::Vector2f newPosition);
    bool rotateRoom(std::size_t roomIndex, int deltaDegrees, std::string* error = nullptr);
    void recomputeLinks(float tolerance = 4.f);
    bool rebuildRooms(std::string* error = nullptr);
    int roomAt(sf::Vector2f worldPos) const noexcept;
    bool snapRoomToNearestDoor(std::size_t roomIndex, float maxDistance = 48.f);

    // Sauvegarde / chargement d'un assemblage manuel (.wtlayout.json).
    bool saveLayout(const std::filesystem::path& path, std::string* error = nullptr) const;
    bool loadLayout(const std::filesystem::path& path, std::string* error = nullptr);

    // Instantané pour Undo / Redo.
    struct Snapshot {
        std::vector<Dungeon::PlacedRoom> rooms;
        Settings settings;
    };
    Snapshot captureSnapshot() const { return {m_layout.rooms, settings}; }
    void applySnapshot(const Snapshot& snap);

    const std::vector<Dungeon::RoomTemplate>& templates() const noexcept { return m_templates; }
    const Dungeon::Layout& layout() const noexcept { return m_layout; }
    Dungeon::Layout& mutableLayout() noexcept { return m_layout; }
    Dungeon::RoomMaps& rooms() noexcept { return m_rooms; }
    bool hasResult() const noexcept { return m_rooms.size() > 0; }
    // Nombre de salles placées par modèle, dans l'ordre de templates().
    std::vector<int> usage() const;
    // Une ligne par modèle absent du résultat, avec la raison.
    std::vector<std::string> unusedReasons() const;
    // Emprise de toutes les salles placées (vide sans résultat).
    sf::FloatRect bounds() const noexcept;

    Settings settings;
};

} // namespace win::tools
