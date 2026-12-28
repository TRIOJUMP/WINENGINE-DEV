// win/Editor/LevelEditor.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include <win/Graphics/MapLoader.hpp>
#include <win/Entity/EntityManager.hpp>
#include <win/Effects/LightSystem.hpp>
#include <win/Effects/ParticleSystem.hpp>
#include <win/Core/TimerManager.hpp>
#include <win/Input/InputManager.hpp>
#include <imgui.h>
#include <imgui-SFML.h>
#include <string>
#include <vector>
#include <deque>
#include <functional>
#include <memory>

namespace win {
namespace Editor {

class LevelEditor {
private:
    // POINTEURS VERS LES SYSTÈMES EXISTANTS DE WINGINE
    sf::RenderWindow* m_window = nullptr;
    MapLoader* m_mapLoader = nullptr;
    EntityManager* m_entityManager = nullptr;
    Effects::LightSystem* m_lightSystem = nullptr;
    Effects::ParticleSystem* m_particleSystem = nullptr;
    TimerManager* m_timerManager = nullptr;
    InputManager* m_inputManager = nullptr;

    // État
    bool m_visible = false;
    bool m_initialized = false;
    std::string m_currentMapPath;
    std::vector<MapObject> m_runtimeObjects;

    // Vue éditeur
    sf::View m_editorView;
    sf::Vector2f m_baseViewSize = {1920.f, 1080.f};
    float m_zoom = 1.f;
    float m_cameraSpeed = 500.f;

    // Modes
    enum class EditMode { Select, Tile, Entity, Light, Particle };
    EditMode m_mode = EditMode::Select;
    int m_selectedLayer = 0;
    int m_selectedTileId = 1;
    std::string m_selectedEntityType = "Player";

    // Options lumière & particules sélectionnées dans l'UI
    float m_lightRadius = 200.f;
    float m_lightIntensity = 1.f;
    sf::Color m_lightColor = sf::Color::White;
    int m_selectedPresetIndex = 0;

    // UI
    ImVec2 m_windowSize = {1000, 700};
    bool m_showGrid = true;
    bool m_showCollisions = true;
    bool m_showTilePalette = true;
    bool m_showEntityPalette = true;
    bool m_showConsole = true;
    float m_gridSize = 32.f;

    // Console
    std::deque<std::string> m_consoleMessages;

    // Position souris
    sf::Vector2f m_lastMouseWorld;

    // Compteurs
    int m_entityCounter = 0;
    int m_lightCounter = 0;
    int m_particleCounter = 0;

    // Callbacks
    std::function<void()> m_onMapChanged;

    // UI Methods
    void renderMenuBar();
    void renderToolbar();
    void renderLayerPanel();
    void renderTilePalette();
    void renderEntityPalette();
    void renderLightPanel();
    void renderParticlePanel();
    void renderConsole();
    void renderStatusBar();

    void addConsoleMessage(const std::string& msg);
    sf::Vector2i worldToTile(const sf::Vector2f& worldPos) const;
    void placeAtWorldPos(const sf::Vector2f& worldPos);

public:
    LevelEditor();
    ~LevelEditor();

    void init(sf::RenderWindow& window, MapLoader& mapLoader,
              EntityManager& entityManager, Effects::LightSystem& lightSystem,
              Effects::ParticleSystem* particleSystem = nullptr,
              TimerManager* timerManager = nullptr,
              InputManager* inputManager = nullptr);

    void setVisible(bool visible) { m_visible = visible; }
    bool isVisible() const { return m_visible; }
    void toggle() { m_visible = !m_visible; }

    void setCurrentMap(const std::string& path) { m_currentMapPath = path; }
    bool saveMap();

    void update(float dt);
    void handleEvent(const sf::Event& event);
    void render();
    void renderDebug();

    void setOnMapChanged(std::function<void()> callback) { m_onMapChanged = callback; }

    // Getters pour le rendu debug
    bool isGridVisible() const { return m_showGrid; }
    bool areCollisionsVisible() const { return m_showCollisions; }
    float getZoom() const { return m_zoom; }
    const sf::View& getEditorView() const { return m_editorView; }
};

} // namespace Editor
} // namespace win