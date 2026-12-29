#pragma once

#include "AudioConnector.hpp"
#include "ParticleConnector.hpp"

#include <win/Animation/AnimFormat.hpp>
#include <win/Tools/WinToolsAssets.hpp>

#include <SFML/Graphics.hpp>
#include <nlohmann/json.hpp>
#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace win::tools {

struct EntityProfile {
    static constexpr int CurrentVersion = 1;

    std::string name = "Entity";
    std::string animationProject;
    std::string defaultClip;
    std::string fightingCharacter;
    std::map<std::string, std::string> sounds;
    std::map<std::string, std::string> effects;
    std::map<std::string, std::string> properties;

    bool validate(std::string* error = nullptr) const;
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j, std::string* error = nullptr);
    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(const std::filesystem::path& path, std::string* error = nullptr) const;
};

using EntityFilePickCallback = std::function<std::optional<std::filesystem::path>(
    bool save, const char* kind, const std::filesystem::path& initialPath, std::string* error)>;

class EntityWorkspace {
public:
    EntityWorkspace();

    void bindConnectors(AudioConnectorWorkspace* audio, ParticleConnectorWorkspace* particles);
    void setFilePicker(EntityFilePickCallback picker) { m_filePicker = std::move(picker); }
    void setTopInset(float inset) noexcept { m_topInset = inset; }
    void setOnOpenCharacter(std::function<void(const std::filesystem::path&)> cb) {
        m_onOpenCharacter = std::move(cb);
    }

    void newEntity();
    bool loadFile(const std::filesystem::path& path, std::string* error = nullptr);
    bool saveFile(std::string* error = nullptr);
    bool saveFileAs(const std::filesystem::path& path, std::string* error = nullptr);

    void update(float dt);
    void renderPreview(sf::RenderWindow& window);
    void renderUi();

    const EntityProfile& getProfile() const { return m_profile; }
    const std::filesystem::path& getPath() const { return m_path; }
    bool isDirty() const { return m_dirty; }
    const std::string& getStatus() const { return m_status; }

private:
    EntityProfile m_profile;
    std::filesystem::path m_path;
    AudioConnectorWorkspace* m_audio = nullptr;
    ParticleConnectorWorkspace* m_particles = nullptr;
    EntityFilePickCallback m_filePicker;
    std::function<void(const std::filesystem::path&)> m_onOpenCharacter;

    win::AnimClip m_previewClip;
    sf::Texture m_previewTexture;
    bool m_hasPreviewClip = false;
    bool m_hasPreviewTexture = false;
    int m_previewFrame = 0;
    float m_previewTimer = 0.f;
    bool m_playing = true;

    std::array<char, 128> m_nameBuf{};
    std::array<char, 512> m_animProjBuf{};
    std::array<char, 128> m_defaultClipBuf{};
    std::array<char, 512> m_fighterBuf{};
    std::array<char, 64> m_newSoundSlot{"hit"};
    std::array<char, 64> m_newEffectSlot{"spawn"};
    std::array<char, 64> m_newPropKey{"tag"};
    std::array<char, 128> m_newPropVal{""};

    bool m_dirty = false;
    bool m_showGrid = true;
    float m_topInset = -1.f;
    std::string m_status;

    void syncBuffers();
    void refreshAnimationPreview();
    sf::FloatRect previewBounds(const sf::RenderWindow& window) const;
};

} // namespace win::tools
