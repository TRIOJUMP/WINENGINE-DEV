#include "TiledMapWorkspace.hpp"

#include <cmath>
#include <tuple>

#include <cmath>

namespace win::tools {

bool TiledMapWorkspace::load(const std::filesystem::path& path, std::string* error) {
    if (error) error->clear();
    if (path.empty()) {
        if (error) *error = "A TMX map path is required";
        return false;
    }

    m_map.unload();
    m_path.clear();
    m_runtimeEntities.clear();
    MapLoaderConfig config;
    config.autoGenerateCollisions = false;
    config.autoGenerateWorldPhysics = false;
    m_map.setConfig(config);
    if (!m_map.load(path.u8string())) {
        if (error) *error = "Unable to load the selected TMX map";
        m_map.unload();
        return false;
    }

    m_path = path;
    for (const MapObject& object : m_map.getObjects()) {
        if (isRuntimeEntityMapObject(object)) {
            m_runtimeEntities.push_back(object);
        }
    }
    return true;
}

bool TiledMapWorkspace::reload(std::string* error) {
    if (!isLoaded()) {
        if (error) *error = "No TMX map loaded to reload";
        return false;
    }
    const auto path = m_path;
    return load(path, error);
}

bool TiledMapWorkspace::addEntity(const std::string& name, const std::string& entityType,
                                 const sf::Vector2f& localPosition, std::string* error) {
    return addEntityWithAsset(name, entityType, {}, localPosition, error);
}

bool TiledMapWorkspace::addEntityWithAsset(
    const std::string& name,
    const std::string& entityType,
    const std::string& assetRef,
    const sf::Vector2f& localPosition,
    std::string* error) {
    if (error) error->clear();
    if (!isLoaded()) {
        if (error) *error = "Load a TMX map before adding runtime entities";
        return false;
    }
    if (name.empty() || entityType.empty()) {
        if (error) *error = "Runtime entity name and type are required";
        return false;
    }
    if (!std::isfinite(localPosition.x) || !std::isfinite(localPosition.y)) {
        if (error) *error = "Runtime entity coordinates must be finite";
        return false;
    }

    auto object = makeRuntimeEntityMapObject(name, entityType, localPosition);
    if (!assetRef.empty()) {
        object.properties["entityAsset"] = assetRef;
    }
    m_runtimeEntities.push_back(std::move(object));
    return true;
}

bool TiledMapWorkspace::removeEntity(std::size_t index) {
    if (index >= m_runtimeEntities.size()) {
        return false;
    }
    m_runtimeEntities.erase(m_runtimeEntities.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

bool TiledMapWorkspace::save(std::string* error) const {
    if (error) error->clear();
    if (!isLoaded()) {
        if (error) *error = "Load a TMX map before saving";
        return false;
    }
    return m_map.saveRuntimeObjects(m_runtimeEntities, m_path.u8string(), error);
}

bool RoomAssembly::addTemplate(const std::filesystem::path& path, std::string* error) {
    if (error) error->clear();
    Dungeon::RoomTemplate room;
    room.mapPath = path.u8string();
    room.id = path.stem().u8string();
    if (!Dungeon::readTemplate(room, error)) return false;
    for (const auto& existing : m_templates) {
        if (existing.mapPath == room.mapPath) {
            if (error) *error = "Ce modèle est déjà dans la liste.";
            return false;
        }
    }
    const std::string base = room.id;
    for (int suffix = 2; std::any_of(m_templates.begin(), m_templates.end(),
             [&](const auto& other) { return other.id == room.id; }); ++suffix) {
        room.id = base + " (" + std::to_string(suffix) + ")";
    }
    m_templates.push_back(std::move(room));
    return true;
}

void RoomAssembly::removeTemplate(std::size_t index) {
    if (index >= m_templates.size()) return;
    clearResult();
    m_templates.erase(m_templates.begin() + static_cast<std::ptrdiff_t>(index));
    settings.startTemplate = 0;
}

void RoomAssembly::clearTemplates() {
    clearResult();
    m_templates.clear();
    settings.startTemplate = 0;
}

void RoomAssembly::clearResult() {
    m_rooms.clear();
    m_layout = {};
}

bool RoomAssembly::generate(std::string* error) {
    if (error) error->clear();
    clearResult();
    if (m_templates.empty()) {
        if (error) *error = "Ajoutez au moins un modèle .tmx avec des portes (propriété dir).";
        return false;
    }
    // Relit les cartes : les modifications faites dans Tiled sont prises en compte.
    std::vector<Dungeon::RoomTemplate> fresh;
    for (const auto& old : m_templates) {
        Dungeon::RoomTemplate room;
        room.mapPath = old.mapPath;
        room.id = old.id;
        if (!Dungeon::readTemplate(room, error)) return false;
        fresh.push_back(std::move(room));
    }
    m_templates = std::move(fresh);

    auto used = m_templates;
    if (settings.allowRotation) {
        for (auto& room : used) {
            // Une carte qui précise ses rotations garde son réglage.
            if (!room.properties.count("rotations") && !room.properties.count("rotate")) {
                room.rotations = {0, 90, 180, 270};
            }
        }
    }
    Dungeon::LayoutParams params;
    params.seed = settings.seed;
    params.roomCount = std::clamp(settings.roomCount, 1, 200);
    params.checkDoorWidths = settings.checkDoorWidths;
    const int start = std::clamp(settings.startTemplate, 0, static_cast<int>(used.size()) - 1);
    params.startId = used[static_cast<std::size_t>(start)].id;

    m_layout = Dungeon::generateLayout(used, params);
    if (settings.balanceTemplates && m_layout.error.empty() && used.size() > 1) {
        // Le moteur favorise les modèles qui offrent le plus de portes compatibles. On limite
        // chacun à sa part (maxCount) et on garde l'essai qui place le plus de salles, puis le
        // plus de modèles différents, puis le plus équilibré.
        const int count = static_cast<int>(used.size());
        const int share = (params.roomCount + count - 1) / count;
        const int tries = params.roomCount > 50 ? 4 : 24;
        const auto score = [count](const Dungeon::Layout& layout) {
            std::vector<int> placed(static_cast<std::size_t>(count), 0);
            for (const auto& room : layout.rooms) ++placed[static_cast<std::size_t>(room.templateIndex)];
            const int distinct = count - static_cast<int>(std::count(placed.begin(), placed.end(), 0));
            return std::tuple{static_cast<int>(layout.rooms.size()), distinct,
                              -*std::max_element(placed.begin(), placed.end())};
        };
        auto best = score(m_layout);
        for (const int cap : {share, share + 1}) {
            auto limited = used;
            for (auto& room : limited) {
                if (room.maxCount <= 0) room.maxCount = cap;   // un réglage de la carte reste prioritaire
            }
            for (int attempt = 0; attempt < tries; ++attempt) {
                auto trial = params;
                trial.seed = settings.seed + static_cast<unsigned>(attempt) * 1009u;
                auto layout = Dungeon::generateLayout(limited, trial);
                if (!layout.error.empty() || layout.rooms.empty()) continue;
                if (const auto value = score(layout); value > best) {
                    best = value;
                    m_layout = std::move(layout);
                }
            }
        }
    }
    if (!m_layout.error.empty() || m_layout.rooms.empty()) {
        if (error) *error = m_layout.error.empty() ? "Aucune salle placée." : m_layout.error;
        return false;
    }
    if (!m_rooms.build(m_layout, used, settings.closeOpenDoors)) {
        clearResult();
        if (error) *error = "Impossible de charger une des cartes.";
        return false;
    }
    return true;
}

std::vector<int> RoomAssembly::usage() const {
    std::vector<int> placed(m_templates.size(), 0);
    for (const auto& room : m_layout.rooms) {
        const auto index = static_cast<std::size_t>(room.templateIndex);
        if (index < placed.size()) ++placed[index];
    }
    return placed;
}

bool RoomAssembly::hasPartner(std::size_t index) const {
    const auto doorsOf = [this](const Dungeon::RoomTemplate& room) {
        std::vector<Dungeon::Connector> doors;
        std::vector<int> rotations = room.rotations;
        if (settings.allowRotation && !room.properties.count("rotations") &&
            !room.properties.count("rotate")) rotations = {0, 90, 180, 270};
        if (rotations.empty()) rotations = {0};
        for (const int rotation : rotations) {
            for (std::size_t door = 0; door < room.connectors.size(); ++door) {
                doors.push_back(Dungeon::placedConnector(room, door, rotation, room.scale));
            }
        }
        return doors;
    };
    const auto mine = doorsOf(m_templates[index]);
    for (std::size_t other = 0; other < m_templates.size(); ++other) {
        if (other == index) continue;
        for (const auto& a : mine) {
            for (const auto& b : doorsOf(m_templates[other])) {
                const bool facing = (static_cast<int>(a.dir) + 2) % 4 == static_cast<int>(b.dir);
                const bool sameWidth = !settings.checkDoorWidths || a.width() <= 0.f ||
                    b.width() <= 0.f || std::abs(a.width() - b.width()) <= 1.f;
                if (facing && sameWidth) return true;
            }
        }
    }
    return false;
}

std::vector<std::string> RoomAssembly::unusedReasons() const {
    std::vector<std::string> lines;
    if (!hasResult()) return lines;
    const auto placed = usage();
    for (std::size_t i = 0; i < m_templates.size() && i < placed.size(); ++i) {
        if (placed[i] > 0) continue;
        lines.push_back(m_templates[i].id + (hasPartner(i)
            ? " : pas placé (augmentez le nombre de salles ou changez la seed ; vérifiez aussi ses tags)."
            : " : aucune porte compatible avec les autres (direction opposée et même largeur)."));
    }
    return lines;
}

sf::FloatRect RoomAssembly::bounds() const noexcept {
    if (m_layout.rooms.empty()) return {};
    sf::Vector2f low = m_layout.rooms.front().position;
    sf::Vector2f high = low + m_layout.rooms.front().size;
    for (const auto& room : m_layout.rooms) {
        low = {std::min(low.x, room.position.x), std::min(low.y, room.position.y)};
        high = {std::max(high.x, room.position.x + room.size.x),
                std::max(high.y, room.position.y + room.size.y)};
    }
    return {low, high - low};
}

} // namespace win::tools
