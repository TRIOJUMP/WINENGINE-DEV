#include "EntityDocumentModel.hpp"

#include <algorithm>

namespace win::tools::qt {

EntityDocumentModel::EntityDocumentModel() {
    createEmpty();
    m_dirty = false;
}

void EntityDocumentModel::createEmpty() {
    m_profile = {};
    m_profile.name = "Entity";
    m_path.clear();
    m_dirty = true;
}

bool EntityDocumentModel::open(const std::filesystem::path& path,
                               std::string* error) {
    EntityProfile loaded;
    if (!loaded.load(path, error)) {
        return false;
    }
    m_profile = std::move(loaded);
    m_path = path;
    m_dirty = false;
    return true;
}

bool EntityDocumentModel::save(std::string* error) {
    if (m_path.empty()) {
        if (error) {
            *error = "Save As is required for a new entity.";
        }
        return false;
    }
    return saveAs(m_path, error);
}

bool EntityDocumentModel::saveAs(const std::filesystem::path& path,
                                 std::string* error) {
    if (!m_profile.save(path, error)) {
        return false;
    }
    m_path = path;
    m_dirty = false;
    return true;
}

bool EntityDocumentModel::setName(const std::string& name) {
    if (name.empty()) {
        return false;
    }
    if (m_profile.name != name) {
        m_profile.name = name;
        m_dirty = true;
    }
    return true;
}

bool EntityDocumentModel::setAssetLinks(const std::string& animationProject,
                                        const std::string& defaultClip,
                                        const std::string& fightingCharacter) {
    if (m_profile.animationProject == animationProject &&
        m_profile.defaultClip == defaultClip &&
        m_profile.fightingCharacter == fightingCharacter) return true;
    m_profile.animationProject = animationProject;
    m_profile.defaultClip = defaultClip;
    m_profile.fightingCharacter = fightingCharacter;
    m_dirty = true;
    return true;
}

bool EntityDocumentModel::setMapValue(EntityMapKind kind, const std::string& key,
                                      const std::string& value) {
    if (key.empty()) return false;
    auto* values = kind == EntityMapKind::Sound ? &m_profile.sounds
        : kind == EntityMapKind::Effect ? &m_profile.effects
                                        : &m_profile.properties;
    const auto it = values->find(key);
    if (it != values->end() && it->second == value) return true;
    (*values)[key] = value;
    m_dirty = true;
    return true;
}

bool EntityDocumentModel::replaceMap(
    EntityMapKind kind, const std::map<std::string, std::string>& values) {
    if (std::any_of(values.begin(), values.end(),
                    [](const auto& entry) { return entry.first.empty(); })) {
        return false;
    }
    auto* target = kind == EntityMapKind::Sound ? &m_profile.sounds
        : kind == EntityMapKind::Effect ? &m_profile.effects
                                        : &m_profile.properties;
    if (*target == values) return true;
    *target = values;
    m_dirty = true;
    return true;
}

bool EntityDocumentModel::removeMapValue(EntityMapKind kind, const std::string& key) {
    auto* values = kind == EntityMapKind::Sound ? &m_profile.sounds
        : kind == EntityMapKind::Effect ? &m_profile.effects
                                        : &m_profile.properties;
    if (values->erase(key) == 0) return false;
    m_dirty = true;
    return true;
}

void EntityDocumentModel::applyArchetype(int index) {
    m_profile.applyArchetype(index);
    m_dirty = true;
}

std::size_t EntityDocumentModel::addCollider(EntityColliderShape shape) {
    EntityCollider collider;
    collider.shape = shape;
    collider.name = std::string(EntityCollider::shapeName(shape)) + "_" +
                    std::to_string(m_profile.colliders.size() + 1);
    if (shape == EntityColliderShape::Circle) {
        collider.semantic = "interactive_zone";
        collider.isTrigger = true;
        collider.radius = 16.f;
    } else if (shape == EntityColliderShape::Capsule) {
        collider.semantic = "hurtbox";
        collider.width = 16.f;
        collider.height = 32.f;
        collider.radius = 8.f;
    } else if (shape == EntityColliderShape::Polygon) {
        collider.semantic = "custom";
        collider.points = {{-16.f, -16.f}, {16.f, -16.f}, {0.f, 16.f}};
    } else if (shape == EntityColliderShape::Line) {
        collider.semantic = "custom";
        collider.points = {{-16.f, 0.f}, {16.f, 0.f}};
    }
    m_profile.colliders.push_back(std::move(collider));
    m_dirty = true;
    return m_profile.colliders.size() - 1;
}

bool EntityDocumentModel::removeCollider(std::size_t index) {
    if (index >= m_profile.colliders.size()) {
        return false;
    }
    m_profile.colliders.erase(m_profile.colliders.begin() +
                              static_cast<std::ptrdiff_t>(index));
    m_dirty = true;
    return true;
}

bool EntityDocumentModel::setCollider(std::size_t index,
                                      const EntityCollider& collider) {
    if (index >= m_profile.colliders.size() || !collider.validate()) {
        return false;
    }
    m_profile.colliders[index] = collider;
    m_dirty = true;
    return true;
}

} // namespace win::tools::qt
