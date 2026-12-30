#pragma once

#include "../editors/EntityWorkspace.hpp"

namespace win::tools::qt {

enum class EntityMapKind { Sound, Effect, Property };

class EntityDocumentModel {
public:
    EntityDocumentModel();

    void createEmpty();
    bool open(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(std::string* error = nullptr);
    bool saveAs(const std::filesystem::path& path, std::string* error = nullptr);

    bool setName(const std::string& name);
    bool setAssetLinks(const std::string& animationProject,
                       const std::string& defaultClip,
                       const std::string& fightingCharacter);
    bool setMapValue(EntityMapKind kind, const std::string& key,
                     const std::string& value);
    bool replaceMap(EntityMapKind kind,
                    const std::map<std::string, std::string>& values);
    bool removeMapValue(EntityMapKind kind, const std::string& key);
    void applyArchetype(int index);
    std::size_t addCollider(EntityColliderShape shape);
    bool removeCollider(std::size_t index);
    bool setCollider(std::size_t index, const EntityCollider& collider);

    const EntityProfile& profile() const noexcept { return m_profile; }
    const std::filesystem::path& path() const noexcept { return m_path; }
    bool isDirty() const noexcept { return m_dirty; }

private:
    EntityProfile m_profile;
    std::filesystem::path m_path;
    bool m_dirty = false;
};

} // namespace win::tools::qt
