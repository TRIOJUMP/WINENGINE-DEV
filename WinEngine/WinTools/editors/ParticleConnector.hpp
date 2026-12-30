#pragma once

#include "WinToolsHistory.hpp"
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

    // Historique (Undo / Redo)
    void undo();
    void redo();
    void jumpToUndo(std::size_t idx);
    void jumpToRedo(std::size_t idx);
    void clearHistory() { m_history.clear(); }
    WorkspaceHistoryView historyView() const { return m_history.makeView("Particules / VFX"); }

private:
    win::Effects::ParticleSystem m_particles;
    ParticleFilePickCallback m_filePicker;
    std::vector<std::string> m_emitters;
    int m_selectedEmitter = -1;
    int m_selectedPreset = 0;
    std::array<char, 128> m_newEmitterName{"effect_1"};
    sf::Vector2f m_wind{0.f, 0.f};
    bool m_paused = true;
    bool m_autoPlayOnAdd = false;
    bool m_showGrid = true;
    bool m_snapEnabled = true;
    float m_gridStep = 16.f;
    float m_topInset = -1.f;
    int m_quality = 2; // High
    std::filesystem::path m_lastPath;
    std::string m_status;
    sf::Vector2f m_viewCenter{0.f, 0.f};
    float m_viewZoom = 1.f;
    sf::FloatRect m_canvas{{0.f, 0.f}, {1.f, 1.f}};
    bool m_panning = false;
    bool m_draggingEmitter = false;
    sf::Vector2f m_emitterDragOffset{0.f, 0.f};
    bool m_spaceHeld = false;
    sf::Vector2i m_lastMouse{};

    struct EmitterRecord {
        std::string name;
        sf::Vector2f position{};
        bool active = false;
        win::Effects::ParticleConfig config;
    };
    struct Snapshot {
        std::vector<EmitterRecord> emitters;
        sf::Vector2f wind{};
        int selectedEmitter = -1;
    };
    LabeledHistory<Snapshot> m_history;
    Snapshot m_dragStartSnapshot;
    bool m_dragMoved = false;

    Snapshot captureSnapshot() const;
    void applySnapshot(const Snapshot& snap);
    void pushHistory(const char* label);

    sf::Vector2f screenToWorld(sf::Vector2i px) const noexcept;
    void ensureDefaultEmitter();
    void addPresetEmitter(int presetIndex);
    void addEmptyEmitter();
    void replaySelectedOrAll();
    void stopAllAndReset();
    void refreshEmitterList();
    sf::FloatRect previewBounds(const sf::RenderWindow& window) const;
};

} // namespace win::tools

