#include "TiledMapWorkspace.hpp"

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

bool TiledMapWorkspace::addEntity(const std::string& name, const std::string& entityType,
                                 const sf::Vector2f& localPosition, std::string* error) {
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

    m_runtimeEntities.push_back(
        makeRuntimeEntityMapObject(name, entityType, localPosition));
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

} // namespace win::tools
