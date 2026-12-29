#include "EntityWorkspace.hpp"
#include "WinToolsViewportGrid.hpp"

#include <imgui.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <fstream>

namespace win::tools {
namespace {

template <std::size_t N>
void copyBuf(std::array<char, N>& buf, const std::string& val) {
    std::snprintf(buf.data(), buf.size(), "%s", val.c_str());
}

bool setErr(std::string* error, const std::string& msg) {
    if (error) *error = msg;
    return false;
}

std::string makeRelativeIfPossible(const std::filesystem::path& target,
                                   const std::filesystem::path& docPath) {
    if (docPath.empty() || target.empty()) {
        return target.u8string();
    }
    std::error_code ec;
    const auto rel = std::filesystem::relative(target, docPath.parent_path(), ec);
    return (!ec && !rel.empty()) ? rel.u8string() : target.u8string();
}

std::filesystem::path resolveRelative(const std::string& ref,
                                      const std::filesystem::path& docPath) {
    std::filesystem::path p = std::filesystem::u8path(ref);
    if (p.is_relative() && !docPath.empty()) {
        return docPath.parent_path() / p;
    }
    return p;
}

bool comboFromIds(const char* label, std::string& current,
                  const std::vector<std::string>& ids) {
    bool changed = false;
    const char* preview = current.empty() ? "(aucun)" : current.c_str();
    if (ImGui::BeginCombo(label, preview)) {
        if (ImGui::Selectable("(aucun)", current.empty())) {
            current.clear();
            changed = true;
        }
        for (const auto& id : ids) {
            const bool selected = (current == id);
            if (ImGui::Selectable(id.c_str(), selected)) {
                current = id;
                changed = true;
            }
            if (selected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

} // namespace

bool EntityProfile::validate(std::string* error) const {
    if (name.empty()) {
        return setErr(error, "Entity name cannot be empty");
    }
    return true;
}

nlohmann::json EntityProfile::toJson() const {
    // Keeps format/version/keys compatible with win::tools::EntityDocument
    nlohmann::json j = {
        {"format", "wintools.entity"},
        {"version", CurrentVersion},
        {"name", name},
        {"animation_project", animationProject},
        {"default_clip", defaultClip}
    };
    if (!fightingCharacter.empty()) j["fighting_character"] = fightingCharacter;
    if (!sounds.empty()) j["sounds"] = sounds;
    if (!effects.empty()) j["effects"] = effects;
    if (!properties.empty()) j["properties"] = properties;
    return j;
}

bool EntityProfile::fromJson(const nlohmann::json& j, std::string* error) {
    try {
        if (j.at("format").get<std::string>() != "wintools.entity") {
            return setErr(error, "Unsupported entity document format");
        }
        if (j.at("version").get<int>() != CurrentVersion) {
            return setErr(error, "Unsupported entity document version");
        }
        EntityProfile parsed;
        parsed.name = j.at("name").get<std::string>();
        parsed.animationProject = j.value("animation_project", std::string{});
        parsed.defaultClip = j.value("default_clip", std::string{});
        parsed.fightingCharacter = j.value("fighting_character", std::string{});
        if (j.contains("sounds") && j["sounds"].is_object()) {
            for (const auto& [k, v] : j["sounds"].items()) {
                if (v.is_string()) parsed.sounds[k] = v.get<std::string>();
            }
        }
        if (j.contains("effects") && j["effects"].is_object()) {
            for (const auto& [k, v] : j["effects"].items()) {
                if (v.is_string()) parsed.effects[k] = v.get<std::string>();
            }
        }
        if (j.contains("properties") && j["properties"].is_object()) {
            for (const auto& [k, v] : j["properties"].items()) {
                if (v.is_string()) parsed.properties[k] = v.get<std::string>();
            }
        }
        if (!parsed.validate(error)) {
            return false;
        }
        *this = std::move(parsed);
        return true;
    } catch (const std::exception& ex) {
        return setErr(error, std::string("Invalid entity document: ") + ex.what());
    }
}

bool EntityProfile::load(const std::filesystem::path& path, std::string* error) {
    if (error) error->clear();
    std::ifstream in(path);
    if (!in) {
        return setErr(error, "Cannot open entity document: " + path.u8string());
    }
    try {
        nlohmann::json j;
        in >> j;
        return fromJson(j, error);
    } catch (const std::exception& ex) {
        return setErr(error, std::string("Cannot parse entity document: ") + ex.what());
    }
}

bool EntityProfile::save(const std::filesystem::path& path, std::string* error) const {
    if (error) error->clear();
    if (!validate(error)) {
        return false;
    }
    std::error_code ec;
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path);
    if (!out) {
        return setErr(error, "Cannot create entity document: " + path.u8string());
    }
    out << toJson().dump(2) << '\n';
    if (!out) {
        return setErr(error, "Failed while writing entity document: " + path.u8string());
    }
    return true;
}

// =========================================================================
// EntityWorkspace
// =========================================================================

EntityWorkspace::EntityWorkspace() {
    syncBuffers();
}

void EntityWorkspace::bindConnectors(
    AudioConnectorWorkspace* audio, ParticleConnectorWorkspace* particles) {
    m_audio = audio;
    m_particles = particles;
}

void EntityWorkspace::newEntity() {
    m_profile = {};
    m_profile.name = "Entity";
    m_path.clear();
    m_hasPreviewClip = false;
    m_hasPreviewTexture = false;
    m_previewFrame = 0;
    m_previewTimer = 0.f;
    m_dirty = false;
    syncBuffers();
    m_status = "Nouvelle entité prête à être connectée.";
}

bool EntityWorkspace::loadFile(const std::filesystem::path& path, std::string* error) {
    EntityProfile loaded;
    if (!loaded.load(path, error)) {
        m_status = error ? *error : "Impossible de charger l'entité.";
        return false;
    }
    m_profile = std::move(loaded);
    m_path = path;
    m_dirty = false;
    syncBuffers();
    refreshAnimationPreview();
    m_status = "Entité chargée : " + path.filename().u8string();
    return true;
}

bool EntityWorkspace::saveFile(std::string* error) {
    if (m_path.empty()) {
        return setErr(error, "Utilisez 'Enregistrer sous...' pour sauvegarder cette entité.");
    }
    return saveFileAs(m_path, error);
}

bool EntityWorkspace::saveFileAs(const std::filesystem::path& path, std::string* error) {
    if (!m_profile.save(path, error)) {
        m_status = error ? *error : "Échec de sauvegarde de l'entité.";
        return false;
    }
    m_path = path;
    m_dirty = false;
    m_status = "Entité enregistrée : " + path.filename().u8string();
    return true;
}

void EntityWorkspace::syncBuffers() {
    copyBuf(m_nameBuf, m_profile.name);
    copyBuf(m_animProjBuf, m_profile.animationProject);
    copyBuf(m_defaultClipBuf, m_profile.defaultClip);
    copyBuf(m_fighterBuf, m_profile.fightingCharacter);
}

void EntityWorkspace::refreshAnimationPreview() {
    m_hasPreviewClip = false;
    m_hasPreviewTexture = false;
    m_previewFrame = 0;
    m_previewTimer = 0.f;
    if (m_profile.animationProject.empty()) {
        return;
    }
    const auto resolved = resolveRelative(m_profile.animationProject, m_path);
    std::string err;
    win::AnimClip clip;
    if (win::LoadAnimClip(resolved.u8string(), clip, &err)) {
        m_previewClip = std::move(clip);
        m_hasPreviewClip = !m_previewClip.frames.empty();
        if (!m_previewClip.sheet.empty()) {
            std::filesystem::path sheet = std::filesystem::u8path(m_previewClip.sheet);
            if (sheet.is_relative()) {
                sheet = resolved.parent_path() / sheet;
            }
            if (m_previewTexture.loadFromFile(sheet.string())) {
                m_hasPreviewTexture = true;
            }
        }
    }
}

void EntityWorkspace::update(float dt) {
    if (!m_playing || !m_hasPreviewClip || m_previewClip.frames.empty()) {
        return;
    }
    const auto& frame = m_previewClip.frames[static_cast<std::size_t>(m_previewFrame)];
    const float dur = frame.duration > 0.001f ? frame.duration : (1.f / 12.f);
    m_previewTimer += dt;
    while (m_previewTimer >= dur) {
        m_previewTimer -= dur;
        m_previewFrame = (m_previewFrame + 1) % static_cast<int>(m_previewClip.frames.size());
    }
}

sf::FloatRect EntityWorkspace::previewBounds(const sf::RenderWindow& window) const {
    const sf::Vector2u ws = window.getSize();
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float sx = std::max(0.01f, static_cast<float>(ws.x) / std::max(1.f, ds.x));
    const float sy = std::max(0.01f, static_cast<float>(ws.y) / std::max(1.f, ds.y));
    const float left = 340.f * sx;
    const float right = 380.f * sx;
    const float top = (m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight()) * sy;
    return sf::FloatRect(
        {left, top},
        {std::max(1.f, static_cast<float>(ws.x) - left - right),
         std::max(1.f, static_cast<float>(ws.y) - top)});
}

void EntityWorkspace::renderPreview(sf::RenderWindow& window) {
    const sf::FloatRect canvas = previewBounds(window);
    const sf::Vector2u ws = window.getSize();
    sf::View view;
    view.setCenter({0.f, -32.f});
    view.setSize({canvas.size.x * 0.5f, canvas.size.y * 0.5f});
    view.setViewport(sf::FloatRect(
        {canvas.position.x / static_cast<float>(ws.x),
         canvas.position.y / static_cast<float>(ws.y)},
        {canvas.size.x / static_cast<float>(ws.x),
         canvas.size.y / static_cast<float>(ws.y)}));

    const sf::View prev = window.getView();
    window.setView(view);

    if (m_showGrid) {
        drawAdaptiveViewportGrid(window, view, canvas, 16.f, true);
    } else {
        const sf::Vector2f vs = view.getSize();
        sf::RectangleShape bg(vs);
        bg.setPosition({view.getCenter().x - vs.x * 0.5f, view.getCenter().y - vs.y * 0.5f});
        bg.setFillColor(sf::Color(21, 27, 36));
        window.draw(bg);
    }

    if (m_hasPreviewClip && m_hasPreviewTexture && !m_previewClip.frames.empty()) {
        const auto& frame = m_previewClip.frames[static_cast<std::size_t>(m_previewFrame)];
        sf::Sprite sprite(m_previewTexture);
        sprite.setTextureRect(sf::IntRect({frame.x, frame.y}, {frame.w, frame.h}));
        sprite.setOrigin({frame.pivotX * frame.w, frame.pivotY * frame.h});
        sprite.setPosition({0.f, 0.f});
        window.draw(sprite);

        for (const auto& box : frame.boxes) {
            sf::RectangleShape rect({static_cast<float>(box.w), static_cast<float>(box.h)});
            rect.setPosition({static_cast<float>(box.x), static_cast<float>(box.y)});
            sf::Color c = (box.type == win::AnimBoxType::Hit)
                ? sf::Color(255, 85, 75, 220)
                : (box.type == win::AnimBoxType::Hurt)
                    ? sf::Color(70, 200, 140, 220)
                    : sf::Color(80, 170, 255, 220);
            rect.setFillColor(sf::Color(c.r, c.g, c.b, 40));
            rect.setOutlineThickness(1.f);
            rect.setOutlineColor(c);
            window.draw(rect);
        }
    } else {
        // Placeholder silhouette
        sf::RectangleShape placeholder({36.f, 64.f});
        placeholder.setOrigin({18.f, 64.f});
        placeholder.setPosition({0.f, 0.f});
        placeholder.setFillColor(sf::Color(48, 86, 118, 120));
        placeholder.setOutlineThickness(1.f);
        placeholder.setOutlineColor(sf::Color(90, 180, 220, 200));
        window.draw(placeholder);
    }

    window.setView(prev);
    if (m_showGrid) {
        drawViewportOriginLabels(window, view, canvas, true);
    }
}

void EntityWorkspace::renderUi() {
    const float topInset = m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight();
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float panelH = std::max(160.f, ds.y - topInset);

    // Left panel: identity & asset links
    ImGui::SetNextWindowPos(ImVec2(0.f, topInset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(340.f, panelH), ImGuiCond_Always);
    if (ImGui::Begin("Entité  |  Identité & Liens", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        if (ImGui::Button("Nouvelle")) newEntity();
        ImGui::SameLine();
        if (ImGui::Button("Ouvrir...") && m_filePicker) {
            std::string err;
            if (auto p = m_filePicker(false, "entity", m_path, &err)) {
                loadFile(*p, &err);
            } else if (!err.empty()) {
                m_status = err;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Sauvegarder")) {
            std::string err;
            if (m_path.empty() && m_filePicker) {
                if (auto p = m_filePicker(true, "entity",
                                          std::filesystem::path(m_profile.name + ".wtentity.json"), &err)) {
                    saveFileAs(*p, &err);
                }
            } else if (!saveFile(&err) && !err.empty()) {
                m_status = err;
            }
        }
        ImGui::Separator();

        if (ImGui::InputText("Nom", m_nameBuf.data(), m_nameBuf.size())) {
            m_profile.name = m_nameBuf.data();
            m_dirty = true;
        }
        ImGui::Separator();
        ImGui::TextUnformatted("Animation liée");
        if (ImGui::InputText("Fichier", m_animProjBuf.data(), m_animProjBuf.size())) {
            m_profile.animationProject = m_animProjBuf.data();
            m_dirty = true;
        }
        if (ImGui::Button("Choisir animation...") && m_filePicker) {
            std::string err;
            if (auto p = m_filePicker(false, "animation", m_path.parent_path(), &err)) {
                m_profile.animationProject = makeRelativeIfPossible(*p, m_path);
                syncBuffers();
                refreshAnimationPreview();
                m_dirty = true;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Recharger aperçu")) {
            refreshAnimationPreview();
        }
        if (ImGui::InputText("Clip par défaut", m_defaultClipBuf.data(), m_defaultClipBuf.size())) {
            m_profile.defaultClip = m_defaultClipBuf.data();
            m_dirty = true;
        }
        if (m_hasPreviewClip) {
            ImGui::Checkbox("Lecture aperçu", &m_playing);
            ImGui::SameLine();
            ImGui::Text("Frame %d / %zu", m_previewFrame + 1, m_previewClip.frames.size());
        }

        ImGui::Separator();
        ImGui::TextUnformatted("Profil FightingCharacter (optionnel)");
        if (ImGui::InputText("Combattant", m_fighterBuf.data(), m_fighterBuf.size())) {
            m_profile.fightingCharacter = m_fighterBuf.data();
            m_dirty = true;
        }
        if (ImGui::Button("Lier combattant...") && m_filePicker) {
            std::string err;
            if (auto p = m_filePicker(false, "character", m_path.parent_path(), &err)) {
                m_profile.fightingCharacter = makeRelativeIfPossible(*p, m_path);
                syncBuffers();
                m_dirty = true;
            }
        }
        if (!m_profile.fightingCharacter.empty() && m_onOpenCharacter) {
            ImGui::SameLine();
            if (ImGui::Button("Ouvrir dans Studio")) {
                m_onOpenCharacter(resolveRelative(m_profile.fightingCharacter, m_path));
            }
        }

        ImGui::Separator();
        ImGui::Checkbox("Afficher grille & axes (0,0)", &m_showGrid);
        if (!m_status.empty()) {
            ImGui::Separator();
            ImGui::TextWrapped("%s", m_status.c_str());
        }
    }
    ImGui::End();

    // Right panel: Audio, Particles & Custom Properties connectors
    ImGui::SetNextWindowPos(ImVec2(ds.x - 380.f, topInset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(380.f, panelH), ImGuiCond_Always);
    if (ImGui::Begin("Connecteurs  |  Audio, VFX & Props", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        const auto audioIds = m_audio ? m_audio->getIds() : std::vector<std::string>{};
        const auto vfxIds = m_particles ? m_particles->getEmitterIds() : std::vector<std::string>{};

        if (ImGui::CollapsingHeader("Sons liés (AudioManager)", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SetNextItemWidth(160.f);
            ImGui::InputText("Slot##snd", m_newSoundSlot.data(), m_newSoundSlot.size());
            ImGui::SameLine();
            if (ImGui::Button("+ Ajouter son") && m_newSoundSlot[0] != '\0') {
                m_profile.sounds.emplace(m_newSoundSlot.data(), audioIds.empty() ? "" : audioIds.front());
                m_dirty = true;
            }
            if (audioIds.empty()) {
                ImGui::TextDisabled("Astuce : ajoutez des sons dans 'Banque Audio' pour les sélectionner ici.");
            }
            std::string removeKey;
            for (auto& [slot, id] : m_profile.sounds) {
                ImGui::PushID(("snd_" + slot).c_str());
                ImGui::Text("%s", slot.c_str());
                ImGui::SameLine(100.f);
                ImGui::SetNextItemWidth(160.f);
                if (comboFromIds("##id", id, audioIds)) {
                    m_dirty = true;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Test") && m_audio && !id.empty()) {
                    m_audio->playPreview(id);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("X")) {
                    removeKey = slot;
                }
                ImGui::PopID();
            }
            if (!removeKey.empty()) {
                m_profile.sounds.erase(removeKey);
                m_dirty = true;
            }
        }

        if (ImGui::CollapsingHeader("Particules / VFX liés (ParticleSystem)", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SetNextItemWidth(160.f);
            ImGui::InputText("Slot##vfx", m_newEffectSlot.data(), m_newEffectSlot.size());
            ImGui::SameLine();
            if (ImGui::Button("+ Ajouter VFX") && m_newEffectSlot[0] != '\0') {
                m_profile.effects.emplace(m_newEffectSlot.data(), vfxIds.empty() ? "" : vfxIds.front());
                m_dirty = true;
            }
            std::string removeKey;
            for (auto& [slot, id] : m_profile.effects) {
                ImGui::PushID(("vfx_" + slot).c_str());
                ImGui::Text("%s", slot.c_str());
                ImGui::SameLine(100.f);
                ImGui::SetNextItemWidth(190.f);
                if (comboFromIds("##id", id, vfxIds)) {
                    m_dirty = true;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("X")) {
                    removeKey = slot;
                }
                ImGui::PopID();
            }
            if (!removeKey.empty()) {
                m_profile.effects.erase(removeKey);
                m_dirty = true;
            }
        }

        if (ImGui::CollapsingHeader("Propriétés custom", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SetNextItemWidth(110.f);
            ImGui::InputText("Clé", m_newPropKey.data(), m_newPropKey.size());
            ImGui::SameLine();
            ImGui::SetNextItemWidth(130.f);
            ImGui::InputText("Valeur", m_newPropVal.data(), m_newPropVal.size());
            ImGui::SameLine();
            if (ImGui::Button("+##prop") && m_newPropKey[0] != '\0') {
                m_profile.properties[m_newPropKey.data()] = m_newPropVal.data();
                m_dirty = true;
            }
            std::string removeKey;
            for (auto& [k, v] : m_profile.properties) {
                ImGui::PushID(("prop_" + k).c_str());
                std::array<char, 128> valBuf{};
                copyBuf(valBuf, v);
                ImGui::Text("%s", k.c_str());
                ImGui::SameLine(120.f);
                ImGui::SetNextItemWidth(190.f);
                if (ImGui::InputText("##val", valBuf.data(), valBuf.size())) {
                    v = valBuf.data();
                    m_dirty = true;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("X")) {
                    removeKey = k;
                }
                ImGui::PopID();
            }
            if (!removeKey.empty()) {
                m_profile.properties.erase(removeKey);
                m_dirty = true;
            }
        }
    }
    ImGui::End();
}

} // namespace win::tools
