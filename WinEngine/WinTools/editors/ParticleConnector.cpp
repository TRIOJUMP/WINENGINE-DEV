#include "ParticleConnector.hpp"
#include "WinToolsViewportGrid.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace win::tools {
namespace {

constexpr const char* kPresetNames[] = {
    "Fire", "Smoke", "Explosion", "Spark", "Magic", "Blood",
    "Bubble", "Stars", "Rain", "Snow", "Confetti", "Hearts",
    "Portal", "Electric"
};
constexpr const char* kParticleShapes[] = {
    "Circle", "Rectangle", "Line", "Triangle", "Star", "Sprite", "Heart"
};
constexpr const char* kEmitterShapes[] = {
    "Point", "Circle", "Rectangle", "Line", "Ring", "Cone", "Burst"
};
constexpr const char* kQualityNames[] = {
    "Low", "Medium", "High", "Ultra"
};

void colorToFloat4(const sf::Color& c, float out[4]) {
    out[0] = c.r / 255.f;
    out[1] = c.g / 255.f;
    out[2] = c.b / 255.f;
    out[3] = c.a / 255.f;
}

sf::Color float4ToColor(const float in[4]) {
    auto ch = [](float v) {
        return static_cast<std::uint8_t>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f);
    };
    return {ch(in[0]), ch(in[1]), ch(in[2]), ch(in[3])};
}

} // namespace

ParticleConnectorWorkspace::ParticleConnectorWorkspace() {
    ensureDefaultEmitter();
}

void ParticleConnectorWorkspace::ensureDefaultEmitter() {
    if (m_emitters.empty()) {
        m_particles.addPreset("spark_demo", win::Effects::PresetType::Spark, {0.f, 0.f});
        m_emitters.push_back("spark_demo");
        m_selectedEmitter = 0;
        m_status = "Preset 'Spark' prêt. Ajoutez ou sauvegardez des configurations JSON/INI.";
    }
}

void ParticleConnectorWorkspace::refreshEmitterList() {
    m_emitters = m_particles.getEmitterNames();
    if (m_emitters.empty()) {
        m_selectedEmitter = -1;
    } else if (m_selectedEmitter < 0 ||
               m_selectedEmitter >= static_cast<int>(m_emitters.size())) {
        m_selectedEmitter = 0;
    }
}

std::vector<std::string> ParticleConnectorWorkspace::getEmitterIds() const {
    return m_particles.getEmitterNames();
}

void ParticleConnectorWorkspace::addPresetEmitter(int presetIndex) {
    std::string base = m_newEmitterName[0] != '\0'
        ? std::string(m_newEmitterName.data())
        : std::string(kPresetNames[presetIndex]);
    std::string name = base;
    int suffix = 2;
    while (m_particles.hasEmitter(name)) {
        name = base + "_" + std::to_string(suffix++);
    }
    m_particles.addPreset(name, static_cast<win::Effects::PresetType>(presetIndex), {0.f, 0.f});
    refreshEmitterList();
    for (std::size_t i = 0; i < m_emitters.size(); ++i) {
        if (m_emitters[i] == name) {
            m_selectedEmitter = static_cast<int>(i);
            break;
        }
    }
    m_status = "Émetteur preset ajouté : " + name;
}

void ParticleConnectorWorkspace::addEmptyEmitter() {
    std::string base = m_newEmitterName[0] != '\0' ? std::string(m_newEmitterName.data()) : "emitter";
    std::string name = base;
    int suffix = 2;
    while (m_particles.hasEmitter(name)) {
        name = base + "_" + std::to_string(suffix++);
    }
    m_particles.addEmitter(name, {0.f, 0.f});
    refreshEmitterList();
    for (std::size_t i = 0; i < m_emitters.size(); ++i) {
        if (m_emitters[i] == name) {
            m_selectedEmitter = static_cast<int>(i);
            break;
        }
    }
    m_status = "Émetteur vide ajouté : " + name;
}

void ParticleConnectorWorkspace::triggerEffect(const std::string& name, const sf::Vector2f& pos) {
    if (m_particles.hasEmitter(name)) {
        m_particles.setPosition(name, pos);
        m_particles.burst(name, std::max(1, m_particles.getConfig(name).burstCount));
    }
}

bool ParticleConnectorWorkspace::loadConfigFile(
    const std::filesystem::path& path, std::string* error) {
    std::string name = m_newEmitterName[0] != '\0'
        ? std::string(m_newEmitterName.data())
        : path.stem().u8string();
    if (!m_particles.hasEmitter(name)) {
        m_particles.addEmitter(name, {0.f, 0.f});
    }
    const std::string ext = path.extension().u8string();
    const bool ok = (ext == ".ini" || ext == ".INI")
        ? m_particles.loadConfigINI(name, path.u8string())
        : m_particles.loadConfigJSON(name, path.u8string());
    if (!ok) {
        if (error) *error = "Échec de chargement du fichier particules : " + path.u8string();
        m_status = "Impossible de charger : " + path.u8string();
        return false;
    }
    m_lastPath = path;
    refreshEmitterList();
    for (std::size_t i = 0; i < m_emitters.size(); ++i) {
        if (m_emitters[i] == name) m_selectedEmitter = static_cast<int>(i);
    }
    m_status = "Configuration chargée dans '" + name + "' : " + path.filename().u8string();
    return true;
}

bool ParticleConnectorWorkspace::saveCurrentConfig(
    const std::filesystem::path& path, std::string* error) {
    if (m_selectedEmitter < 0 ||
        m_selectedEmitter >= static_cast<int>(m_emitters.size())) {
        if (error) *error = "Aucun émetteur sélectionné.";
        return false;
    }
    const std::string& name = m_emitters[static_cast<std::size_t>(m_selectedEmitter)];
    const std::string ext = path.extension().u8string();
    const bool ok = (ext == ".ini" || ext == ".INI")
        ? m_particles.saveConfigINI(name, path.u8string())
        : m_particles.saveConfigJSON(name, path.u8string());
    if (!ok) {
        if (error) *error = "Impossible d'enregistrer : " + path.u8string();
        m_status = "Échec de sauvegarde : " + path.u8string();
        return false;
    }
    m_lastPath = path;
    m_status = "Configuration '" + name + "' enregistrée : " + path.filename().u8string();
    return true;
}

void ParticleConnectorWorkspace::update(float dt) {
    if (!m_paused) {
        m_particles.update(std::min(dt, 0.05f));
    }
}

sf::FloatRect ParticleConnectorWorkspace::previewBounds(const sf::RenderWindow& window) const {
    const sf::Vector2u ws = window.getSize();
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float sx = std::max(0.01f, static_cast<float>(ws.x) / std::max(1.f, ds.x));
    const float sy = std::max(0.01f, static_cast<float>(ws.y) / std::max(1.f, ds.y));
    const float left = 300.f * sx;
    const float right = 360.f * sx;
    const float top = (m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight()) * sy;
    const float width = std::max(1.f, static_cast<float>(ws.x) - left - right);
    const float height = std::max(1.f, static_cast<float>(ws.y) - top);
    return sf::FloatRect({left, top}, {width, height});
}

void ParticleConnectorWorkspace::renderPreview(sf::RenderWindow& window) {
    const sf::FloatRect canvas = previewBounds(window);
    const sf::Vector2u ws = window.getSize();
    sf::View view;
    m_canvas = canvas;
    view.setCenter(m_viewCenter);
    view.setSize({canvas.size.x / m_viewZoom, canvas.size.y / m_viewZoom});
    view.setViewport(sf::FloatRect(
        {canvas.position.x / static_cast<float>(ws.x),
         canvas.position.y / static_cast<float>(ws.y)},
        {canvas.size.x / static_cast<float>(ws.x),
         canvas.size.y / static_cast<float>(ws.y)}));

    const sf::View previous = window.getView();
    window.setView(view);

    if (m_showGrid) {
        drawAdaptiveViewportGrid(window, view, canvas, 16.f, true);
    } else {
        sf::RectangleShape bg(view.getSize());
        bg.setPosition(m_viewCenter - view.getSize() * 0.5f);
        bg.setFillColor(sf::Color(21, 27, 36));
        window.draw(bg);
    }

    m_particles.render(window);
    window.setView(previous);
    if (m_showGrid) {
        drawViewportOriginLabels(window, view, canvas, true);
    }
}

void ParticleConnectorWorkspace::handleEvent(const sf::Event& event) {
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (key->code == sf::Keyboard::Key::Space) m_spaceHeld = true;
        if (key->code == sf::Keyboard::Key::Home) resetView();
    } else if (const auto* key = event.getIf<sf::Event::KeyReleased>()) {
        if (key->code == sf::Keyboard::Key::Space) m_spaceHeld = false;
    } else if (event.is<sf::Event::FocusLost>()) {
        m_spaceHeld = false;
        m_panning = false;
    } else if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) {
        const sf::Vector2f mouse(wheel->position);
        if (ImGui::GetIO().WantCaptureMouse || !m_canvas.contains(mouse)) return;
        // Le point sous le curseur reste sous le curseur.
        const sf::Vector2f offset = mouse - (m_canvas.position + m_canvas.size * 0.5f);
        const sf::Vector2f anchor = m_viewCenter + offset / m_viewZoom;
        m_viewZoom = std::clamp(m_viewZoom * std::pow(1.15f, wheel->delta), 0.1f, 10.f);
        m_viewCenter = anchor - offset / m_viewZoom;
    } else if (const auto* pressed = event.getIf<sf::Event::MouseButtonPressed>()) {
        if (ImGui::GetIO().WantCaptureMouse || !m_canvas.contains(sf::Vector2f(pressed->position))) return;
        // Tous les boutons déplacent la vue : il n'y a rien à sélectionner dans cet aperçu.
        m_panning = true;
        m_lastMouse = pressed->position;
    } else if (event.is<sf::Event::MouseButtonReleased>()) {
        m_panning = false;
    } else if (const auto* moved = event.getIf<sf::Event::MouseMoved>()) {
        if (!m_panning) return;
        m_viewCenter -= sf::Vector2f(moved->position - m_lastMouse) / m_viewZoom;
        m_lastMouse = moved->position;
    }
}

void ParticleConnectorWorkspace::renderUi() {
    const float topInset = m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight();
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float panelH = std::max(160.f, ds.y - topInset);

    // Left panel: emitter list & presets
    ImGui::SetNextWindowPos(ImVec2(0.f, topInset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(300.f, panelH), ImGuiCond_Always);
    if (ImGui::Begin("Émetteurs VFX", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextDisabled("WinEngine ParticleSystem (natif)");
        ImGui::Separator();
        if (ImGui::Button("Recentrer la vue")) resetView();
        ImGui::TextDisabled("Déplacer : glisser | Zoom : molette");
        ImGui::InputText("Nom", m_newEmitterName.data(), m_newEmitterName.size());
        ImGui::Combo("Preset", &m_selectedPreset, kPresetNames, 14);
        if (ImGui::Button("Ajouter Preset", ImVec2(-1.f, 0.f))) {
            addPresetEmitter(m_selectedPreset);
        }
        if (ImGui::Button("Ajouter Émetteur vide", ImVec2(-1.f, 0.f))) {
            addEmptyEmitter();
        }
        ImGui::Separator();
        if (ImGui::Button(m_paused ? "Reprendre" : "Pause")) {
            m_paused = !m_paused;
        }
        ImGui::SameLine();
        if (ImGui::Button("Tout stopper")) {
            m_particles.stopAll();
        }
        ImGui::SameLine();
        ImGui::Checkbox("Grille", &m_showGrid);

        if (ImGui::Combo("Qualité", &m_quality, kQualityNames, 4)) {
            m_particles.setQuality(static_cast<win::Effects::ParticleQuality>(m_quality));
        }
        if (ImGui::DragFloat2("Vent global", &m_wind.x, 5.f)) {
            m_particles.setGlobalWind(m_wind);
        }
        ImGui::Separator();
        ImGui::Text("Actifs (%zu particules)", m_particles.getParticleCount());
        for (std::size_t i = 0; i < m_emitters.size(); ++i) {
            const std::string& name = m_emitters[i];
            const std::string label = name + " (" +
                std::to_string(m_particles.getParticleCount(name)) + ")";
            if (ImGui::Selectable(label.c_str(), m_selectedEmitter == static_cast<int>(i))) {
                m_selectedEmitter = static_cast<int>(i);
            }
        }
        ImGui::Separator();
        if (ImGui::Button("Charger JSON/INI...", ImVec2(-1.f, 0.f)) && m_filePicker) {
            std::string err;
            if (auto p = m_filePicker(false, m_lastPath, &err)) {
                loadConfigFile(*p, &err);
            } else if (!err.empty()) {
                m_status = err;
            }
        }
        if (ImGui::Button("Enregistrer config...", ImVec2(-1.f, 0.f)) && m_filePicker) {
            std::string err;
            std::filesystem::path init = m_lastPath.empty() && m_selectedEmitter >= 0
                ? std::filesystem::path(m_emitters[static_cast<std::size_t>(m_selectedEmitter)] + ".particle.json")
                : m_lastPath;
            if (auto p = m_filePicker(true, init, &err)) {
                saveCurrentConfig(*p, &err);
            } else if (!err.empty()) {
                m_status = err;
            }
        }
        if (!m_status.empty()) {
            ImGui::Separator();
            ImGui::TextWrapped("%s", m_status.c_str());
        }
    }
    ImGui::End();

    // Right panel: selected emitter inspector
    ImGui::SetNextWindowPos(ImVec2(ds.x - 360.f, topInset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(360.f, panelH), ImGuiCond_Always);
    if (ImGui::Begin("Inspecteur Particules", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        if (m_selectedEmitter >= 0 &&
            m_selectedEmitter < static_cast<int>(m_emitters.size())) {
            const std::string name = m_emitters[static_cast<std::size_t>(m_selectedEmitter)];
            auto& emitter = m_particles.getEmitter(name);
            auto& cfg = emitter.config;

            if (ImGui::Button("Burst")) {
                m_particles.burst(name, std::max(10, cfg.burstCount));
            }
            ImGui::SameLine();
            if (ImGui::Button("Clear")) {
                m_particles.clearParticles(name);
            }
            ImGui::SameLine();
            if (ImGui::Button("Supprimer")) {
                m_particles.removeEmitter(name);
                refreshEmitterList();
                ImGui::End();
                return;
            }
            ImGui::Checkbox("Actif", &emitter.active);
            ImGui::SameLine();
            ImGui::Checkbox("Boucle", &emitter.loop);

            if (ImGui::CollapsingHeader("Couleurs & Forme", ImGuiTreeNodeFlags_DefaultOpen)) {
                float c1[4], c2[4];
                colorToFloat4(cfg.startColor, c1);
                colorToFloat4(cfg.endColor, c2);
                if (ImGui::ColorEdit4("Couleur début", c1)) cfg.startColor = float4ToColor(c1);
                if (ImGui::ColorEdit4("Couleur fin", c2)) cfg.endColor = float4ToColor(c2);
                ImGui::Checkbox("Fade out", &cfg.fadeOut);
                int sh = static_cast<int>(cfg.shape);
                if (ImGui::Combo("Forme particule", &sh, kParticleShapes, 7)) {
                    cfg.shape = static_cast<win::Effects::ParticleShape>(sh);
                }
                ImGui::DragFloat("Taille début", &cfg.startSize, 0.25f, 0.5f, 128.f);
                ImGui::DragFloat("Taille fin", &cfg.endSize, 0.25f, 0.f, 128.f);
                ImGui::Checkbox("Glow", &cfg.glow);
                if (cfg.glow) ImGui::SliderFloat("Intensité glow", &cfg.glowIntensity, 0.f, 2.f);
                ImGui::Checkbox("Traînée", &cfg.trail);
                if (cfg.trail) ImGui::SliderFloat("Longueur traînée", &cfg.trailLength, 0.05f, 2.f);
            }
            if (ImGui::CollapsingHeader("Émission", ImGuiTreeNodeFlags_DefaultOpen)) {
                int es = static_cast<int>(cfg.emitterShape);
                if (ImGui::Combo("Forme émetteur", &es, kEmitterShapes, 7)) {
                    cfg.emitterShape = static_cast<win::Effects::EmitterShape>(es);
                }
                ImGui::DragFloat("Taux (part/s)", &cfg.emissionRate, 1.f, 0.f, 500.f);
                ImGui::DragInt("Max particules", &cfg.maxParticles, 1.f, 1, 2000);
                ImGui::DragInt("Burst count", &cfg.burstCount, 1.f, 0, 500);
                ImGui::DragFloat("Rayon émetteur", &cfg.emitterRadius, 1.f, 0.f, 400.f);
                ImGui::DragFloat2("Taille émetteur", &cfg.emitterSize.x, 1.f, 0.f, 600.f);
                ImGui::DragFloat("Vie min (s)", &cfg.minLifetime, 0.05f, 0.05f, 10.f);
                ImGui::DragFloat("Vie max (s)", &cfg.maxLifetime, 0.05f, 0.05f, 10.f);
            }
            if (ImGui::CollapsingHeader("Mouvement & Rotation")) {
                ImGui::DragFloat("Vitesse min", &cfg.minSpeed, 1.f, 0.f, 1000.f);
                ImGui::DragFloat("Vitesse max", &cfg.maxSpeed, 1.f, 0.f, 1000.f);
                ImGui::DragFloat2("Direction", &cfg.direction.x, 0.05f, -1.f, 1.f);
                ImGui::SliderFloat("Spread (°)", &cfg.spread, 0.f, 360.f);
                ImGui::DragFloat("Gravité", &cfg.gravity, 5.f, -1000.f, 1000.f);
                ImGui::SliderFloat("Drag", &cfg.drag, 0.5f, 1.0f, "%.3f");
                ImGui::DragFloat("Turbulence", &cfg.turbulence, 1.f, 0.f, 300.f);
                ImGui::Checkbox("Direction radiale", &cfg.radialDirection);
                ImGui::Checkbox("Rotation", &cfg.rotate);
                if (cfg.rotate) {
                    ImGui::DragFloat("Rot min", &cfg.minRotationSpeed, 1.f, -720.f, 720.f);
                    ImGui::DragFloat("Rot max", &cfg.maxRotationSpeed, 1.f, -720.f, 720.f);
                }
            }
        } else {
            ImGui::TextDisabled("Ajoutez ou sélectionnez un émetteur.");
        }
    }
    ImGui::End();
}

} // namespace win::tools
