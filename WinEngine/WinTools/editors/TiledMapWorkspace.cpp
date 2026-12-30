#include "TiledMapWorkspace.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <tuple>
#include <utility>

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

bool TiledMapWorkspace::setEntityPosition(std::size_t index, const sf::Vector2f& localPosition) {
    if (index >= m_runtimeEntities.size() ||
        !std::isfinite(localPosition.x) || !std::isfinite(localPosition.y)) {
        return false;
    }
    auto& entity = m_runtimeEntities[index];
    entity.position = localPosition;
    entity.bounds.position = localPosition;
    return true;
}

bool TiledMapWorkspace::setEntityName(std::size_t index, const std::string& name) {
    if (index >= m_runtimeEntities.size() || name.empty()) {
        return false;
    }
    m_runtimeEntities[index].name = name;
    return true;
}

bool TiledMapWorkspace::setEntityType(std::size_t index,
                                      const std::string& entityType) {
    if (index >= m_runtimeEntities.size() || entityType.empty()) {
        return false;
    }
    m_runtimeEntities[index].properties[TiledRuntimeObjects::EntityTypeProperty] =
        entityType;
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

int RoomAssembly::addManualRoom(std::size_t templateIndex, sf::Vector2f position, std::string* error) {
    if (error) error->clear();
    if (templateIndex >= m_templates.size()) {
        if (error) *error = "Modèle de salle invalide.";
        return -1;
    }
    const auto& tmpl = m_templates[templateIndex];
    Dungeon::PlacedRoom placed;
    placed.templateIndex = static_cast<int>(templateIndex);
    placed.position = position;
    placed.rotation = 0;
    placed.scale = tmpl.scale;
    placed.size = Dungeon::placedSize(tmpl, placed.rotation, placed.scale);
    placed.links.assign(tmpl.connectors.size(), -1);
    m_layout.rooms.push_back(std::move(placed));
    recomputeLinks();
    if (!rebuildRooms(error)) {
        m_layout.rooms.pop_back();
        return -1;
    }
    return static_cast<int>(m_layout.rooms.size()) - 1;
}

void RoomAssembly::removeRoom(std::size_t roomIndex) {
    if (roomIndex >= m_layout.rooms.size()) return;
    m_layout.rooms.erase(m_layout.rooms.begin() + static_cast<std::ptrdiff_t>(roomIndex));
    if (m_layout.rooms.empty()) {
        clearResult();
        return;
    }
    recomputeLinks();
    (void)rebuildRooms(nullptr);
}

void RoomAssembly::clearRooms() {
    clearResult();
}

void RoomAssembly::moveRoom(std::size_t roomIndex, sf::Vector2f newPosition) {
    if (roomIndex >= m_layout.rooms.size()) return;
    if (!std::isfinite(newPosition.x) || !std::isfinite(newPosition.y)) return;
    auto& room = m_layout.rooms[roomIndex];
    room.position = newPosition;
    if (roomIndex < m_rooms.size()) {
        // Respecte l'origine de rotation de win::Dungeon::RoomMaps::build()
        const int rot = ((room.rotation % 360) + 360) % 360;
        sf::Vector2f origin = room.position;
        if (rot == 90 || rot == 180) origin.x += room.size.x;
        if (rot == 180 || rot == 270) origin.y += room.size.y;
        m_rooms.map(roomIndex).setPosition(origin);
    }
}

bool RoomAssembly::rotateRoom(std::size_t roomIndex, int deltaDegrees, std::string* error) {
    if (roomIndex >= m_layout.rooms.size()) return false;
    auto& room = m_layout.rooms[roomIndex];
    const auto tIdx = static_cast<std::size_t>(room.templateIndex);
    if (tIdx >= m_templates.size()) return false;
    const sf::Vector2f oldCenter = room.position + room.size * 0.5f;
    room.rotation = ((room.rotation + deltaDegrees) % 360 + 360) % 360;
    room.size = Dungeon::placedSize(m_templates[tIdx], room.rotation, room.scale);
    room.position = oldCenter - room.size * 0.5f;
    recomputeLinks();
    return rebuildRooms(error);
}

void RoomAssembly::recomputeLinks(float tolerance) {
    const std::size_t n = m_layout.rooms.size();
    for (std::size_t i = 0; i < n; ++i) {
        const auto ti = static_cast<std::size_t>(m_layout.rooms[i].templateIndex);
        if (ti >= m_templates.size()) continue;
        m_layout.rooms[i].links.assign(m_templates[ti].connectors.size(), -1);
    }
    for (std::size_t i = 0; i < n; ++i) {
        const auto& ra = m_layout.rooms[i];
        const auto ta = static_cast<std::size_t>(ra.templateIndex);
        if (ta >= m_templates.size()) continue;
        for (std::size_t ca = 0; ca < m_templates[ta].connectors.size(); ++ca) {
            const auto da = Dungeon::placedConnector(m_templates[ta], ca, ra.rotation, ra.scale);
            const sf::Vector2f pa = ra.position + da.anchor;
            for (std::size_t j = i + 1; j < n; ++j) {
                const auto& rb = m_layout.rooms[j];
                const auto tb = static_cast<std::size_t>(rb.templateIndex);
                if (tb >= m_templates.size()) continue;
                for (std::size_t cb = 0; cb < m_templates[tb].connectors.size(); ++cb) {
                    const auto db = Dungeon::placedConnector(m_templates[tb], cb, rb.rotation, rb.scale);
                    const bool opposite = (static_cast<int>(da.dir) + 2) % 4 == static_cast<int>(db.dir);
                    if (!opposite) continue;
                    const sf::Vector2f pb = rb.position + db.anchor;
                    const float dist = std::hypot(pa.x - pb.x, pa.y - pb.y);
                    if (dist <= tolerance) {
                        m_layout.rooms[i].links[ca] = static_cast<int>(j);
                        m_layout.rooms[j].links[cb] = static_cast<int>(i);
                    }
                }
            }
        }
    }
}

bool RoomAssembly::rebuildRooms(std::string* error) {
    if (error) error->clear();
    if (m_layout.rooms.empty()) {
        m_rooms.clear();
        return true;
    }
    if (!m_rooms.build(m_layout, m_templates, settings.closeOpenDoors)) {
        if (error) *error = "Impossible de reconstruire les salles (vérifiez les fichiers .tmx).";
        return false;
    }
    return true;
}

int RoomAssembly::roomAt(sf::Vector2f worldPos) const noexcept {
    for (std::size_t i = m_layout.rooms.size(); i > 0; --i) {
        const auto& r = m_layout.rooms[i - 1];
        const sf::FloatRect rect(r.position, r.size);
        if (rect.contains(worldPos)) return static_cast<int>(i - 1);
    }
    return -1;
}

bool RoomAssembly::snapRoomToNearestDoor(std::size_t roomIndex, float maxDistance) {
    if (roomIndex >= m_layout.rooms.size()) return false;
    auto& room = m_layout.rooms[roomIndex];
    const auto ti = static_cast<std::size_t>(room.templateIndex);
    if (ti >= m_templates.size()) return false;

    float bestDist = maxDistance;
    sf::Vector2f bestShift{0.f, 0.f};
    bool found = false;

    for (std::size_t ca = 0; ca < m_templates[ti].connectors.size(); ++ca) {
        const auto da = Dungeon::placedConnector(m_templates[ti], ca, room.rotation, room.scale);
        const sf::Vector2f pa = room.position + da.anchor;
        for (std::size_t j = 0; j < m_layout.rooms.size(); ++j) {
            if (j == roomIndex) continue;
            const auto& other = m_layout.rooms[j];
            const auto tj = static_cast<std::size_t>(other.templateIndex);
            if (tj >= m_templates.size()) continue;
            for (std::size_t cb = 0; cb < m_templates[tj].connectors.size(); ++cb) {
                const auto db = Dungeon::placedConnector(m_templates[tj], cb, other.rotation, other.scale);
                if ((static_cast<int>(da.dir) + 2) % 4 != static_cast<int>(db.dir)) continue;
                const sf::Vector2f pb = other.position + db.anchor;
                const sf::Vector2f shift = pb - pa;
                const float dist = std::hypot(shift.x, shift.y);
                if (dist < bestDist) {
                    bestDist = dist;
                    bestShift = shift;
                    found = true;
                }
            }
        }
    }

    if (found) {
        moveRoom(roomIndex, room.position + bestShift);
        recomputeLinks();
    }
    return found;
}

int RoomAssembly::duplicateRoom(std::size_t roomIndex, std::string* error) {
    if (error) error->clear();
    if (roomIndex >= m_layout.rooms.size()) {
        if (error) *error = "Salle invalide.";
        return -1;
    }
    Dungeon::PlacedRoom copy = m_layout.rooms[roomIndex];
    copy.position.x += copy.size.x + 24.f;
    m_layout.rooms.push_back(std::move(copy));
    recomputeLinks();
    if (!rebuildRooms(error)) {
        m_layout.rooms.pop_back();
        return -1;
    }
    return static_cast<int>(m_layout.rooms.size()) - 1;
}

int RoomAssembly::moveRoomLayer(std::size_t roomIndex, int delta) {
    if (roomIndex >= m_layout.rooms.size() || delta == 0) return static_cast<int>(roomIndex);
    const int target = std::clamp(static_cast<int>(roomIndex) + delta,
                                  0, static_cast<int>(m_layout.rooms.size()) - 1);
    if (static_cast<std::size_t>(target) == roomIndex) return static_cast<int>(roomIndex);
    std::swap(m_layout.rooms[roomIndex], m_layout.rooms[static_cast<std::size_t>(target)]);
    recomputeLinks();
    (void)rebuildRooms(nullptr);
    return target;
}

int RoomAssembly::placeAllTemplatesSideBySide(float gap, std::string* error) {
    if (error) error->clear();
    if (m_templates.empty()) {
        if (error) *error = "Ajoutez d'abord des fichiers .tmx à la liste des modèles.";
        return 0;
    }
    float cursorX = 0.f;
    const float currentMaxX = m_layout.rooms.empty() ? 0.f : (bounds().position.x + bounds().size.x + gap);
    if (!m_layout.rooms.empty()) cursorX = currentMaxX;

    int added = 0;
    for (std::size_t i = 0; i < m_templates.size(); ++i) {
        const auto& tmpl = m_templates[i];
        Dungeon::PlacedRoom placed;
        placed.templateIndex = static_cast<int>(i);
        placed.position = {cursorX, 0.f};
        placed.rotation = 0;
        placed.scale = tmpl.scale;
        placed.size = Dungeon::placedSize(tmpl, 0, tmpl.scale);
        placed.links.assign(tmpl.connectors.size(), -1);
        cursorX += std::max(64.f, placed.size.x) + std::max(0.f, gap);
        m_layout.rooms.push_back(std::move(placed));
        ++added;
    }
    recomputeLinks();
    if (!rebuildRooms(error)) {
        return 0;
    }
    return added;
}

void RoomAssembly::applySnapshot(const Snapshot& snap) {
    settings = snap.settings;
    m_layout.rooms = snap.rooms;
    if (m_layout.rooms.empty()) {
        m_rooms.clear();
        return;
    }
    // Sécurise les index de modèles si la liste a changé
    m_layout.rooms.erase(
        std::remove_if(m_layout.rooms.begin(), m_layout.rooms.end(),
                       [this](const Dungeon::PlacedRoom& r) {
                           return r.templateIndex < 0 ||
                                  static_cast<std::size_t>(r.templateIndex) >= m_templates.size();
                       }),
        m_layout.rooms.end());
    recomputeLinks();
    (void)rebuildRooms(nullptr);
}

bool RoomAssembly::saveLayout(const std::filesystem::path& path, std::string* error) const {
    if (error) error->clear();
    nlohmann::json j;
    j["format"] = "wintools.tiledlayout";
    j["version"] = 1;
    j["settings"] = {
        {"seed", settings.seed},
        {"room_count", settings.roomCount},
        {"start_template", settings.startTemplate},
        {"close_open_doors", settings.closeOpenDoors},
        {"allow_rotation", settings.allowRotation},
        {"check_door_widths", settings.checkDoorWidths},
        {"balance_templates", settings.balanceTemplates}
    };
    nlohmann::json tmpls = nlohmann::json::array();
    for (const auto& t : m_templates) {
        std::string savedPath = t.mapPath;
        if (!path.empty()) {
            std::error_code ec;
            const auto rel = std::filesystem::relative(
                std::filesystem::u8path(t.mapPath), path.parent_path(), ec);
            if (!ec && !rel.empty()) savedPath = rel.u8string();
        }
        tmpls.push_back({{"id", t.id}, {"path", savedPath}});
    }
    j["templates"] = std::move(tmpls);

    nlohmann::json rooms = nlohmann::json::array();
    for (const auto& r : m_layout.rooms) {
        rooms.push_back({
            {"template_index", r.templateIndex},
            {"x", r.position.x},
            {"y", r.position.y},
            {"rotation", r.rotation},
            {"scale", r.scale}
        });
    }
    j["rooms"] = std::move(rooms);

    std::error_code ec;
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path);
    if (!out) {
        if (error) *error = "Impossible d'écrire l'assemblage : " + path.u8string();
        return false;
    }
    out << j.dump(2) << '\n';
    return static_cast<bool>(out);
}

bool RoomAssembly::loadLayout(const std::filesystem::path& path, std::string* error) {
    if (error) error->clear();
    std::ifstream in(path);
    if (!in) {
        if (error) *error = "Impossible d'ouvrir l'assemblage : " + path.u8string();
        return false;
    }
    try {
        nlohmann::json j;
        in >> j;
        if (j.value("format", std::string{}) != "wintools.tiledlayout") {
            if (error) *error = "Format d'assemblage invalide (.wtlayout.json attendu).";
            return false;
        }
        Settings loadedSettings = settings;
        std::vector<Dungeon::RoomTemplate> loadedTemplates;
        Dungeon::Layout loadedLayout;

        if (j.contains("settings") && j["settings"].is_object()) {
            const auto& s = j["settings"];
            loadedSettings.seed = s.value("seed", 1u);
            loadedSettings.roomCount = s.value("room_count", 8);
            loadedSettings.startTemplate = s.value("start_template", 0);
            loadedSettings.closeOpenDoors = s.value("close_open_doors", true);
            loadedSettings.allowRotation = s.value("allow_rotation", false);
            loadedSettings.checkDoorWidths = s.value("check_door_widths", true);
            loadedSettings.balanceTemplates = s.value("balance_templates", true);
        }
        if (j.contains("templates") && j["templates"].is_array()) {
            for (const auto& t : j["templates"]) {
                const std::string rawPath = t.value("path", std::string{});
                if (rawPath.empty()) continue;
                std::filesystem::path p = std::filesystem::u8path(rawPath);
                if (p.is_relative() && !path.parent_path().empty()) {
                    p = path.parent_path() / p;
                }
                Dungeon::RoomTemplate tmpl;
                tmpl.mapPath = p.u8string();
                tmpl.id = t.value("id", p.stem().u8string());
                if (tmpl.id.empty()) tmpl.id = p.stem().u8string();
                std::string tmplErr;
                if (!Dungeon::readTemplate(tmpl, &tmplErr)) {
                    if (error) *error = "Modèle introuvable : " + p.u8string();
                    return false;
                }
                const std::string base = tmpl.id;
                for (int suffix = 2; std::any_of(loadedTemplates.begin(), loadedTemplates.end(),
                         [&](const auto& other) { return other.id == tmpl.id; }); ++suffix) {
                    tmpl.id = base + " (" + std::to_string(suffix) + ")";
                }
                loadedTemplates.push_back(std::move(tmpl));
            }
        }
        if (j.contains("rooms") && j["rooms"].is_array()) {
            for (const auto& r : j["rooms"]) {
                const int ti = r.value("template_index", -1);
                if (ti < 0 || static_cast<std::size_t>(ti) >= loadedTemplates.size()) continue;
                const auto& tmpl = loadedTemplates[static_cast<std::size_t>(ti)];
                Dungeon::PlacedRoom placed;
                placed.templateIndex = ti;
                placed.position = {r.value("x", 0.f), r.value("y", 0.f)};
                placed.rotation = r.value("rotation", 0);
                placed.scale = r.value("scale", r.value("scale_x", tmpl.scale));
                placed.size = Dungeon::placedSize(tmpl, placed.rotation, placed.scale);
                placed.links.assign(tmpl.connectors.size(), -1);
                loadedLayout.rooms.push_back(std::move(placed));
            }
        }

        // Sauvegarde de repli car RoomMaps n'est ni copiable ni déplaçable
        const Settings prevSettings = settings;
        auto prevTemplates = std::move(m_templates);
        auto prevLayout = std::move(m_layout);

        settings = loadedSettings;
        m_templates = std::move(loadedTemplates);
        m_layout = std::move(loadedLayout);
        m_rooms.clear();

        recomputeLinks();
        if (!m_layout.rooms.empty() && !rebuildRooms(error)) {
            settings = prevSettings;
            m_templates = std::move(prevTemplates);
            m_layout = std::move(prevLayout);
            m_rooms.clear();
            if (!m_layout.rooms.empty()) {
                recomputeLinks();
                (void)rebuildRooms(nullptr);
            }
            return false;
        }
        return true;
    } catch (const std::exception& ex) {
        if (error) *error = std::string("Erreur lecture assemblage : ") + ex.what();
        return false;
    }
}

} // namespace win::tools

