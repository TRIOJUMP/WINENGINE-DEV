#pragma once

#include <win/Gameplay/Fighting/Types.hpp>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace win::tools::qt {

class FightingCharacterDocumentModel {
public:
    FightingCharacterDocumentModel();

    void createEmpty();
    bool open(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(std::string* error = nullptr);
    bool saveAs(const std::filesystem::path& path, std::string* error = nullptr);
    bool setIdentity(const std::string& id, const std::string& name,
                     const std::string& displayName, const std::string& author,
                     const std::string& description, const std::string& spriteSheet);
    bool setStats(int health, float walkSpeed, float jumpSpeed, float gravity);
    std::string addMove();
    bool removeMove(const std::string& moveId);
    bool setMove(const std::string& moveId, const win::Fighting::MoveData& move);
    bool addCollider(const std::string& moveId, win::Fighting::HitboxType type);
    bool removeCollider(const std::string& moveId, win::Fighting::HitboxType type,
                        std::size_t index);
    bool setCollider(const std::string& moveId, win::Fighting::HitboxType type,
                     std::size_t index, const win::Fighting::FighterCollider& collider);
    bool replaceFromJson(const nlohmann::json& json, std::string* error = nullptr);

    const win::Fighting::CharacterData& character() const noexcept { return m_character; }
    const std::filesystem::path& path() const noexcept { return m_path; }
    bool isDirty() const noexcept { return m_dirty; }

private:
    win::Fighting::CharacterData m_character;
    std::filesystem::path m_path;
    bool m_dirty = false;
};

} // namespace win::tools::qt
