#pragma once

#include <win/Effects/ParticleSystem.hpp>

#include <SFML/Window/Event.hpp>

#include <array>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace win::tools {

using ParticleFilePickCallback = std::function<std::optional<std::filesystem::path>(
    bool save, const std::filesystem::path& initialPath, std::string* error)>;

class ParticleConnectorWorkspace {
public:
    ParticleConnectorWorkspace();

    void setFilePicker(ParticleFilePickCallback picker) { m_filePicker = std::move(picker); }
    void setTopInset(float inset) noexcept { m_topInset = inset; }
    void update(float dt);
    void renderPreview(sf::RenderWindow& window);
    void renderUi();
    void handleEvent(const sf::Event& event);
    void resetView() noexcept { m_viewCenter = {}; m_viewZoom = 1.f; }

    void triggerEffect(const std::string& name, const sf::Vector2f& pos);
    bool loadConfigFile(const std::filesystem::path& path, std::string* error = nullptr);
    bool saveCurrentConfig(const std::filesystem::path& path, std::string* error = nullptr);

    std::vector<std::string> getEmitterIds() const;
    win::Effects::ParticleSystem& getSystem() { return m_particles; }
    const std::string& getStatus() const { return m_status; }

private:
    win::Effects::ParticleSystem m_particles;
    ParticleFilePickCallback m_filePicker;
    std::vector<std::string> m_emitters;
    int m_selectedEmitter = -1;
    int m_selectedPreset = 0;
    std::array<char, 128> m_newEmitterName{"effect_1"};
    sf::Vector2f m_wind{0.f, 0.f};
    bool m_paused = false;
    bool m_showGrid = true;
    float m_topInset = -1.f;
    int m_quality = 2; // High
    std::filesystem::path m_lastPath;
    std::string m_status;
    sf::Vector2f m_viewCenter{0.f, 0.f};
    float m_viewZoom = 1.f;
    sf::FloatRect m_canvas{{0.f, 0.f}, {1.f, 1.f}};
    bool m_panning = false;
    bool m_spaceHeld = false;
    sf::Vector2i m_lastMouse{};

    void ensureDefaultEmitter();
    void addPresetEmitter(int presetIndex);
    void addEmptyEmitter();
    void refreshEmitterList();
    sf::FloatRect previewBounds(const sf::RenderWindow& window) const;
};

} // namespace win::tools
