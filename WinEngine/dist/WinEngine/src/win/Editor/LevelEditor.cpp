// win/Editor/LevelEditor.cpp
#include "win/Editor/LevelEditor.hpp"
#include <win/Utils/Logger.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace win {
namespace Editor {

namespace {
constexpr win::Effects::PresetType kPresetValues[] = {
    win::Effects::PresetType::Fire,
    win::Effects::PresetType::Smoke,
    win::Effects::PresetType::Explosion,
    win::Effects::PresetType::Spark,
    win::Effects::PresetType::Magic,
    win::Effects::PresetType::Blood,
    win::Effects::PresetType::Bubble,
    win::Effects::PresetType::Stars,
    win::Effects::PresetType::Rain,
    win::Effects::PresetType::Snow,
    win::Effects::PresetType::Confetti,
    win::Effects::PresetType::Hearts
};

constexpr const char* kPresetNames[] = {
    "Fire", "Smoke", "Explosion", "Spark", "Magic", "Blood",
    "Bubble", "Stars", "Rain", "Snow", "Confetti", "Hearts"
};
} // namespace

LevelEditor::LevelEditor() {
    WIN_LOG_INFO("LevelEditor created");
}

LevelEditor::~LevelEditor() {
    WIN_LOG_INFO("LevelEditor destroyed");
}

void LevelEditor::init(sf::RenderWindow& window, MapLoader& mapLoader,
                       EntityManager& entityManager, Effects::LightSystem& lightSystem,
                       Effects::ParticleSystem* particleSystem,
                       TimerManager* timerManager,
                       InputManager* inputManager) {
    m_window = &window;
    m_mapLoader = &mapLoader;
    m_entityManager = &entityManager;
    m_lightSystem = &lightSystem;
    m_particleSystem = particleSystem;
    m_timerManager = timerManager;
    m_inputManager = inputManager;
    m_runtimeObjects.clear();
    for (const MapObject& object : mapLoader.getObjects()) {
        if (isRuntimeEntityMapObject(object)) {
            m_runtimeObjects.push_back(object);
        }
    }

    m_editorView = window.getView();
    m_baseViewSize = m_editorView.getSize();
    if (m_baseViewSize.x <= 0.f || m_baseViewSize.y <= 0.f) {
        m_baseViewSize = {1920.f, 1080.f};
        m_editorView = sf::View({960.f, 540.f}, m_baseViewSize);
    }
    m_zoom = 1.f;

    addConsoleMessage("Level Editor initialized");
    WIN_LOG_INFO("LevelEditor initialized");
    m_initialized = true;
}

void LevelEditor::addConsoleMessage(const std::string& msg) {
    m_consoleMessages.push_back(msg);
    while (m_consoleMessages.size() > 100) {
        m_consoleMessages.pop_front();
    }
    WIN_LOG_INFO("[Editor] " + msg);
}

sf::Vector2i LevelEditor::worldToTile(const sf::Vector2f& worldPos) const {
    if (!m_mapLoader) return {-1, -1};
    sf::Vector2f tilePos = m_mapLoader->worldToTile(worldPos);
    return {static_cast<int>(tilePos.x), static_cast<int>(tilePos.y)};
}

void LevelEditor::placeAtWorldPos(const sf::Vector2f& worldPos) {
    if (m_mode == EditMode::Entity && m_entityManager) {
        std::string tag = "editor_entity_" + std::to_string(m_entityCounter++);
        auto entity = std::make_unique<Entity>();
        entity->setPosition(worldPos);
        entity->setName(m_selectedEntityType);
        entity->setTag(tag);
        m_entityManager->add(tag, std::move(entity));
        const sf::Vector2f localPosition =
            m_mapLoader ? m_mapLoader->toLocal(worldPos) : worldPos;
        MapObject savedObject = makeRuntimeEntityMapObject(
            m_selectedEntityType, m_selectedEntityType, localPosition);
        m_runtimeObjects.push_back(std::move(savedObject));
        addConsoleMessage("Placed entity: " + m_selectedEntityType + " as " + tag);
        if (m_onMapChanged) m_onMapChanged();
    } else if (m_mode == EditMode::Light && m_lightSystem) {
        std::string lightName = "editor_light_" + std::to_string(m_lightCounter++);
        m_lightSystem->addPointLight(lightName, worldPos.x, worldPos.y,
                                      m_lightColor, m_lightRadius, m_lightIntensity);
        addConsoleMessage("Placed light: " + lightName);
    } else if (m_mode == EditMode::Particle && m_particleSystem) {
        std::string emitterName = "editor_particle_" + std::to_string(m_particleCounter++);
        m_particleSystem->addEmitter(emitterName, worldPos);
        int idx = std::clamp(m_selectedPresetIndex, 0, static_cast<int>(IM_ARRAYSIZE(kPresetValues)) - 1);
        m_particleSystem->addPreset(emitterName, kPresetValues[idx], worldPos);
        addConsoleMessage("Placed particle emitter: " + emitterName);
    }
}

void LevelEditor::update(float dt) {
    if (!m_visible || !m_window) return;

    if (m_window->hasFocus() && !ImGui::GetIO().WantCaptureKeyboard) {
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left)) {
            m_editorView.move({-m_cameraSpeed * dt * m_zoom, 0});
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) {
            m_editorView.move({m_cameraSpeed * dt * m_zoom, 0});
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up)) {
            m_editorView.move({0, -m_cameraSpeed * dt * m_zoom});
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down)) {
            m_editorView.move({0, m_cameraSpeed * dt * m_zoom});
        }
    }

    // Position souris exprimée dans la vue éditeur
    sf::Vector2i mousePixel = sf::Mouse::getPosition(*m_window);
    m_lastMouseWorld = m_window->mapPixelToCoords(mousePixel, m_editorView);

    if (m_timerManager) {
        m_timerManager->update(dt);
    }
}

void LevelEditor::handleEvent(const sf::Event& event) {
    if (!m_visible || !m_window) return;

    const ImGuiIO& io = ImGui::GetIO();

    // Placement au clic unique (hors fenêtres ImGui)
    if (const auto* mouseBtn = event.getIf<sf::Event::MouseButtonPressed>()) {
        if (mouseBtn->button == sf::Mouse::Button::Left && !io.WantCaptureMouse && m_window->hasFocus()) {
            sf::Vector2f worldPos = m_window->mapPixelToCoords(mouseBtn->position, m_editorView);
            m_lastMouseWorld = worldPos;
            placeAtWorldPos(worldPos);
        }
    }

    // Raccourcis clavier (hors saisie texte ImGui)
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (!io.WantCaptureKeyboard) {
            switch (key->code) {
                case sf::Keyboard::Key::Num1: m_mode = EditMode::Select; addConsoleMessage("Mode: Select"); break;
                case sf::Keyboard::Key::Num2: m_mode = EditMode::Tile; addConsoleMessage("Mode: Tile"); break;
                case sf::Keyboard::Key::Num3: m_mode = EditMode::Entity; addConsoleMessage("Mode: Entity"); break;
                case sf::Keyboard::Key::Num4: m_mode = EditMode::Light; addConsoleMessage("Mode: Light"); break;
                case sf::Keyboard::Key::Num5: m_mode = EditMode::Particle; addConsoleMessage("Mode: Particle"); break;
                case sf::Keyboard::Key::G: m_showGrid = !m_showGrid; break;
                case sf::Keyboard::Key::C: m_showCollisions = !m_showCollisions; break;
                case sf::Keyboard::Key::Escape: m_visible = false; break;
                default: break;
            }
        }
    }

    // Zoom (hors survol ImGui)
    if (const auto* scroll = event.getIf<sf::Event::MouseWheelScrolled>()) {
        if (!io.WantCaptureMouse) {
            float zoomFactor = 1.f - scroll->delta * 0.1f;
            m_zoom = std::max(0.1f, std::min(10.f, m_zoom * zoomFactor));
            m_editorView.setSize({m_baseViewSize.x / m_zoom, m_baseViewSize.y / m_zoom});
        }
    }
}

// =========================================================
// RENDU UI
// =========================================================

void LevelEditor::render() {
    if (!m_visible || !m_initialized) return;

    ImGui::SetNextWindowSize(m_windowSize, ImGuiCond_FirstUseEver);
    ImGui::Begin("Level Editor", &m_visible, ImGuiWindowFlags_MenuBar);

    renderMenuBar();
    renderToolbar();

    ImGui::Columns(2, "EditorColumns", true);
    ImGui::SetColumnWidth(0, 300);

    ImGui::BeginChild("LeftPanel", ImVec2(0, 0), true);
    renderLayerPanel();
    ImGui::Separator();
    if (m_showTilePalette) renderTilePalette();
    ImGui::Separator();
    if (m_showEntityPalette) renderEntityPalette();
    ImGui::Separator();
    renderLightPanel();
    ImGui::Separator();
    renderParticlePanel();
    ImGui::EndChild();

    ImGui::NextColumn();

    ImGui::BeginChild("RightPanel", ImVec2(0, 0), true);
    if (m_showConsole) renderConsole();
    ImGui::EndChild();

    ImGui::Columns(1);
    renderStatusBar();

    ImGui::End();
}

void LevelEditor::renderMenuBar() {
    if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("Fichier")) {
            if (ImGui::MenuItem("Ouvrir map", "Ctrl+O")) {
                addConsoleMessage("Open map - Use MapLoader::load()");
            }
            if (ImGui::MenuItem("Sauvegarder", "Ctrl+S")) {
                saveMap();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Quitter", "Esc")) {
                m_visible = false;
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Affichage")) {
            ImGui::MenuItem("Grille", "G", &m_showGrid);
            ImGui::MenuItem("Collisions", "C", &m_showCollisions);
            ImGui::MenuItem("Palette tuiles", nullptr, &m_showTilePalette);
            ImGui::MenuItem("Palette entités", nullptr, &m_showEntityPalette);
            ImGui::MenuItem("Console", nullptr, &m_showConsole);
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Aide")) {
            if (ImGui::MenuItem("À propos")) {
                addConsoleMessage("WinEngine Level Editor v1.0");
            }
            ImGui::EndMenu();
        }

        ImGui::EndMenuBar();
    }
}

bool LevelEditor::saveMap() {
    if (!m_mapLoader || m_mapLoader->getCurrentFile().empty()) {
        addConsoleMessage("Cannot save: no Tiled map is loaded");
        return false;
    }

    std::string error;
    const std::string outputPath = m_currentMapPath.empty()
        ? m_mapLoader->getCurrentFile()
        : m_currentMapPath;
    if (!m_mapLoader->saveRuntimeObjects(m_runtimeObjects, outputPath, &error)) {
        addConsoleMessage("Map save failed: " + error);
        return false;
    }
    addConsoleMessage("Saved " + std::to_string(m_runtimeObjects.size()) +
                      " runtime entities to " + outputPath);
    return true;
}

void LevelEditor::renderToolbar() {
    ImGui::Text("Mode: ");
    ImGui::SameLine();

    const char* modes[] = {"Select (1)", "Tile (2)", "Entity (3)", "Light (4)", "Particle (5)"};
    int currentMode = static_cast<int>(m_mode);
    if (ImGui::Combo("##mode", &currentMode, modes, IM_ARRAYSIZE(modes))) {
        m_mode = static_cast<EditMode>(currentMode);
    }

    ImGui::SameLine();
    ImGui::Text("Zoom: %.0f%%", m_zoom * 100.f);
    ImGui::SameLine();
    if (ImGui::Button("Reset Zoom")) {
        m_zoom = 1.f;
        m_editorView.setSize(m_baseViewSize);
    }

    ImGui::Separator();
}

void LevelEditor::renderLayerPanel() {
    ImGui::Text("Calques");
    ImGui::Separator();

    if (!m_mapLoader || !m_mapLoader->isLoaded()) {
        ImGui::Text("Aucune map chargée");
        ImGui::Text("Utilisez MapLoader::load()");
        return;
    }

    const auto& layers = m_mapLoader->getLayerNames();
    for (size_t i = 0; i < layers.size(); i++) {
        bool visible = m_mapLoader->isLayerVisible(static_cast<int>(i));
        bool selected = (m_selectedLayer == static_cast<int>(i));

        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Checkbox("##visible", &visible)) {
            m_mapLoader->setLayerVisible(static_cast<int>(i), visible);
        }
        ImGui::SameLine();
        if (ImGui::Selectable(layers[i].c_str(), selected)) {
            m_selectedLayer = static_cast<int>(i);
        }
        ImGui::PopID();
    }
}

void LevelEditor::renderTilePalette() {
    ImGui::Text("Palette tuiles");
    ImGui::Separator();

    ImGui::Text("Sélection ID: %d", m_selectedTileId);
    ImGui::SliderInt("Tile ID", &m_selectedTileId, 1, 100);

    ImGui::Text("Info: Utilisez MapLoader pour modifier les tuiles");
    ImGui::Text("Position souris: (%.1f, %.1f)", m_lastMouseWorld.x, m_lastMouseWorld.y);

    sf::Vector2i tilePos = worldToTile(m_lastMouseWorld);
    ImGui::Text("Tile position: (%d, %d)", tilePos.x, tilePos.y);
}

void LevelEditor::renderEntityPalette() {
    ImGui::Text("Palette entités");
    ImGui::Separator();

    const char* entityTypes[] = {"Player", "Enemy", "NPC", "Item", "Obstacle", "Trigger"};
    int currentType = 0;
    for (int i = 0; i < IM_ARRAYSIZE(entityTypes); i++) {
        if (m_selectedEntityType == entityTypes[i]) currentType = i;
    }

    if (ImGui::Combo("Type", &currentType, entityTypes, IM_ARRAYSIZE(entityTypes))) {
        m_selectedEntityType = entityTypes[currentType];
    }

    ImGui::Text("Clic gauche dans la vue pour placer");
    ImGui::Text("L'entité sera créée via EntityManager");
}

void LevelEditor::renderLightPanel() {
    ImGui::Text("Lumières");
    ImGui::Separator();

    float col[3] = {m_lightColor.r / 255.f, m_lightColor.g / 255.f, m_lightColor.b / 255.f};

    ImGui::SliderFloat("Rayon", &m_lightRadius, 50.f, 500.f);
    ImGui::SliderFloat("Intensité", &m_lightIntensity, 0.f, 2.f);
    if (ImGui::ColorEdit3("Couleur", col)) {
        m_lightColor = sf::Color(
            static_cast<uint8_t>(std::lround(std::clamp(col[0], 0.f, 1.f) * 255.f)),
            static_cast<uint8_t>(std::lround(std::clamp(col[1], 0.f, 1.f) * 255.f)),
            static_cast<uint8_t>(std::lround(std::clamp(col[2], 0.f, 1.f) * 255.f))
        );
    }

    if (ImGui::Button("Ajouter lumière")) {
        if (m_lightSystem) {
            std::string name = "editor_light_" + std::to_string(m_lightCounter++);
            m_lightSystem->addPointLight(name, m_lastMouseWorld.x, m_lastMouseWorld.y,
                                         m_lightColor, m_lightRadius, m_lightIntensity);
            addConsoleMessage("Added light: " + name);
        }
    }

    if (m_lightSystem) {
        ImGui::Text("Lumières actives: %zu", m_lightSystem->getLightCount());
    }
}

void LevelEditor::renderParticlePanel() {
    ImGui::Text("Particules");
    ImGui::Separator();

    ImGui::Combo("Préréglage", &m_selectedPresetIndex, kPresetNames, IM_ARRAYSIZE(kPresetNames));

    if (ImGui::Button("Ajouter émetteur")) {
        if (m_particleSystem) {
            std::string name = "editor_particle_" + std::to_string(m_particleCounter++);
            m_particleSystem->addEmitter(name, m_lastMouseWorld);
            int idx = std::clamp(m_selectedPresetIndex, 0, static_cast<int>(IM_ARRAYSIZE(kPresetValues)) - 1);
            m_particleSystem->addPreset(name, kPresetValues[idx], m_lastMouseWorld);
            addConsoleMessage("Added particle: " + name);
        }
    }

    if (m_particleSystem) {
        ImGui::Text("Émetteurs actifs: %zu", m_particleSystem->getEmitterCount());
        ImGui::Text("Particules: %zu", m_particleSystem->getParticleCount());
    }
}

void LevelEditor::renderConsole() {
    ImGui::Text("Console");
    ImGui::Separator();

    ImGui::BeginChild("ConsoleMessages", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()), true);
    for (const auto& msg : m_consoleMessages) {
        ImGui::Text("%s", msg.c_str());
    }
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();

    static char input[256] = "";
    if (ImGui::InputText("##cmd", input, 256, ImGuiInputTextFlags_EnterReturnsTrue)) {
        addConsoleMessage("> " + std::string(input));
        input[0] = '\0';
        ImGui::SetKeyboardFocusHere(-1);
    }
}

void LevelEditor::renderStatusBar() {
    ImGui::Separator();
    std::string modeStr;
    switch (m_mode) {
        case EditMode::Select: modeStr = "Select"; break;
        case EditMode::Tile: modeStr = "Tile"; break;
        case EditMode::Entity: modeStr = "Entity"; break;
        case EditMode::Light: modeStr = "Light"; break;
        case EditMode::Particle: modeStr = "Particle"; break;
    }

    ImGui::Text("Mode: %s | Pos: (%.1f, %.1f) | Zoom: %.0f%% | FPS: %.1f",
                modeStr.c_str(),
                m_lastMouseWorld.x, m_lastMouseWorld.y,
                m_zoom * 100.f,
                ImGui::GetIO().Framerate);
}

// =========================================================
// RENDU DEBUG
// =========================================================
void LevelEditor::renderDebug() {
    if (!m_visible || !m_window) return;

    sf::View prevView = m_window->getView();
    m_window->setView(m_editorView);

    // Grille
    if (m_showGrid) {
        sf::Vector2f viewCenter = m_editorView.getCenter();
        sf::Vector2f viewSize = m_editorView.getSize();
        float left = viewCenter.x - viewSize.x / 2.f;
        float right = viewCenter.x + viewSize.x / 2.f;
        float top = viewCenter.y - viewSize.y / 2.f;
        float bottom = viewCenter.y + viewSize.y / 2.f;

        float gridStep = m_gridSize;
        float startX = std::floor(left / gridStep) * gridStep;
        float startY = std::floor(top / gridStep) * gridStep;

        sf::VertexArray lines(sf::PrimitiveType::Lines);
        for (float x = startX; x <= right; x += gridStep) {
            lines.append(sf::Vertex{{x, top}, sf::Color(100, 100, 120, 80)});
            lines.append(sf::Vertex{{x, bottom}, sf::Color(100, 100, 120, 80)});
        }
        for (float y = startY; y <= bottom; y += gridStep) {
            lines.append(sf::Vertex{{left, y}, sf::Color(100, 100, 120, 80)});
            lines.append(sf::Vertex{{right, y}, sf::Color(100, 100, 120, 80)});
        }
        m_window->draw(lines);
    }

    // Curseur
    sf::CircleShape cursor(5.f);
    cursor.setOrigin({5.f, 5.f});
    cursor.setPosition(m_lastMouseWorld);
    cursor.setFillColor(sf::Color(255, 255, 0, 150));
    cursor.setOutlineColor(sf::Color::White);
    cursor.setOutlineThickness(1.f);
    m_window->draw(cursor);

    // Afficher les collisions si demandé
    if (m_showCollisions && m_mapLoader) {
        m_mapLoader->renderCollisions(*m_window);
    }

    m_window->setView(prevView);
}

} // namespace Editor
} // namespace win